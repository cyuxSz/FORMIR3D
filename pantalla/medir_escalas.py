"""Comparación de recetas por pasos. Ejecutar desde la raíz con el visor de pantalla compilado."""
import argparse
import json
import os
import re
from pathlib import Path
import statistics
import subprocess

from PIL import Image, ImageChops, ImageStat

parser = argparse.ArgumentParser()
parser.add_argument("render", type=Path)
parser.add_argument("salida", type=Path)
parser.add_argument("--tarjeta", action="store_true")
parser.add_argument("--vueltas", type=int, default=3)
args = parser.parse_args()
raiz = args.salida
raiz.mkdir(parents=True, exist_ok=True)


def escena(modo, normal=False):
    p = json.loads(Path(__file__).with_name("tres-escalas.formir").read_text())
    for m in p["modulos"][0]["datos"]["materiales"].values():
        pasos = m["pasos"]
        if modo in ("base", "apagado"):
            m["pasos"] = ["base = ruido en=lugar mide=12 sal=1 pierde=0.2",
                          "salida color=color+0.08*base alto=0.2*base"]
            if modo == "apagado":
                m["pasos"][:0] = [s.replace("fuerza=1", "fuerza=0") for s in pasos[:3]]
        elif modo == "antes":
            # Mismo acabado y mezcla de colores, con una sola medida.
            m["pasos"] = ["dibujo = ruido en=lugar mide=12 sal=1 pierde=0.2",
                          re.sub(r"\bde=\S+", "de=dibujo", pasos[3]),
                          pasos[4], pasos[5].replace("color=tono", "color=tono+0.04*dibujo alto=0.2*dibujo")]
    if normal:
        # Cuatro placas chicas en un cuarto con piso y cajas de un solo color, como en una toma cualquiera.
        for n, (x, y) in enumerate([(-420, 260), (-200, 330), (40, 300), (260, 340), (460, 250)]):
            p["piezas"].append({"nombre": f"Caja{n}", "x": x, "y": y, "pasos": [{"nombre": "c", "tipo": "caja", "medidas": {"ancho": 150, "fondo": 90, "alto": 260}}]})
        p["piezas"].append({"nombre": "Piso", "z": -10, "pasos": [{"nombre": "p", "tipo": "caja", "medidas": {"ancho": 2400, "fondo": 2400, "alto": 10}}]})
        ojo = p["modulos"][1]["datos"]["tomas"][0]["camara"][0]
        ojo.update(desde=[200, -1500, 500], abertura=26)
    archivo = raiz / (modo + ("-normal" if normal else "") + ".formir")
    archivo.write_text(json.dumps(p))
    return archivo


def foto(modo, nombre, tamano="480x120", muestras=64, tarjeta=False, normal=False):
    carpeta = raiz / nombre
    cmd = [args.render.resolve(), escena(modo, normal), "--toma", "Muestras", carpeta,
           "--cuadro", "0", "--tamano", tamano, "--muestras", str(muestras), "--medir-arranque", "--sin", "limpiar,grano"]
    if tarjeta:
        cmd.append("--tarjeta")
    inicio = sum(os.times()[2:4])
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    # Tiempo de procesador: no depende de qué más corra en la máquina.
    tiempo = sum(os.times()[2:4]) - inicio
    carpeta.with_suffix(".log").write_text(r.stdout)
    if r.returncode or (tarjeta and "tarjeta: rayos=" not in r.stdout):
        raise RuntimeError(r.stdout)
    print(nombre, round(tiempo, 3), flush=True)
    return carpeta / "cuadro-0000.png", tiempo


if args.tarjeta:
    cpu = foto("ahora", "cpu", "192x48", 256)[0]
    gpu = foto("ahora", "gpu", "192x48", 256, True)[0]
    dif = ImageChops.difference(Image.open(cpu).convert("RGB"), Image.open(gpu).convert("RGB"))
    media = statistics.mean(ImageStat.Stat(dif).mean)
    print("Diferencia media /255", media)
    assert media < 0.5
else:
    base, apagado, ahora = (foto(m, m + "-chica", "240x60", 32)[0].read_bytes() for m in ("base", "apagado", "ahora"))
    # Si «ahora» saliera igual, la foto sería la vista rápida, sin materiales.
    assert base == apagado and base != ahora
    print("Apagado idéntico byte por byte")
    for normal, medida, muestras in ((False, "480x120", 64), (True, "240x160", 64)):
        tiempos = {"antes": [], "ahora": []}
        for i in range(args.vueltas):
            for modo in (list(tiempos) if i % 2 == 0 else list(reversed(tiempos))):
                tiempos[modo].append(foto(modo, f"{modo}{i}-{int(normal)}", medida, muestras, normal=normal)[1])
        a, b = map(min, tiempos.values())
        print("Escena normal:" if normal else "Solo materiales:", "mejor tiempo", a, b, "cambio %", (b / a - 1) * 100, flush=True)
    for modo in tiempos:
        foto(modo, modo, "960x240", 128)
