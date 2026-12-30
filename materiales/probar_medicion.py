"""Controles del protocolo con datos sintéticos. No ejecuta el render."""
from pathlib import Path
from tempfile import TemporaryDirectory
import json
import unittest

from medir_mejoras import BITS, entorno, escenas, paridad, referencia, tiempos, criterio


class Medicion(unittest.TestCase):
    def test_escenas(self):
        with TemporaryDirectory(dir=Path(__file__).parent) as d:
            lejos = set()
            for ruta, toma in escenas(Path(d)):
                datos = json.loads(Path(ruta).read_text(encoding="utf8"))["modulos"][0]["datos"]
                self.assertEqual(set(datos["materiales"]), {"Base", "Pieza"})
                lejos.add("relieve_lejos" in datos["imagen"][toma])
            self.assertEqual(lejos, {True, False})

    def test_interruptores(self):
        valores = {tuple(entorno(m)["FORMIR_MATERIA_" + b] for b in BITS) for m in range(4)}
        self.assertEqual(len(valores), 4)
        self.assertEqual(tuple(entorno(2)["FORMIR_MATERIA_" + b] for b in BITS), ("0", "1", "0"))
        self.assertEqual(tuple(entorno(4)["FORMIR_MATERIA_" + b] for b in BITS), ("0", "1", "1"))

    def test_punto_y_lados(self):
        for modo in range(7):
            self.assertEqual(entorno(modo)["FORMIR_MATERIA_PUNTO"], str(int(modo == 5)))
            self.assertEqual(entorno(modo)["FORMIR_MATERIA_LADOS"], str(int(modo == 6)))
        with TemporaryDirectory(dir=Path(__file__).parent) as d:
            nombres = {Path(r).stem for r, _ in escenas(Path(d))}
            self.assertTrue({"concreto", "tierra", "suelos_lejos", "pared", "fundido"} <= nombres)

    def test_diferencia(self):
        with TemporaryDirectory(dir=Path(__file__).parent) as d:
            a, b = Path(d)/"a", Path(d)/"b"
            a.write_bytes(b"abc")
            b.write_bytes(b"abd")
            png = dict.fromkeys(range(-1, 4), a)
            paridad(png)
            for m in (-1, 0):
                with self.assertRaises(ValueError):
                    paridad({**png, m: b})

    def test_tiempos(self):
        bien = "tarjeta: rayos=mano armar_us=1\ntarjeta: us abrir=1 trazar=98 descanso=0 total=123 bytes=9"
        self.assertEqual(tiempos(bien), (98, 123, "mano"))
        for mal in ("", "se usa el procesador", bien + bien, bien.replace("98", "0")):
            with self.assertRaises(ValueError):
                tiempos(mal)
        self.assertTrue(criterio([-1, 7]))
        self.assertFalse(criterio([-1.01, 10]))
        self.assertFalse(criterio([2.99]))
        trazado = {-1: [90, 100, 110], 0: [130, 120, 125]}
        self.assertEqual((referencia(trazado, "a1ac11e"), referencia(trazado, None)), (100, 125))


if __name__ == "__main__":
    unittest.main()
