"""Prueba de regresión en CPU y medida de tiempo a igual error en RTX."""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import re
import statistics
import subprocess
import tempfile

import numpy as np
from PIL import Image

RAIZ = Path(__file__).resolve().parents[1]
MODOS = {"base": (), "luz": ("LUZ",), "material": ("MATERIAL",), "ambas": ("LUZ", "MATERIAL")}


def vista(ruta, taller):
    with Image.open(ruta) as imagen:
        x = np.asarray(imagen.convert("RGB"), dtype=float) / 255
    if taller:
        return x
    # Deshacer la película de contraste 1 y volver a sRGB igual que en la medida del 29.
    v = np.minimum(np.where(x <= .04045, x / 12.92, ((x + .055) / 1.055) ** 2.4), .999)
    x = np.minimum(.82 * v / (1 - v), 1)
    return np.where(x <= .0031308, 12.92 * x, 1.055 * x ** (1 / 2.4) - .055)


def zonas(ruta):
    with ruta.open("rb") as f:
        w, h = np.fromfile(f, "<u4", 2).astype(int)
        luz = np.fromfile(f, "<f4").reshape(h, w, 3)
    if not np.isfinite(luz).all():
        raise ValueError(f"Luz no finita en {ruta}")
    return np.array([luz[y*h//4:(y+1)*h//4, x*w//4:(x+1)*w//4].mean((0, 1), dtype=float)
                     for y in range(4) for x in range(4)])


def trazar(args, archivo, tamano, modo, n, cuadro, ref=False, anterior=False):
    taller = archivo.stem == "taller"
    env = {k: v for k, v in os.environ.items() if not k.startswith("FORMIR_")}
    env.update({"FORMIR_PAREJA_" + x: "1" for x in MODOS[modo]})
    env["FORMIR_CRUDO"] = "1"
    if ref:
        env["FORMIR_REFERENCIA"] = "1"
    with tempfile.TemporaryDirectory() as d:
        cmd = [args.anterior if anterior else args.exe, archivo, "--toma", "taller" if taller else "t", d,
               "--cps", "10", "--cuadro", str(cuadro), "--tamano", tamano, "--muestras", str(n), "--sin", "limpiar"]
        if not args.prueba:
            cmd.append("--tarjeta")
            env["FORMIR_RAYOS"] = "tarjeta"
        r = subprocess.run(cmd, env=env, capture_output=True, text=True, encoding="utf8", errors="replace")
        log = r.stdout + r.stderr
        tiempos = re.findall(r"\btrazar=(\d+) descanso=(\d+)", log)
        if r.returncode or (not args.prueba and (len(tiempos) != 1 or "rayos=tarjeta" not in log
                                                 or "se usa el procesador" in log)):
            raise RuntimeError(f"Fallo de trazado en {cmd}\n{log}")
        ms = (int(tiempos[0][0]) - int(tiempos[0][1])) / 1000 if tiempos else None
        png = Path(d) / f"cuadro-{cuadro:04}.png"
        crudo = png.with_suffix(".luz")
        firma = [hashlib.sha256(p.read_bytes()).hexdigest() for p in (png, crudo)]
        return vista(png, taller), zonas(crudo), firma, ms


def medir(args, archivo, tamano):
    nombre = archivo.stem
    simple = nombre == "simple"
    cuadros = range(1 if nombre == "taller" else 4)
    modos = ["base", args.modo]
    if simple and args.prueba:
        modos = list(MODOS)
    print(f"{nombre} {tamano}", flush=True)
    # Las tres tomas de comparación son fijas. En taller la cámara se mueve.
    k = 0 if nombre == "taller" else 7
    n = 2048 if args.prueba else 16384
    ref, luz, _, _ = trazar(args, archivo, tamano, "base", n, k, True, bool(args.anterior))
    datos = {}
    firmas = []
    for modo in modos:
        base = modo == "base"
        antes = base and bool(args.anterior)
        errores = []
        for i in cuadros:
            img, _, firma, _ = trazar(args, archivo, tamano, modo, 256, i, anterior=antes)
            if antes and firma != trazar(args, archivo, tamano, modo, 256, i)[2]:
                raise RuntimeError(f"{nombre} {i} cambió apagado (PNG o luz)")
            if base:
                firmas.append(firma)
            elif not simple and firmas[i] != firma:
                raise RuntimeError(f"{nombre} {i} cambió fuera del caso de una lámpara esférica")
            errores.append(float(np.mean((img - ref) ** 2)))
        media = luz if base else trazar(args, archivo, tamano, modo, n, k, True)[1]
        cambio = (media - luz) / np.maximum(luz, .01)
        sesgo = float(np.max(np.abs(cambio)))
        rmse = math.sqrt(statistics.mean(errores))
        datos[modo] = dict(rmse=rmse, sesgo_max=sesgo, cambio_rgb=cambio.tolist(), tiempos_ms=[])
        print(f"  {modo} RMSE {rmse:.7f}, mayor cambio por zona y canal {sesgo:.4%}", flush=True)
    if not args.prueba:
        # Alternar AB / BA. Una pendiente por pareja de tiradas, sin arranque ni pausas.
        for vuelta in range(args.repeticiones):
            for modo in modos[::1 if vuelta % 2 == 0 else -1]:
                tiempos = [trazar(args, archivo, tamano, modo, m, 0, anterior=bool(args.anterior) and modo == "base")[3]
                           for m in (256, args.largo)]
                if tiempos[1] <= tiempos[0]:
                    raise RuntimeError(f"Tiempo no creciente en {nombre} {modo}")
                datos[modo]["tiempos_ms"].append(tiempos)
        for modo, d in datos.items():
            d["ms_muestra"] = statistics.median((b - a) / (args.largo - 256) for a, b in d["tiempos_ms"])
            print(f"  {modo} {d['ms_muestra']:.6f} ms/muestra")
    for modo, d in datos.items():
        b = datos["base"]
        d["ahorro"] = 1 - (d["rmse"] / b["rmse"]) ** 2 * d.get("ms_muestra", 1) / b.get("ms_muestra", 1)
        if modo != "base":
            print(f"  {modo} ahorro {'de error cuadrático' if args.prueba else 'a igual error'} {d['ahorro']:.2%}")
    return datos


def main():
    p = argparse.ArgumentParser(description=__doc__)
    exe = "formir-pantalla.exe" if os.name == "nt" else "formir-pantalla"
    p.add_argument("--exe", type=Path, default=RAIZ / "salida" / exe)
    p.add_argument("--anterior", type=Path, help="ejecutable de 611898c para identidad y coste de base")
    p.add_argument("--escenas", type=Path, default=RAIZ.parent / "bob-pc-29" / "salida")
    p.add_argument("--taller", type=Path, default=RAIZ.parent / "rtx-28" / "taller.formir")
    p.add_argument("--modo", choices=["ambas", "luz", "material"], default="ambas")
    p.add_argument("--repeticiones", type=int, default=5)
    p.add_argument("--largo", type=int, default=4352)
    p.add_argument("--prueba", action="store_true", help="regresión rápida en procesador, solo simple")
    p.add_argument("--json", type=Path)
    args = p.parse_args()
    if args.repeticiones < 1 or not 256 < args.largo <= 65536:
        p.error("Revisa las repeticiones y la cuenta larga")
    escenas = [(args.escenas / "simple.formir", "128x96" if args.prueba else "640x480")]
    if not args.prueba:
        escenas.extend([(args.escenas / "piezas.formir", "480x270"), (args.escenas / "interior.formir", "480x270"),
                        (args.taller, "960x540")])
    for ruta in [args.exe, args.anterior, *(x[0] for x in escenas)]:
        if ruta and not ruta.is_file():
            p.error(f"Falta {ruta}")
    if not args.anterior:
        print("Base del mismo ejecutable apagado. Sin comprobar identidad con 611898c.")
    informe = {}
    ok = True
    for ruta, tamano in escenas:
        datos = medir(args, ruta, tamano)
        informe[ruta.stem] = datos
        for modo, d in datos.items():
            if modo != "base":
                ok &= d["sesgo_max"] < .005 and d["ahorro"] >= (.03 if ruta.stem == "simple" else -.01)
        if args.json:
            args.json.write_text(json.dumps(informe, indent=2) + "\n", encoding="utf8")
    print("PASA" if ok else "FALLA")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
