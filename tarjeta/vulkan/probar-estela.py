"""Comprueba el fondo al cortarse un chorro sobre una cámara fija."""
from argparse import ArgumentParser
from pathlib import Path

from PIL import Image, ImageChops, ImageStat


def comprobar(carpeta, ultimo, fondo, zona):
    if not 0 <= ultimo < fondo - 1:
        raise ValueError("Hace falta al menos un cuadro entre el chorro y el fondo")

    def recorte(k):
        with Image.open(carpeta / f"cuadro-{k:04}.png") as im:
            x, y, fin_x, fin_y = zona
            if not (0 <= x < fin_x <= im.width and 0 <= y < fin_y <= im.height):
                raise ValueError("Zona fuera de la imagen")
            return im.crop(zona).convert("RGB")

    referencia = recorte(fondo)
    for k in range(ultimo, fondo):
        delta = ImageChops.difference(recorte(k), referencia)
        media = sum(ImageStat.Stat(delta).mean) / 3
        pico = max(b for _, b in delta.getextrema())
        print(f"cuadro={k} MAE={media:.5f} pico={pico}")
        if k == ultimo and media <= 1:
            raise ValueError("La zona elegida no distingue el chorro del fondo")
        # El fondo estático admite un nivel de cuantización por canal.
        if k > ultimo and pico > 1:
            raise ValueError(f"Queda señal en el fondo del cuadro {k}")


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("carpeta", type=Path)
    parser.add_argument("ultimo", type=int, help="último cuadro con chorro en la zona")
    parser.add_argument("fondo", type=int, help="cuadro de referencia sin chorro")
    parser.add_argument("zona", type=int, nargs=4, metavar=("X", "Y", "FIN_X", "FIN_Y"))
    args = parser.parse_args()
    comprobar(args.carpeta, args.ultimo, args.fondo, args.zona)
