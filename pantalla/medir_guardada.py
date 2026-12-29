"""Desde la raíz, python pantalla/medir_guardada.py salida/formir-pantalla (NumPy y Pillow)."""
import argparse
import json
import os
from pathlib import Path
import statistics
import subprocess
import tempfile
import time

import numpy as np
from PIL import Image

RAIZ = Path(__file__).resolve().parents[1]
ESCENAS = (("pantalla/sala-luz.formir", "sala"), ("pantalla/sala-luz.formir", "tabique"),
           ("tarjeta/medir.formir", "medir"))
MUESTRAS = (64, 128, 256)
METRICAS = ("imagen", "cambio", "bloques")


def errores(fotos, referencia):
    # Restar el cambio de la referencia descuenta el movimiento y los cambios de iluminación.
    d = fotos - referencia
    t, h, w, c = d.shape
    bloques = d.reshape(t, h // 8, 8, w // 8, 8, c).mean(axis=(2, 4))
    return [float(np.sqrt(np.mean(x * x))) for x in (d, np.diff(d, axis=0), bloques)]


def comparar(curvas):
    """Interpolar el error a los segundos de la base de 128 muestras, incluidos arranque y limpieza."""
    base, con = (np.asarray(c, dtype=float) for c in curvas)
    if any(np.any(np.diff(c[:, 0]) <= 0) or not np.isfinite(c).all() for c in (base, con)):
        raise ValueError("tiempos no crecientes o datos inválidos, repetir la medida")
    t = base[1, 0]
    if not con[0, 0] <= t <= con[-1, 0]:
        raise ValueError("presupuesto fuera de lo medido, no se puede extrapolar")
    otros = [np.exp(np.interp(np.log(t), np.log(con[:, 0]), np.log(e))) if np.all(e > 0)
             else np.interp(t, con[:, 0], e) for e in con[:, 1:].T]
    return {k: float(100 * (a - b) / max(a, 1e-12)) for k, a, b in zip(METRICAS, base[1, 1:], otros)}


def gana(mejoras):
    return (any(m["imagen"] >= 3 for m in mejoras)
            and all(min(m.values()) >= -1 for m in mejoras))


def render(binario, proyecto, toma, carpeta, n, args, referencia=False):
    env = dict(os.environ, FORMIR_REFERENCIA=str(int(referencia)), FORMIR_CRUDO="0", FORMIR_ZONAS="0")
    orden = [binario.resolve(), proyecto, "--toma", toma, carpeta, "--cuadro", "0-3", "--cps", "10",
             "--tamano", args.tamano, "--muestras", str(n)]
    inicio = time.perf_counter()
    subprocess.run(orden, env=env, check=True, stdout=subprocess.DEVNULL)
    segundos = time.perf_counter() - inicio
    fotos = []
    for k in range(4):
        with Image.open(carpeta / f"cuadro-{k:04d}.png") as im:
            if im.size != tuple(map(int, args.tamano.split("x"))):
                raise ValueError("tamaño inesperado")
            fotos.append(np.asarray(im.convert("RGB"), dtype=float) / 255)
    return segundos, np.stack(fotos)


def medir(archivo, toma, tmp, args):
    p = json.loads((RAIZ / archivo).read_text(encoding="utf8"))
    imagen = next(m["datos"]["imagen"][toma] for m in p["modulos"] if m["nombre"] == "pantalla")
    proyectos = []
    for activa in (0, 1):
        imagen["guardada"] = activa
        ruta = tmp / f"{toma}-{activa}.formir"
        ruta.write_text(json.dumps(p, ensure_ascii=False), encoding="utf8")
        proyectos.append(ruta)
    _, ref = render(args.binario, proyectos[0], toma, tmp / "ref", args.referencia, args, True)
    curvas = [[], []]
    for i, n in enumerate(MUESTRAS):
        tiempos = [[], []]
        fotos = [None, None]
        for j in range(args.veces):
            for modo in ((0, 1) if (i + j) % 2 == 0 else (1, 0)):
                t, f = render(args.binario, proyectos[modo], toma, tmp / f"{n}-{j}-{modo}", n, args)
                tiempos[modo].append(t)
                if j and not np.array_equal(fotos[modo], f):
                    raise ValueError(f"{toma} no repite sus cuadros")
                fotos[modo] = f
        if args.anterior and n == 128:
            _, anterior = render(args.anterior, RAIZ / archivo, toma, tmp / "antes", n, args)
            if not np.array_equal(anterior, fotos[0]):
                raise ValueError(f"{toma} cambió apagada respecto al binario anterior")
        for modo in (0, 1):
            fila = [statistics.median(tiempos[modo]), *errores(fotos[modo], ref)]
            curvas[modo].append(fila)
            print(toma, n, ("apagada", "encendida")[modo], *(f"{x:.7g}" for x in fila), flush=True)
    return comparar(curvas)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binario", type=Path)
    parser.add_argument("--anterior", type=Path)
    parser.add_argument("--veces", type=int, default=3)
    parser.add_argument("--tamano", default="160x96")
    parser.add_argument("--referencia", type=int, default=2048)
    args = parser.parse_args()
    if args.veces < 1 or not 1024 <= args.referencia <= 65536:
        parser.error("se necesita al menos una repetición y de 1024 a 65536 muestras de referencia")
    if len(args.tamano.split("x")) != 2 or any(not n.isdigit() or int(n) <= 0 or int(n) % 8
                                             for n in args.tamano.split("x")):
        parser.error("ambas dimensiones deben ser múltiplos de 8")
    print("toma muestras modo segundos RMSE", *METRICAS)
    mejoras = []
    for archivo, toma in ESCENAS:
        with tempfile.TemporaryDirectory() as tmp:
            m = medir(archivo, toma, Path(tmp), args)
        print(toma, "mejora a igual tiempo (%)", json.dumps(m), flush=True)
        mejoras.append(m)
    print("CUMPLE" if gana(mejoras) else "DEJAR FUERA")


if __name__ == "__main__":
    main()
