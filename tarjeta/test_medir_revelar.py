"""Casos del guion de medida sin ejecutar el motor."""
from pathlib import Path
import tempfile
import unittest

from medir_revelar import comprobar_serie


class Serie(unittest.TestCase):
    def test_apagado_no_activa_el_escritor(self):
        with tempfile.TemporaryDirectory(dir=".") as ruta:
            carpeta = Path(ruta)
            for k in (0, 1):
                (carpeta / f"cuadro-{k:04}.png").touch()
            log = "revelado=procesador bajada_bytes=3072\n" * 2 + "guardado: escritos=2 solapados="
            for hilo in (False, True):
                self.assertEqual(comprobar_serie(log+"0", carpeta, "0-1", "16x16", False, hilo), [3072, 3072])
                with self.assertRaises(RuntimeError):
                    comprobar_serie(log+"1", carpeta, "0-1", "16x16", False, hilo)

    def test_validar_cada_lectura(self):
        with tempfile.TemporaryDirectory(dir=".") as ruta:
            carpeta = Path(ruta)
            nota = "revelado=tarjeta bajada_bytes=1024\n"
            for k in (3, 4):
                (carpeta / f"cuadro-{k:04}.png").touch()
            def comprobar(log):
                return comprobar_serie(log + "guardado: escritos=2 solapados=1", carpeta, "3-4", "16x16", True, True)
            with self.assertRaises(RuntimeError):
                comprobar_serie(nota * 2 + "guardado: escritos=2 solapados=0", carpeta, "3-4", "16x16", True, True)
            self.assertEqual(comprobar(nota * 2), [1024, 1024])
            for invalido in (nota, nota.replace("tarjeta", "procesador") * 2, nota.replace("1024", "3072") * 2):
                with self.assertRaises(RuntimeError):
                    comprobar(invalido)
            (carpeta / "cuadro-0003.png").unlink()
            with self.assertRaises(RuntimeError):
                comprobar(nota * 2)


if __name__ == "__main__":
    unittest.main()
