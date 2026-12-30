"""Vigila el juego de luz distribuido sin ejecutar Vulkan."""
import unittest

if __package__:
    from .vulkan import huellas
else:
    from vulkan import huellas


class ProgramasVulkan(unittest.TestCase):
    def test_programas_de_luz_al_dia(self):
        try:
            huellas.comprobar()
        except (ValueError, OSError) as error:
            self.fail(f"{error}. {huellas.AVISO}")


if __name__ == "__main__":
    unittest.main()
