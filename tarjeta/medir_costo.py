"""Mide el costo de un cuadro y comprueba sobrecosto e identidad de imagen con --costo.

Ejemplo:
    python tarjeta/medir_costo.py salida/formir-pantalla tarjeta/medir.formir medir --tamano 640x360 --muestras 16 --tarjeta
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import time


def correr(cmd):
    t0 = time.perf_counter()
    r = subprocess.run(cmd, capture_output=True, encoding="utf-8")
    dt_ms = (time.perf_counter() - t0) * 1000.0
    if r.returncode != 0:
        raise SystemExit(f"Falló ({r.returncode}): {' '.join(cmd)}\n{r.stdout}{r.stderr}")
    return dt_ms, r.stdout


def huella(ruta):
    return hashlib.sha256(Path(ruta).read_bytes()).hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("ejecutable", type=Path)
    p.add_argument("proyecto", type=Path)
    p.add_argument("toma")
    p.add_argument("--tamano", default="640x360")
    p.add_argument("--cps", type=int, default=10)
    p.add_argument("--cuadro", type=int, default=0)
    p.add_argument("--muestras", type=int, default=16)
    p.add_argument("--veces", type=int, default=3)
    p.add_argument("--tarjeta", action="store_true")
    args = p.parse_args()
    if args.veces < 1:
        p.error("--veces debe ser al menos 1")

    base = [
        str(args.ejecutable.resolve()),
        str(args.proyecto.resolve()),
        "--toma", args.toma,
    ]
    comunes = [
        "--tamano", args.tamano,
        "--cps", str(args.cps),
        "--cuadro", str(args.cuadro),
        "--muestras", str(args.muestras),
    ]
    if args.tarjeta:
        comunes.append("--tarjeta")

    nombre_png = f"cuadro-{args.cuadro:04d}.png"
    sin_ms = []
    con_ms = []
    ultimo_json = None
    tabla = ""

    with tempfile.TemporaryDirectory(prefix="costo-", dir=".") as tmp:
        raiz = Path(tmp)
        for i in range(args.veces):
            d_sin = raiz / f"sin-{i}"
            d_con = raiz / f"con-{i}"
            dt_a, _ = correr(base + [str(d_sin)] + comunes)
            dt_b, out_b = correr(base + [str(d_con)] + comunes + ["--costo", "--json"])
            if huella(d_sin / nombre_png) != huella(d_con / nombre_png):
                raise SystemExit(f"La imagen cambió con --costo en la vuelta {i + 1}")
            sin_ms.append(dt_a)
            con_ms.append(dt_b)
            ultimo_json = json.loads(out_b)
        _, tabla = correr(base + comunes + ["--costo"])

    sin_ms.sort()
    con_ms.sort()
    med_sin = sin_ms[len(sin_ms) // 2]
    med_con = con_ms[len(con_ms) // 2]
    resumen = {
        "modo": "tarjeta" if args.tarjeta else "procesador",
        "imagen_identica": True,
        "mediana_sin_costo_ms": round(med_sin, 2),
        "mediana_con_costo_ms": round(med_con, 2),
        "diferencia_pct": round((med_con - med_sin) / max(med_sin, 1e-6) * 100.0, 2),
        "informe": ultimo_json,
    }
    print(tabla, end="")
    print(json.dumps(resumen, ensure_ascii=False, indent=2))


if __name__ == "__main__":
    main()
