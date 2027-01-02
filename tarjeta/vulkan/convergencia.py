"""Mide el error de dos series con N y 4N muestras sobre la misma escena."""
from argparse import ArgumentParser
from itertools import combinations
from math import sqrt
from pathlib import Path
from PIL import Image, ImageChops, ImageStat


def separar(mse_n, mse_4n):
    # E[MSE(N)] = sesgo^2 + varianza/N. Incluye la cuantización en el residuo.
    ruido = min(mse_4n, max(0, (mse_n - mse_4n) / 3))
    return sqrt(ruido), sqrt(mse_4n - ruido)


def medir(a, b, archivo):
    if a.size != b.size:
        raise ValueError("Dimensiones distintas")
    delta = ImageChops.difference(a, b)
    delta.save(archivo)
    stat = ImageStat.Stat(delta)
    return sum(stat.mean) / 3, sum(stat.sum2) / sum(stat.count)


def comparar(raiz, cuadro, n):
    for a, b in combinations(("cpu", "dx", "vk"), 2):
        errores = []
        for muestras in (n, 4*n):
            def leer(api):
                with Image.open(raiz / f"{api}-{muestras}" / f"cuadro-{cuadro:04}.png") as im:
                    return im.convert("RGB")
            ruta = raiz / f"dif-{cuadro}-{a}-{b}-{muestras}.png"
            mae, mse = medir(leer(a), leer(b), ruta)
            errores.append(mse)
            print(f"{ruta.name} MAE={mae:.5f} RMS={sqrt(mse):.5f}")
        ruido, fijo = separar(*errores)
        print(f"Estimación RMS a {4*n} muestras con ruido proporcional a 1/sqrt(N)"
              f"  ruido={ruido:.5f}  residuo={fijo:.5f}")


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("raiz", type=Path)
    parser.add_argument("cuadro", type=int)
    parser.add_argument("--n", type=int, default=512)
    args = parser.parse_args()
    comparar(args.raiz, args.cuadro, args.n)
