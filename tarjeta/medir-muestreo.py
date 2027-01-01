"""Compara el error de las mejoras de muestreo a igual tiempo, no solo cuánto tardan.

Cada modo se traza con varias cantidades de muestras. De ahí salen su costo por muestra y su curva de error, y las curvas se
comparan en el mismo tiempo. El error se mide en la luz lineal sin limpiar (`FORMIR_CRUDO=1`) contra una referencia de muchas
muestras con otra semilla. El tiempo es el de trazar sin los descansos de la tarjeta.

- `crudo`: error punto por punto. `filtrado`: lo que queda al promediar vecinos, que es lo que ve el limpiador; ahí gana el ruido azul.
- `sesgo`: cuánto cambia la luz media entre la referencia del modo y la de base. Cada modo se compara con su propia referencia,
  porque el tope de luz de cada rebote recorta distinto según cómo se elijan los caminos.

Un modo se conserva si al mismo tiempo baja 3 % o más el error filtrado, ninguna escena empeora más de 1 % en crudo ni en filtrado
y el sesgo no llega a 0.5 %. Se corre desde la raíz, con `formir-pantalla` compilado y, en Windows, tras `sh tarjeta/gpu/generar.sh`:
    python tarjeta/medir-muestreo.py --anterior ruta/a/formir-pantalla-de-antes
    python tarjeta/medir-muestreo.py --con-g2 --parpadeo --json medida.json
"""
import argparse
import json
import os
import pathlib
import random
import re
import statistics
import subprocess
import sys
import tempfile
import time

import numpy as np

ESCENAS = ["tarjeta/medir.formir:medir", "ejemplos/caja-abre.formir:noche"]
ACOTADO, PISO, AZUL = {"FORMIR_REFLEJO": "acotado"}, {"FORMIR_PISO": "0.02"}, {"FORMIR_AZUL": "1"}
MODOS = {"base": {}, "potencia": {"FORMIR_PESO": "potencia"}, "acotado": ACOTADO, "piso002": PISO, "azul": AZUL, "juntos": {**ACOTADO, **PISO, **AZUL}}
VARIABLES = ("FORMIR_PESO", "FORMIR_REFLEJO", "FORMIR_PISO", "FORMIR_SOMBRA_CARAS", "FORMIR_AZUL", "FORMIR_REFERENCIA", "FORMIR_ZONAS", "FORMIR_CRUDO")


def leer_luz(ruta):
    datos = pathlib.Path(ruta).read_bytes()
    ancho, alto = np.frombuffer(datos, "<u4", 2)
    luz = np.frombuffer(datos, "<f4", offset=8).astype(np.float64)
    if luz.size != int(ancho) * int(alto) * 3 or not np.all(np.isfinite(luz)):
        raise ValueError(f"{ruta}: la luz no está completa")
    return luz.reshape(int(alto), int(ancho), 3)


def ms_de_trazar(texto):
    """Suma de todos los cuadros. El descanso va dentro de `trazar` y depende del calor, no del programa."""
    pares = re.findall(r"trazar=(\d+) descanso=(\d+)", texto)
    return sum(int(t) - int(d) for t, d in pares) / 1000.0 if pares else None


def filtrar(img, pasadas=3):
    """Promedio de vecinos en pasadas cada vez más anchas, con los bordes repetidos."""
    for v in range(pasadas):
        s = 1 << v
        for eje in (0, 1):
            m = 2 * s
            p = np.pad(img, [(m, m) if e == eje else (0, 0) for e in range(3)], mode="edge")
            n = img.shape[eje]
            img = sum(w * np.take(p, np.arange(n) + m + k * s, axis=eje) for k, w in zip((-2, -1, 0, 1, 2), (0.0625, 0.25, 0.375, 0.25, 0.0625)))
    return img


def errores(luz, ref):
    # Se comprime igual que la vista: si no, unos pocos puntos muy claros mandan en todo el resultado.
    d = luz / (1.0 + luz) - ref / (1.0 + ref)
    f = filtrar(luz) / (1.0 + filtrar(luz)) - filtrar(ref) / (1.0 + filtrar(ref))
    return float(np.mean(d * d)), float(np.mean(f * f))


def costo_por_muestra(cuentas, tiempos):
    """Pendiente de tiempo contra muestras: así no cuenta lo que tarda en abrir."""
    c = float(np.polyfit(cuentas, tiempos, 1)[0])
    if not c > 0.0:
        raise ValueError("el tiempo no sube con las muestras: mide con más muestras o más puntos")
    return c


def a_igual_tiempo(cuentas, base, otro):
    """Error de `otro` y de base en los mismos tiempos (los de base sin sus extremos), en %: positivo es mejor.

    base y otro son (costo por muestra, errores por cuenta). Entre dos cuentas la curva es recta en logaritmos.
    """
    ln = np.log(np.asarray(cuentas, float))
    gan = []
    for k in range(1, len(cuentas) - 1):
        n = ln[k] + np.log(base[0]) - np.log(otro[0])
        if not ln[0] - 1e-9 <= n <= ln[-1] + 1e-9:
            raise ValueError("un modo cuesta tan distinto que se sale de lo medido: usa más cuentas")
        gan.append(1.0 - np.exp(np.interp(n, ln, np.log(otro[1]))) / base[1][k])
    return 100.0 * float(np.mean(gan))


