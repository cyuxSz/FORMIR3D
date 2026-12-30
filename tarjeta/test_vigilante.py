import struct
import tempfile
import unittest
from pathlib import Path

import numpy as np
from vigilante import analizar, calibrar


class Vigilante(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.dir = Path(tmp.name)
        self.rgb = np.ones((7, 24, 32, 3), dtype="<f4")
        self.rgb *= np.linspace(1, 1.06, 7)[:, None, None, None]
        self.rgb[:, :10] *= 2  # Borde horizontal permanente.
        for k in range(7):
            self.guardar(k)
        self.limites = calibrar(analizar(self.dir)[1])

    def ruta(self, k):
        return self.dir / f"cuadro-{k:04}.luz"

    def guardar(self, k):
        self.ruta(k).write_bytes(struct.pack("<II", 32, 24) + self.rgb[k].tobytes())

    def fallos(self, cortes=()):
        return analizar(self.dir, cortes, self.limites)[0]

    def test_sanos_y_corte(self):
        self.assertEqual(self.fallos(), [])
        self.rgb[3:] *= 4
        for k in range(3, 7):
            self.guardar(k)
        self.assertEqual(self.fallos(), [dict(cuadro=3, fallo="luz", zona="todo")])
        self.assertEqual(self.fallos([3]), [])

    def test_destellos(self):
        self.rgb[3, 1, 1] = 9
        self.rgb[3, 5:8, 9:12] = 8
        self.guardar(3)
        self.assertEqual(self.fallos(), [dict(cuadro=3, fallo="destello", zona=z)
                                        for z in ([1, 1, 1, 1], [9, 5, 11, 7])])
        self.assertEqual(self.fallos([4]), [])

    def test_media_copia(self):
        self.rgb[3, 12:] = self.rgb[2, 12:]
        self.guardar(3)
        self.assertEqual(self.fallos(), [dict(cuadro=3, fallo="copia parcial", zona=[0, 12, 31, 23])])

    def test_roturas(self):
        for fin in (15, 24):
            self.rgb[3, 12:fin] = 0
            self.guardar(3)
            self.assertIn(dict(cuadro=3, fallo="franja", zona=[0, 11, 31, 12]), self.fallos())
        self.ruta(3).write_bytes(self.ruta(3).read_bytes()[:100])
        self.ruta(4).unlink()
        self.ruta(6).write_bytes(self.ruta(5).read_bytes())
        self.rgb[1, 0, 3] = [np.nan, np.inf, -np.inf]
        self.guardar(1)
        self.assertEqual([(a["cuadro"], a["fallo"]) for a in self.fallos()],
                         [(1, "no finito"), (3, "incompleto"), (4, "faltante"), (6, "repetido")])


if __name__ == "__main__":
    unittest.main()
