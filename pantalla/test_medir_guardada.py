"""Pruebas del cálculo, independientes de los tiempos y los renders de la máquina."""
import unittest
import numpy as np

from medir_guardada import comparar, errores, gana


class Medida(unittest.TestCase):
    def test_movimiento_real_y_parpadeo(self):
        ref = np.arange(4)[:, None, None, None] * np.ones((4, 8, 8, 3))
        self.assertEqual(errores(ref + 1, ref), [1, 0, 1])
        self.assertEqual(errores(ref + (-1.) ** ref, ref), [1, 2, 1])

    def test_igual_tiempo_sin_extrapolar(self):
        base = [[t, 1/t, 1/t, 1/t] for t in (1, 2, 4)]
        con = [[t, .95/t, 1/t, 1/t] for t in (1.5, 3, 6)]
        m = comparar([base, con])
        self.assertAlmostEqual(m["imagen"], 5)
        self.assertAlmostEqual(m["cambio"], 0)
        self.assertTrue(gana([m]))
        with self.assertRaises(ValueError):
            comparar([base, con[1:]])
        with self.assertRaises(ValueError):
            comparar([base, con[::-1]])

    def test_umbral_y_veto_en_otra_escena(self):
        bien = dict(imagen=3, cambio=0, bloques=0)
        self.assertTrue(gana([bien, dict(bien, imagen=-1)]))
        self.assertFalse(gana([dict(bien, imagen=2.99)]))
        for campo in bien:
            self.assertFalse(gana([bien, {**bien, campo: -1.01}]))


if __name__ == "__main__":
    unittest.main()
