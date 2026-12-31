"""Vigila el juego de luz distribuido y su comparación sin ejecutar Vulkan."""
import argparse
import math
import struct
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace

if __package__:
    from .vulkan import comparar, huellas
else:
    from vulkan import comparar, huellas

FALLO_LUZ = "luz_vulkan_tarjeta supera el tope del error relativo"
FALLO_ZONA = "luz_vulkan_tarjeta supera el tope del error por zona"


class ProgramasVulkan(unittest.TestCase):
    def test_programas_de_luz_al_dia(self):
        try:
            huellas.comprobar()
        except (ValueError, OSError) as error:
            self.fail(f"{error}. {huellas.AVISO}")


# Sustituto mínimo de una imagen cuando falta Pillow.
class Foto:
    def __init__(self, ancho, alto, datos):
        self.width, self.height, self.datos = ancho, alto, datos

    def crop(self, caja):
        x0, y0, x1, y1 = caja
        fila = self.width * 3
        return Foto(x1 - x0, y1 - y0, b"".join(self.datos[y*fila + x0*3:y*fila + x1*3] for y in range(y0, y1)))

    def tobytes(self):
        return self.datos


def diferencia(a, b):
    return Foto(a.width, a.height, bytes(abs(x - y) for x, y in zip(a.datos, b.datos)))


def imagen(tamano, datos):
    if comparar.Image is not None:
        return comparar.Image.frombytes("RGB", tamano, datos)
    return Foto(*tamano, datos)


def revelar(luces):
    # Revelado sencillo que aplana las luces fuertes.
    return bytes(round(255 * v / (1 + v)) for v in luces for _ in range(3))


