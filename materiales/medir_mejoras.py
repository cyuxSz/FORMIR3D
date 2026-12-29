"""Medir en tarjeta. El binario de referencia es la versión a1ac11e."""
import csv
import json
import os
from pathlib import Path
import re
from statistics import mean, median
import subprocess
import sys
from tempfile import mkdtemp

MODOS = ("base", "atajos", "derivada", "atajos_derivada",
         "azar32", "atajos_azar32", "derivada_azar32", "todo")
RAIZ = Path(__file__).resolve().parents[1]
BITS = ("ATAJOS", "DERIVADA", "AZAR32")


def entorno(modo):
    return dict(os.environ, **{"FORMIR_MATERIA_" + nombre: str((modo >> i) & 1)
                               for i, nombre in enumerate(BITS)})


def escenas(out):
    # La escena de recorridos original solo lleva colores lisos.
    for nombre, a, b, lejos in (("taller", "madera", "ladrillo", 0),
                                 ("fibras", "tela", "papel", 0),
                                 ("lejos", "carton", "metal", 1),
                                 ("roca", "paneles", "roca", 1)):
        proyecto = json.loads((RAIZ / "tarjeta/medir.formir").read_text(encoding="utf8"))
        pantalla = next(m["datos"] for m in proyecto["modulos"] if m["nombre"] == "pantalla")
        pantalla["materiales"] = {
            "Base": dict(tipo=a, escala=43, desgaste=.8, polvo=.16, semilla=3),
            "Pieza": dict(tipo=b, escala=21, desgaste=.6, semilla=2)}
        if lejos:
            pantalla["imagen"]["medir"]["relieve_lejos"] = dict(fuerza=1, puntos=4)
        ruta = out / (nombre + ".formir")
        ruta.write_text(json.dumps(proyecto, ensure_ascii=False), encoding="utf8")
        yield str(ruta), "medir"


def tiempos(texto):
    t = re.findall(r"tarjeta: us .*? trazar=(\d+) .*? total=(\d+)", texto)
    r = re.findall(r"tarjeta: rayos=(\w+)", texto)
    if (len(t) != 1 or len(r) != 1 or min(map(int, t[0])) <= 0
            or "se usa el procesador" in texto or "se conservaron las muestras" in texto):
        raise ValueError("Se necesita un cuadro completo en tarjeta con tiempos válidos\n" + texto)
    return int(t[0][0]), int(t[0][1]), r[0]


def paridad(png):
    for m in range(0, 8, 2):
        if png[m].read_bytes() != png[m+1].read_bytes():
            raise ValueError(f"Cambian los bytes entre {png[m]} y {png[m+1]}")
    if -1 in png and png[-1].read_bytes() != png[0].read_bytes():
        raise ValueError(f"El modo apagado difiere de la referencia en {png[0]}")


def diferencia(a, b):
    """Niveles de 255 que cambia cada canal: el promedio y el peor."""
    try:
        import numpy as np
        from PIL import Image
    except ImportError:
        return "sin Pillow no se compara", ""
    x, y = (np.asarray(Image.open(p).convert("RGB"), dtype=int) for p in (a, b))
    return f"{np.abs(x - y).mean():.3f}", int(np.abs(x - y).max())


def referencia(trazado, anterior):
    """Contra a1ac11e si se tiene: el programa nuevo es más grande y podría tardar más aun apagado."""
    return median(trazado[-1 if anterior else 0])


def criterio(cambios):
    return mean(cambios) >= 3 and min(cambios) >= -1


def principal(args):
    env = os.environ.get
    pantalla = env("PANTALLA", "./salida/formir-pantalla")
    anterior = env("PANTALLA_BASE")
    vueltas = int(env("VUELTAS", "3"))
    if vueltas < 1:
        raise ValueError("Se necesita al menos una vuelta")
    raiz = Path(env("OUT", "./salida/medir-materia"))
    raiz.mkdir(parents=True, exist_ok=True)
    out = Path(mkdtemp(dir=raiz))
    print(out, flush=True)
    lista = [x.rsplit(":", 1) for x in args] or list(escenas(out))
    cambios = [[] for _ in MODOS]
    with (out / "resultados.tsv").open("w", newline="", encoding="utf8") as f:
        registro = csv.writer(f, delimiter="\t")
        registro.writerow(["escena", "modo", "vuelta", "trazar_us", "total_us", "rayos", "ruta_png"])
        for k, (escena, toma) in enumerate(lista):
            trazado = {m: [] for m in range(-1, 8)}
            ruta = None
            for v in range(vueltas):
                png = {}
                orden = list(range(8))
                if v % 2:
                    orden.reverse()
                if anterior:
                    orden.insert(0, -1)
                for m in orden:
                    nombre = "anterior" if m == -1 else MODOS[m]
                    carpeta = out / f"{k}_{nombre}_{v}"
                    cmd = [anterior if m == -1 else pantalla, escena, "--toma", toma, str(carpeta),
                           "--tarjeta", "--cps", env("CPS", "10"), "--cuadro", env("CUADRO", "0"),
                           "--tamano", env("TAMANO", "640x360"), "--muestras", env("MUESTRAS", "32")]
                    salida = subprocess.check_output(cmd, env=entorno(max(m, 0))).decode("utf8")
                    trazar, total, rayos = tiempos(salida)
                    if ruta and ruta != rayos:
                        raise ValueError("Cambió el recorrido de rayos durante la comparación")
                    ruta = rayos
                    png[m], = carpeta.glob("cuadro-*.png")
                    if not png[m].stat().st_size:
                        raise ValueError(f"Imagen vacía {png[m]}")
                    registro.writerow([f"{escena}:{toma}", nombre, v, trazar, total, rayos, png[m]])
                    trazado[m].append(trazar)
                paridad(png)
                if v == 0:
                    for m in (2, 4, 6):
                        media, peor = diferencia(png[0], png[m])
                        print(f"{escena}:{toma} {MODOS[m]}: imagen contra apagado, media {media} peor {peor}", flush=True)
            base = referencia(trazado, anterior)
            for m in range(8):
                cambios[m].append(100 * (base - median(trazado[m])) / base)
    banco = env("MATERIALES", "./salida/materiales" + (".exe" if os.name == "nt" else ""))
    if Path(banco).is_file():
        for m, nombre in enumerate(MODOS):
            with (out / f"banco_{nombre}.txt").open("wb") as f:
                subprocess.run([banco], env=entorno(m), stdout=f, check=True)
    if not anterior:
        print("Sin PANTALLA_BASE queda pendiente comparar bytes y tiempo contra a1ac11e")
    print("Modo                  media   peor    criterio de tiempo")
    for m in range(8):
        c = cambios[m]
        # Apagado no tiene que ganar, solo no empeorar.
        bien = min(c) >= -1 if m == 0 else criterio(c)
        print(f"{MODOS[m]:20} {mean(c):+6.2f}% {min(c):+6.2f}% {'cumple' if bien else 'descartar'}")


if __name__ == "__main__":
    principal(sys.argv[1:])
