"""Con Pillow y formir-pantalla ya construido, desde la raíz del proyecto."""
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image, ImageChops, ImageStat

AQUI = Path(__file__).resolve().parent


def escena():
    proyecto = json.loads((AQUI / "medir.formir").read_text(encoding="utf8"))
    pantalla, guion = [m["datos"] for m in proyecto["modulos"]]
    imagen = pantalla["imagen"]["medir"]
    imagen.update(limpiar=0, entorno=dict(fuerza=0))
    return proyecto, pantalla, imagen, guion["tomas"][0]


def comparar(nombre, proyecto, cuadros=1, media=0.25, maximo=255, extra=()):
    with tempfile.TemporaryDirectory(dir=AQUI.parent) as carpeta:
        raiz = Path(carpeta)
        archivo = raiz / "toma.formir"
        archivo.write_text(json.dumps(proyecto), encoding="utf8")
        fotos = []
        for modo in ("cpu", "gpu"):
            destino = raiz / modo
            rango = "0" if cuadros == 1 else f"0-{cuadros - 1}"
            orden = [sys.argv[1], archivo, "--toma", "medir", destino, "--cuadro", rango,
                     "--cps", "10", "--tamano", "192x128", "--muestras", "16", *extra]
            if modo == "gpu":
                orden.append("--tarjeta")
            salida = subprocess.run(orden, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            texto = salida.stdout.decode("utf8", errors="replace")
            if salida.returncode or "se usa el procesador" in texto:
                raise AssertionError(texto)
            envios = re.findall(r"tarjeta: us .*envios=[1-9][0-9]*", texto)
            if len(envios) != (cuadros if modo == "gpu" else 0):
                raise AssertionError(f"{nombre} {modo}, envíos inesperados. {texto}")
            fotos.append([Image.open(destino / f"cuadro-{i:04}.png").convert("RGB")
                          for i in range(cuadros)])
        for a, b in zip(*fotos):
            diferencia = ImageChops.difference(a, b)
            error = max(ImageStat.Stat(diferencia).mean)
            pico = max(x[1] for x in diferencia.getextrema())
            print(nombre, "media por canal", error, "máximo", pico)
            assert error <= media and pico <= maximo
        return fotos[1]


def cielo():
    for efecto in ("estrellas", "nebulosa"):
        proyecto, _, imagen, toma = escena()
        imagen["entorno"][efecto] = 2
        # Mirando al lado opuesto a las piezas. Trasladar sin girar y luego girar.
        toma["camara"] = [dict(segundo=t, desde=[x, -200, 20], hacia=[x + giro, -400, 20],
                               abertura=34) for t, x, giro in [(0, 0, 0), (0.1, 8, 0), (0.2, 8, 1)]]
        a, b, c = comparar(efecto, proyecto, 3, media=0.03, maximo=4)
        # Al pasar a bytes, revelar añade medio escalón aleatorio aun sin grano.
        assert a.getbbox() and max(x[1] for x in ImageChops.difference(a, b).getextrema()) <= 1
        assert max(x[1] for x in ImageChops.difference(b, c).getextrema()) > 1


def espacio():
    proyecto, pantalla, imagen, toma = escena()
    imagen.update(ambiente="espacio", entorno=dict(fuerza=3))
    toma["luces"] = [dict(tipo="sol", direccion=[0.4, -0.5, 1], tamano=18, fuerza=3),
                     dict(tipo="punto", lugar=[400, 400, 400], fuerza=20)]
    # Debe quedar un sol nítido, sin aporte del cielo ni de la lámpara suelta.
    dura, = comparar("espacio", proyecto)
    imagen["licencias"] = ["sombras", "relleno"]
    suave, = comparar("con relleno", proyecto)
    assert ImageStat.Stat(dura).mean[0] < ImageStat.Stat(suave).mean[0]

    # La pieza queda entre el sol y el planeta. Con licencia sí le hace sombra.
    proyecto["piezas"].pop(0)
    pantalla["figuras"] = [dict(nombre="Base", detalle=5, partes=[
        dict(nombre="mar", tipo="bola", medidas=dict(diametro=100))])]
    pantalla["materiales"] = dict(Base=dict(tipo="planeta", escala=50, otro="#9a7f52"))
    toma["piezas"]["Pieza"] = [dict(segundo=0, mueve=[0, 0, 55])]
    toma["luces"] = [dict(tipo="sol", direccion=[0, 0, 1], fuerza=3)]
    toma["camara"] = [dict(segundo=0, desde=[0, -200, 100], hacia=[0, 0, 0], abertura=40)]
    imagen["licencias"] = []
    libre, = comparar("planeta", proyecto, media=0.5)
    imagen["licencias"] = ["sombras"]
    sombra, = comparar("planeta con sombra", proyecto, media=0.5)
    assert ImageStat.Stat(libre).mean[0] > ImageStat.Stat(sombra).mean[0]
    pantalla["materiales"]["Base"].update(cine=True, semilla=2**40 + 9)
    comparar("semilla de planeta", proyecto, media=0.75)


def lamparas():
    proyecto, _, _, toma = escena()
    for n in (8, 9, 32):
        # Todas se cruzan en el mismo disco. La última aporta casi toda la luz.
        toma["luces"] = [dict(tipo="punto", lugar=[-48, -60, 96], tamano=42,
                              fuerza=0.01 if i < n - 1 else 3) for i in range(n)]
        foto, = comparar(f"{n} lámparas", proyecto)
        assert ImageStat.Stat(foto).mean[0] > 10


def numeros():
    proyecto, pantalla, imagen, toma = escena()
    imagen.update(lente=dict(apertura=5), niebla=dict(densidad=1))
    suelta, = comparar("números sueltos", proyecto, extra=("--sin", "reparto"))
    regular, = comparar("reparto", proyecto)
    assert suelta.tobytes() != regular.tobytes()

    # Misma mitad baja, distinta alta. El tercer caso cruza 2^32 al sumar las capas.
    imagen["entorno"].update(nebulosa=1, estrellas=1)
    acarreo = (-1 * pow(101, -1, 2**32)) % 2**32
    fotos = []
    for semilla in (7, 2**52 + 7, acarreo, 40000001):
        pantalla["materiales"] = dict(Base=dict(tipo="madera", semilla=semilla))
        foto, = comparar(f"semilla {semilla}", proyecto, media=0.5)
        fotos.append(foto.tobytes())
    assert len(set(fotos)) == len(fotos)
    pantalla["materiales"] = dict(Base=dict(tipo="pintura_descascarada", semilla=2**48 + 1))
    toma["luces"] *= 9
    comparar("receta, nueve luces y números sueltos", proyecto, media=0.75,
             extra=("--sin", "reparto"))


if __name__ == "__main__":
    cielo()
    espacio()
    lamparas()
    numeros()