class LuzLineal(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.dir = Path(tmp.name)
        self.tamano = (8, 4)
        self.op = argparse.Namespace(csv=self.dir / "puntos.csv", tamano="8x4", umbral=8, max_puntos=4,
                                     max_error=64, holgura=0.1, tope_luz=comparar.TOPE_LUZ,
                                     tope_zona=comparar.TOPE_ZONA, suelo_luz=comparar.SUELO_LUZ,
                                     **{"tope_" + n: 2.0 for n in comparar.PARES})
        self.foto, self.chops = comparar.foto, comparar.ImageChops
        if self.chops is None:
            comparar.ImageChops = SimpleNamespace(difference=diferencia)
        self.addCleanup(self.reponer)

    def reponer(self):
        comparar.foto, comparar.ImageChops = self.foto, self.chops

    def guardar(self, modo, luz, tamano=None):
        ancho, alto = tamano or self.tamano
        luces = luz if isinstance(luz, list) else [luz] * (ancho * alto)
        carpeta = self.dir / modo
        carpeta.mkdir(exist_ok=True)
        ruta = carpeta / "cuadro-0000.luz"
        ruta.write_bytes(struct.pack("<II", ancho, alto) + b"".join(struct.pack("<fff", v, v, v) for v in luces))
        return ruta

    def fallos(self, a, b, tope=comparar.TOPE_LUZ, zona=comparar.TOPE_ZONA, suelo=comparar.SUELO_LUZ):
        self.op.tope_luz, self.op.tope_zona, self.op.suelo_luz = tope, zona, suelo
        return comparar.comparar_luz(self.op, self.guardar("tarjeta", a), self.guardar("vulkan", b), self.tamano)

    def globales(self, a, b, tope=comparar.TOPE_LUZ, suelo=comparar.SUELO_LUZ):
        return self.fallos(a, b, tope, math.inf, suelo)

    def por_zona(self, a, b, zona=comparar.TOPE_ZONA, suelo=comparar.SUELO_LUZ):
        return self.fallos(a, b, math.inf, zona, suelo)

    def pintar(self, luces, x0, y0, w, h, valor):
        otras = list(luces)
        for y in range(y0, y0 + h):
            for x in range(x0, x0 + w):
                otras[y * self.tamano[0] + x] = valor
        return otras

    def revisar(self, luces, fotos):
        def foto(op, modo, carpeta, programa):
            self.guardar(modo, luces[modo == "vulkan"])
            return imagen(self.tamano, fotos[modo == "vulkan"])
        comparar.foto = foto
        return comparar.revisar(self.op, self.dir, None)

    def test_luz_distinta_con_png_casi_igual(self):
        base = [300.0] * 32
        otra = [600.0] + [400.0] * 31
        a, b = revelar(base), revelar(otra)
        self.assertEqual(sum(abs(x - y) for x, y in zip(a, b)), 3)
        # Solo con el PNG pasaba.
        fa, fb = imagen(self.tamano, a), imagen(self.tamano, b)
        self.assertEqual(comparar.comparar(self.op, fa, fa, fa, fb), [])
        self.assertEqual(self.revisar((base, otra), (a, b)), [FALLO_LUZ, FALLO_ZONA])
        self.assertEqual(self.revisar((base, base), (a, a)), [])

    def test_png_sigue_aparte(self):
        fotos = (bytes([100]) * 96, bytes([200]) * 96)
        fallos = self.revisar((1.0, 1.0), fotos)
        self.assertIn("vulkan_tarjeta supera el tope de la media", fallos)
        self.assertFalse(FALLO_LUZ in fallos)
        # Si fallan los dos, se informan los dos.
        self.assertEqual(self.revisar((1.0, 2.0), fotos), fallos + [FALLO_LUZ, FALLO_ZONA])

    def test_limites_del_tope(self):
        # 5 frente a 4 es exactamente un 25 %.
        self.assertEqual(self.globales(4.0, 5.0, 0.25), [])
        self.assertEqual(self.globales(4.0, 5.0, 0.2499), [FALLO_LUZ])
        self.assertEqual(self.globales(4.0, 4.0, 0), [])
        self.assertEqual(self.globales(4.0, 4.5, 0), [FALLO_LUZ])
        # Sobre el suelo no depende de la exposición.
        self.assertEqual(self.globales(1000.0, 1010.0), [])
        self.assertEqual(self.globales(0.5, 0.505), [])
        self.assertEqual(self.globales(0.5, 0.55), [FALLO_LUZ])
        self.assertEqual(self.globales(-4.0, -4.0), [])
        self.assertEqual(self.globales(-4.0, 4.0), [FALLO_LUZ])
        self.assertEqual(self.globales(1e38, 3e38), [FALLO_LUZ])

    def test_negro_y_un_punto(self):
        self.assertEqual(self.fallos(0.0, 0.0, 0, 0, 0), [])
        self.assertEqual(self.globales(0.0, 1.0), [FALLO_LUZ])
        self.assertEqual(self.globales(1.0, 0.0), [FALLO_LUZ])
        self.tamano = (1, 1)
        self.assertEqual(self.globales(2.0, 2.0), [])
        self.assertEqual(self.globales(2.0, 3.0), [FALLO_LUZ])

    def test_suelo_en_casi_negro(self):
        self.tamano = (32, 32)
        for a, b in ((0.001, 0.002), (0.0, 0.001), (0.001, 0.0)):
            self.assertEqual(self.fallos(a, b), [])
            self.assertEqual(self.fallos(a, b, suelo=0), [FALLO_LUZ, FALLO_ZONA])
        # Una diferencia que sí se nota sigue fallando.
        self.assertEqual(self.fallos(0.001, 0.05), [FALLO_LUZ, FALLO_ZONA])
        # Justo en el suelo se admite; también en zonas incompletas.
        self.tamano = (20, 18)
        for medir, fallo in ((self.globales, FALLO_LUZ), (self.por_zona, FALLO_ZONA)):
            self.assertEqual(medir(0.25, 0.5, 0.02, 0.25), [])
            self.assertEqual(medir(0.25, 0.75, 0.02, 0.25), [fallo])
        # La última zona mide 4×2 y su suelo se cuenta con esos ocho puntos.
        base = [0.0] * (20 * 18)
        self.assertEqual(self.por_zona(base, self.pintar(base, 16, 16, 4, 2, 0.25), 0.1, 0.25), [])
        self.assertEqual(self.por_zona(base, self.pintar(base, 16, 16, 4, 1, 0.75), 0.1, 0.25), [FALLO_ZONA])

    def test_error_pequeno_y_brillante(self):
        self.tamano = (64, 64)
        self.op.tamano = "64x64"
        # 36 puntos duplicados son menos del 1 % de toda la luz y un 14 % de su zona.
        base = [300.0] * (64 * 64)
        otra = self.pintar(base, 20, 36, 6, 6, 600.0)
        a, b = revelar(base), revelar(otra)
        fa, fb = imagen(self.tamano, a), imagen(self.tamano, b)
        self.assertEqual(comparar.comparar(self.op, fa, fa, fa, fb), [])
        self.assertEqual(self.revisar((base, otra), (a, b)), [FALLO_ZONA])
        # Un solo punto muy brillante en una zona tenue.
        base = self.pintar([100.0] * (64 * 64), 48, 16, 16, 16, 1.0)
        self.assertEqual(self.fallos(base, self.pintar(base, 63, 31, 1, 1, 100.0)), [FALLO_ZONA])
        self.assertEqual(self.fallos(base, self.pintar(base, 63, 31, 1, 1, 2.0)), [])

    def test_limites_y_forma_de_las_zonas(self):
        self.tamano = (48, 32)
        base = [4.0] * (48 * 32)
        # 64 de 256 puntos duplicados son exactamente un 25 % de la zona.
        otra = self.pintar(base, 32, 16, 16, 4, 8.0)
        self.assertEqual(self.por_zona(base, otra, 0.25), [])
        self.assertEqual(self.por_zona(base, otra, 0.2499), [FALLO_ZONA])
        self.assertEqual(self.por_zona(base, base, 0), [])
        # El mismo error repartido entre dos zonas vecinas queda en un 12.5 %.
        self.assertEqual(self.por_zona(base, self.pintar(base, 24, 16, 16, 4, 8.0), 0.2), [])
        self.assertEqual(self.por_zona(base, self.pintar(base, 32, 14, 16, 4, 8.0), 0.2), [])
        # En vertical sigue dentro de una sola zona.
        self.assertEqual(self.por_zona(base, self.pintar(base, 44, 16, 4, 16, 8.0), 0.2), [FALLO_ZONA])

    def test_vacio_e_invalido(self):
        for tamano in ((0, 0), (4, 0), (0, 2)):
            ruta = self.guardar("vacio", 0.0, tamano)
            with self.assertRaises(SystemExit):
                comparar.comparar_luz(self.op, ruta, ruta, tamano)
        buena = self.guardar("tarjeta", 1.0)
        vacia = self.dir / "nada.luz"
        vacia.write_bytes(b"")
        corta = self.dir / "corta.luz"
        corta.write_bytes(buena.read_bytes()[:-1])
        malas = [self.dir / "falta.luz", vacia, corta, self.guardar("otra", 1.0, (4, 8)),
                 self.guardar("nan", float("nan")), self.guardar("inf", float("inf"))]
        for mala in malas:
            for par in ((buena, mala), (mala, buena)):
                with self.assertRaises(SystemExit):
                    comparar.comparar_luz(self.op, *par, self.tamano)


if __name__ == "__main__":
    unittest.main()
