"""Comparación por escena. Requiere numpy y Pillow. Ejecutar desde la raíz."""
import argparse
import os
from pathlib import Path
import re
from statistics import median
import subprocess
import time

import numpy as np
from PIL import Image


def cuadro(a, destino, ajustes, muestras, referencia=False, programa=None):
    destino.mkdir(parents=True, exist_ok=False)
    env = dict(os.environ, FORMIR_RAYOS=a.rayos, FORMIR_LUCES="", FORMIR_AZAR="", FORMIR_MANO="",
               FORMIR_ZONAS="0" if a.mano_corta else "1",
               FORMIR_REFERENCIA=str(int(referencia)))
    env.update(ajustes)
    cmd = [programa or a.programa, a.proyecto, "--toma", a.toma, str(destino), "--cuadro", str(a.cuadro),
           "--tamano", a.tamano, "--muestras", str(muestras)]
    if a.rayos != "cpu":
        cmd.append("--tarjeta")
    inicio = time.perf_counter()
    p = subprocess.run(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    segundos = time.perf_counter() - inicio
    (destino / "registro.txt").write_bytes(p.stdout)
    log = p.stdout.decode("utf8", "replace")
    if p.returncode or (a.rayos != "cpu" and f"rayos={a.rayos} " not in log):
        raise RuntimeError(log)
    if a.rayos != "cpu":
        segundos = int(re.search(r" trazar=(\d+)", log)[1]) / 1e6
    zonas = {(int(x), int(y)): float(m) for x, y, m in re.findall(r"zona (\d) (\d) (\S+)", log)}
    if not a.mano_corta and len(zonas) != 16:
        raise RuntimeError(log)
    ruta, = destino.glob("*.png")
    with Image.open(ruta) as foto:
        if f"{foto.width}x{foto.height}" != a.tamano:
            raise ValueError(foto.size)
        rgb = np.asarray(foto.convert("RGB"), dtype=float) / 255
    return segundos, rgb, np.array([zonas[k] for k in sorted(zonas)]), ruta.read_bytes()


def comparar_mano(a):
    if a.rayos == "tarjeta":
        raise ValueError("La búsqueda manual requiere --rayos mano o cpu")
    casos = {"base": ({}, a.programa), "corta": ({"FORMIR_MANO": "corta"}, a.programa)}
    if a.anterior:
        casos["anterior"] = ({}, a.anterior)
    tiempos = {k: [] for k in casos}
    original = None
    for vuelta in range(6):
        orden = list(casos)
        i = vuelta % len(orden)
        for nombre in orden[i:] + orden[:i]:
            ajustes, programa = casos[nombre]
            t, _, _, png = cuadro(a, a.salida / f"{nombre}-{vuelta}", ajustes, 1024, programa=programa)
            if original is None:
                original = png
            if png != original:
                raise ValueError(f"PNG distinto en {nombre}, vuelta {vuelta}")
            tiempos[nombre].append(t)
    for nombre, valores in tiempos.items():
        print(f"{nombre} PNG idéntico, mediana={median(valores):.5f}s")


def medir(a):
    _, ref, lineal, _ = cuadro(a, a.salida / "referencia", {}, 16384, True)
    casos = {"base": {}, "escena": {"FORMIR_LUCES": "escena"}, "forzar": {"FORMIR_LUCES": "probar"}}
    casos["azar32"] = {"FORMIR_AZAR": "32"}
    casos["juntos"] = {"FORMIR_LUCES": "escena", "FORMIR_AZAR": "32"}
    tiempos = {k: [] for k in casos}
    datos = {}
    for vuelta in range(len(casos)):
        orden = list(casos)
        for nombre in orden[vuelta:] + orden[:vuelta]:
            t, rgb, zonas, png = cuadro(a, a.salida / f"{nombre}-{vuelta}", casos[nombre], 1024)
            tiempos[nombre].append(t)
            if nombre in datos and png != datos[nombre][2]:
                raise ValueError(f"{nombre} no es reproducible")
            datos[nombre] = np.sqrt(np.mean((rgb - ref)**2)), zonas, png
    base = median(tiempos["base"])
    error = datos["base"][0]
    for nombre, (rmse, zonas, png) in datos.items():
        t = median(tiempos[nombre])
        equivalente = t * (rmse / error)**2
        delta = zonas - lineal
        bien = np.all(np.abs(delta) <= 0.001 + 0.01 * np.abs(lineal))
        print(f"{nombre} {t:.5f}s RMSE={rmse:.7f} tiempo estimado a igual error={equivalente:.5f}s "
              f"ganancia={1-equivalente/base:.2%} zonas={'OK' if bien else 'REVISAR'}")
        print("Diferencias de luz por zona (columnas x, filas y)", delta.reshape(4, 4).T)
        if nombre == "escena" and a.interior and png != datos["base"][2]:
            raise ValueError("Cambió interior en modo escena")


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("programa")
    ap.add_argument("proyecto")
    ap.add_argument("toma")
    ap.add_argument("tamano", help="resolución original, ANCHOxALTO")
    ap.add_argument("salida", type=Path)
    ap.add_argument("--rayos", choices=["mano", "tarjeta", "cpu"], default="mano")
    ap.add_argument("--cuadro", type=int, default=0)
    ap.add_argument("--interior", action="store_true", help="exigir PNG idéntico en modo escena")
    ap.add_argument("--mano-corta", action="store_true", help="solo A, comprobar identidad de los PNG")
    ap.add_argument("--anterior", help="en la prueba A incluir el ejecutable previo, sin interruptores")
    args = ap.parse_args()
    if args.mano_corta:
        comparar_mano(args)
    else:
        medir(args)