def correr(binario, escena, carpeta, muestras, args, extra):
    archivo, toma = escena.rsplit(":", 1)
    env = {k: v for k, v in os.environ.items() if k not in VARIABLES}
    env.update(extra)
    orden = [str(binario), archivo, "--toma", toma, str(carpeta), "--cps", "10", "--cuadro", f"0-{args.cuadros - 1}", "--tamano", args.tamano, "--muestras", str(muestras), "--sin", "zonas"]
    if not args.procesador:
        orden.append("--tarjeta")
    t0 = time.perf_counter()
    r = subprocess.run(orden, env=env, capture_output=True, text=True, encoding="utf8", errors="replace")
    ms = (time.perf_counter() - t0) * 1000.0
    salida = r.stdout + "\n" + r.stderr
    if r.returncode != 0:
        raise RuntimeError(f"falló {' '.join(orden)} ({r.returncode}):\n{salida}")
    if not args.procesador:
        # Con la limpieza de vídeo, este tiempo sale del trazado aparte que pide FORMIR_CRUDO: un cuadro solo, sin sus vecinos.
        ms = ms_de_trazar(salida)
        if (ms is None and "FORMIR_CRUDO" in extra) or "se usa el procesador" in salida:
            raise RuntimeError(f"la tarjeta no hizo todos los cuadros:\n{salida}")
    return ms


def luces(carpeta, cuadros):
    return [leer_luz(pathlib.Path(carpeta) / f"cuadro-{k:04d}.luz") for k in range(cuadros)]


def sesgo(luz, base):
    """Cambio de la luz media, en %: en toda la imagen y en la peor de 16 zonas."""
    a, b = np.mean(luz, axis=(0, 3)), np.mean(base, axis=(0, 3))
    zonas = [abs(x.mean() - y.mean()) / max(y.mean(), 0.01) for f, g in zip(np.array_split(a, 4), np.array_split(b, 4)) for x, y in zip(np.array_split(f, 4, 1), np.array_split(g, 4, 1))]
    return 100.0 * float(a.mean() / b.mean() - 1.0), 100.0 * float(max(zonas))


def identidad(binario, anterior, escenas, args, tmp):
    for i, escena in enumerate(escenas):
        for quien, cual in (("antes", anterior), ("ahora", binario)):
            correr(cual, escena, tmp / f"igual{i}-{quien}", args.cuentas[0], args, {})
        for k in range(args.cuadros):
            a, b = ((tmp / f"igual{i}-{q}" / f"cuadro-{k:04d}.png").read_bytes() for q in ("antes", "ahora"))
            if a != b:
                raise RuntimeError(f"{escena}, cuadro {k}: con todo apagado la imagen cambió")
        print(f"{escena}: con todo apagado, {args.cuadros} cuadros idénticos byte por byte")


def medir(binario, escenas, modos, fijo, args, tmp):
    out = {}
    for i, escena in enumerate(escenas):
        print(f"\n== {escena} {args.tamano}, {args.cuadros} cuadros, muestras {args.cuentas}, referencia {args.referencia}", flush=True)
        # El ruido azul no cambia lo que se busca, solo el orden: comparte la referencia sin él.
        clave = lambda extra: tuple(sorted((k, v) for k, v in extra.items() if k != "FORMIR_AZUL"))
        refs = {}
        for extra in modos.values():
            if clave(extra) in refs:
                continue
            dir_ref = tmp / f"ref{i}-{len(refs)}"
            correr(binario, escena, dir_ref, args.referencia, args, {**fijo, **dict(clave(extra)), "FORMIR_REFERENCIA": "1", "FORMIR_CRUDO": "1"})
            refs[clave(extra)] = luces(dir_ref, args.cuadros)
        tiempos = {(m, n): [] for m in modos for n in args.cuentas}
        error = {}
        # Las vueltas van revueltas para que el calor no castigue siempre al mismo modo.
        for vuelta in range(args.vueltas):
            orden = list(tiempos)
            random.Random(vuelta).shuffle(orden)
            for m, n in orden:
                carpeta = tmp / f"{i}-{m}-{n}"
                tiempos[m, n].append(correr(binario, escena, carpeta, n, args, {**fijo, **modos[m], "FORMIR_CRUDO": "1"}))
                if vuelta == 0:
                    pares = [errores(a, b) for a, b in zip(luces(carpeta, args.cuadros), refs[clave(modos[m])])]
                    error[m, n] = np.sqrt(np.mean(pares, axis=0))
        costo = {m: costo_por_muestra(args.cuentas, [statistics.median(tiempos[m, n]) for n in args.cuentas]) for m in modos}
        base_ref = refs[clave(modos["base"])]
        for m in modos:
            crudo, filtrado = (a_igual_tiempo(args.cuentas, (costo["base"], [error["base", n][k] for n in args.cuentas]), (costo[m], [error[m, n][k] for n in args.cuentas])) for k in (0, 1))
            todo, zona = sesgo(refs[clave(modos[m])], base_ref)
            out.setdefault(m, {})[escena] = {"ms_por_muestra": costo[m], "crudo_pct": crudo, "filtrado_pct": filtrado, "sesgo_pct": todo, "sesgo_zona_pct": zona, "error": {str(n): error[m, n].tolist() for n in args.cuentas}}
            print(f"  {m:8s} {costo[m]:8.3f} ms/muestra ({(costo[m] / costo['base'] - 1) * 100:+5.1f} %) | error a igual tiempo: crudo {crudo:+6.2f} %, filtrado {filtrado:+6.2f} % | sesgo {todo:+.3f} % (zona {zona:.3f} %)", flush=True)
    return out


