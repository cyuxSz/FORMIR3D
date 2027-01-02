"""Compara PNG del mismo cuadro con el procesador, Direct3D y Vulkan."""
from argparse import ArgumentParser
from pathlib import Path
from PIL import Image, ImageChops, ImageStat

def comparar(a, b, ruta):
    if a.size != b.size:
        raise ValueError("Los cuadros tienen tamaños distintos")
    delta = ImageChops.difference(a, b)
    delta.save(ruta)
    media = sum(ImageStat.Stat(delta).mean) / 3
    pico = max(x[1] for x in delta.getextrema())
    print(f"{ruta}  MAE RGB de 8 bits = {media:.6f}  máximo = {pico}")

if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    for nombre in ("cpu", "dx", "vk", "salida"):
        parser.add_argument(nombre, type=Path)
    args = parser.parse_args()
    args.salida.mkdir(parents=True, exist_ok=True)
    cpu, dx, vk = (Image.open(p).convert("RGB") for p in (args.cpu, args.dx, args.vk))
    comparar(cpu, dx, args.salida / "cpu-dx.png")
    comparar(cpu, vk, args.salida / "cpu-vk.png")
    comparar(dx, vk, args.salida / "dx-vk.png")
