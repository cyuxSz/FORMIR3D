"""Compara píxeles, continuidad, tiempo y estructuras de rayos. Requiere Pillow."""
import argparse
import json
import re
import subprocess
import tempfile
import time
from pathlib import Path

from PIL import Image


def cobertura(im, toma):
    if toma == "giro":
        # Píxeles cubiertos en un anillo alejado del eje de la lámina.
        return sum(im.getpixel((x, y)) > 4 for x in range(66, 126) for y in range(18, 78)
                   if 20**2 < (x - 95.5)**2 + (y - 47.5)**2 < 29**2)
    return sum(any(im.getpixel((x, y)) > 4 for y in range(44, 52)) for x in range(192))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("render", type=Path)
    p.add_argument("--antes", type=Path, help="binario previo a estelas (611898c) para la comparación apagada")
    p.add_argument("--tarjeta", action="store_true")
    args = p.parse_args()
    args.render = args.render.resolve()
    if args.antes is not None:
        args.antes = args.antes.resolve()
    proyecto = Path(__file__).resolve().parents[1] / "ejemplos" / "estelas.formir"
    salida = Path("salida")
    salida.mkdir(exist_ok=True)
    raiz = Path(tempfile.mkdtemp(prefix="estelas-", dir=salida))
    print(raiz)
    base = json.loads(proyecto.read_text(encoding="utf-8"))
    imagenes = base["modulos"][0]["datos"]["imagen"]
    for m in imagenes.values():
        del m["estelas"]
    original = raiz / "original.formir"
    original.write_text(json.dumps(base), encoding="utf-8")
    for toma in imagenes:
        fotos, cuenta = [], []
        for modo in ("original", "sin", "con", "repite"):
            carpeta = raiz / f"{toma}-{modo}"
            exe = (args.antes or args.render) if modo == "original" else args.render
            cmd = [exe, original if modo == "original" else proyecto, "--toma", toma, carpeta,
                   "--cuadro", "0", "--tamano", "192x96", "--medir-arranque"]
            if modo == "sin":
                cmd.extend(["--sin", "estelas"])
            if args.tarjeta:
                cmd.append("--tarjeta")
            inicio = time.perf_counter()
            r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                               encoding="utf-8", errors="replace")
            ms = (time.perf_counter() - inicio) * 1000
            carpeta.with_suffix(".log").write_text(r.stdout, encoding="utf-8")
            if r.returncode or (args.tarjeta and "tarjeta: rayos=" not in r.stdout):
                raise SystemExit(f"Falló la ruta solicitada para {carpeta}\n{r.stdout}")
            with Image.open(carpeta / "cuadro-0000.png") as im:
                fotos.append(im.convert("RGBA").tobytes())
                cuenta.append(cobertura(im.convert("L"), toma))
            datos = re.findall(r"\b(?:poses|bosques|separados|fijos|ajustes|cimas|estructura_bytes|"
                               r"temporal_bytes|construcciones|blas|ajustes_blas|ajustes_tlas)=\d+", r.stdout)
            print(toma, modo, f"{ms:.0f} ms", f"cobertura={cuenta[-1]}", *datos)
        if fotos[0] != fotos[1] or fotos[2] != fotos[3] or cuenta[2] < 1.5 * cuenta[1]:
            raise SystemExit(f"{toma} perdió identidad, repetibilidad o cobertura")
        if cuenta[2] < (1200 if toma == "giro" else 120):
            raise SystemExit(f"Quedan huecos en {toma}")


if __name__ == "__main__":
    main()