def veredicto(resultados):
    out = {}
    for m, por_escena in resultados.items():
        if m == "base":
            continue
        v = list(por_escena.values())
        gana = statistics.mean(x["filtrado_pct"] for x in v)
        peor = min(min(x["crudo_pct"], x["filtrado_pct"]) for x in v)
        corre = max(abs(x["sesgo_pct"]) for x in v)
        out[m] = gana >= 3.0 and peor >= -1.0 and corre < 0.5
        print(f"  {m:8s} gana {gana:+.2f} %, peor escena {peor:+.2f} %, sesgo {corre:.3f} % -> {'CONSERVAR' if out[m] else 'DESCARTAR'}")
    return out


def parpadeo(binario, args, tmp):
    print("\n== Cuánto cambia una toma quieta entre dos cuadros (tarjeta/medir.formir, cuadros 0 y 1)")
    for nombre, extra in (("base", {}), ("azul", AZUL), ("azul fijo", {"FORMIR_AZUL": "fijo"})):
        carpeta = tmp / f"quieta-{nombre}"
        correr(binario, ESCENAS[0], carpeta, args.cuentas[1], args, {**extra, "FORMIR_CRUDO": "1"})
        crudo, filtrado = errores(*luces(carpeta, 2))
        print(f"  {nombre:9s} crudo {crudo ** 0.5:.5f} | filtrado {filtrado ** 0.5:.5f}")


def main():
    ap = argparse.ArgumentParser(description="Error de las mejoras de muestreo a igual tiempo.")
    ap.add_argument("--binario", help="formir-pantalla (de fábrica, el de salida/)")
    ap.add_argument("--anterior", help="formir-pantalla de antes de estas mejoras: comprueba que apagado salga idéntico")
    ap.add_argument("--escena", action="append", help="archivo.formir:toma; se puede repetir")
    ap.add_argument("--tamano", default="1280x720")
    ap.add_argument("--cuentas", type=int, nargs="+", default=[32, 64, 128, 256], help="muestras por punto, de menos a más; tres o más")
    ap.add_argument("--referencia", type=int, default=4096)
    ap.add_argument("--cuadros", type=int, default=4, help="cuadros por medida, dos o más: cada uno trae otro ruido")
    ap.add_argument("--vueltas", type=int, default=5)
    ap.add_argument("--procesador", action="store_true")
    ap.add_argument("--con-g2", action="store_true", help="repite todo con la sombra correlacionada encendida en todos los modos")
    ap.add_argument("--parpadeo", action="store_true")
    ap.add_argument("--json")
    args = ap.parse_args()
    if len(args.cuentas) < 3 or args.cuentas != sorted(set(args.cuentas)) or args.cuadros < 2 or args.vueltas < 1 or args.referencia < 8 * args.cuentas[-1]:
        ap.error("hacen falta tres cuentas de menos a más, dos cuadros y una referencia de al menos 8 veces la cuenta mayor")
    binario = pathlib.Path(args.binario) if args.binario else next((p for p in map(pathlib.Path, ("salida/formir-pantalla.exe", "salida/formir-pantalla")) if p.exists()), None)
    if binario is None:
        ap.error("no está salida/formir-pantalla: compila antes")
    escenas = args.escena or ESCENAS
    informe = {k: v for k, v in vars(args).items() if k != "json"}
    with tempfile.TemporaryDirectory(prefix="formir-muestreo-") as td:
        tmp = pathlib.Path(td)
        if args.anterior:
            identidad(binario, args.anterior, escenas, args, tmp)
        grupos = [("sombra de hoy", {})] + ([("sombra correlacionada", {"FORMIR_SOMBRA_CARAS": "correlada"})] if args.con_g2 else [])
        for i, (nombre, fijo) in enumerate(grupos):
            print(f"\n#### Con la {nombre}")
            (tmp / str(i)).mkdir()
            informe[nombre] = medir(binario, escenas, MODOS, fijo, args, tmp / str(i))
            informe[f"{nombre}: se conserva"] = veredicto(informe[nombre])
        if args.parpadeo:
            parpadeo(binario, args, tmp)
    if args.json:
        pathlib.Path(args.json).write_text(json.dumps(informe, indent=1, ensure_ascii=False) + "\n", encoding="utf8")


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf8")
    main()
