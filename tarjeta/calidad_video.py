"""Compara cuadros ya revelados con una referencia. Requiere NumPy y Pillow.

El borde incluye los dos extremos de un salto RGB de al menos 10 niveles
entre vecinos horizontales o verticales de la referencia. La máscara se
calcula sin mirar los resultados. El parpadeo compara el cambio de error,
para descontar el movimiento real. Todas las medias absolutas son RGB / 255.
"""
import argparse
import json
from pathlib import Path

import numpy as np
from PIL import Image


def leer(ruta):
    with Image.open(ruta) as im:
        return np.asarray(im.convert("RGB"), dtype=np.float32)


def bordes(ref, salto):
    mascara = np.zeros(ref.shape[:2], bool)
    for eje in (0, 1):
        cambios = np.abs(np.diff(ref, axis=eje)).max(axis=2) >= salto
        vista = np.swapaxes(mascara, 0, eje)
        cambios = np.swapaxes(cambios, 0, eje)
        vista[1:] |= cambios
        vista[:-1] |= cambios
    return mascara


def medir(referencia, carpeta, salto):
    cuadros = sorted(referencia.glob("cuadro-*.png"))
    if len(cuadros) < 2 or [p.name for p in cuadros] != sorted(p.name for p in carpeta.glob("cuadro-*.png")):
        raise ValueError("Se necesitan los mismos dos o más cuadros en ambas carpetas")
    anterior = None
    totales = np.zeros(4)
    cuentas = np.zeros(4)
    for ruta in cuadros:
        ref = leer(ruta)
        salida = leer(carpeta / ruta.name)
        if salida.shape != ref.shape:
            raise ValueError(f"Tamaño diferente en {ruta.name}")
        error = (salida - ref) / 255
        borde = bordes(ref, salto)
        for i, grupo in enumerate((error, error[borde], error[~borde])):
            totales[i] += np.abs(grupo).sum(dtype=np.float64)
            cuentas[i] += grupo.size
        if anterior is not None:
            totales[3] += np.abs(error - anterior).sum(dtype=np.float64)
            cuentas[3] += error.size
        anterior = error
    if not cuentas.all():
        raise ValueError("La referencia necesita tanto bordes como zonas lisas")
    return dict(zip(("error", "bordes", "liso", "parpadeo"), totales / cuentas))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("referencia", type=Path)
    parser.add_argument("carpetas", nargs="+", type=Path)
    parser.add_argument("--salto", type=int, default=10)
    parser.add_argument("--exigir-176", action="store_true", help="Aplica las metas a la última carpeta")
    args = parser.parse_args()
    objetivos = dict(bordes=0.0069, liso=0.0011, parpadeo=0.0016)
    for carpeta in args.carpetas:
        resultado = medir(args.referencia, carpeta, args.salto)
        print(json.dumps(dict(carpeta=str(carpeta), salto=args.salto, **resultado)))
    if args.exigir_176:
        fallas = [k for k, limite in objetivos.items() if resultado[k] > limite]
        if fallas:
            raise SystemExit("Fuera de meta en " + ", ".join(fallas))


if __name__ == "__main__":
    main()
