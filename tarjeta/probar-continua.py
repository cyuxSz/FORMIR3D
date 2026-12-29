"""Cuentas reproducibles sin compilar ni abrir la tarjeta."""
from pathlib import Path
import re

from continua import caminos, evaluar


def probar():
    gpu = Path(__file__).parent / "gpu"
    luz = (gpu / "luz.inc").read_text(encoding="utf8")
    vuelo = (gpu / "vuelo.inc").read_text(encoding="utf8")
    turnos, paso = map(int, re.search(r"TURNOS = (\d+), PASO_AJUSTE = (\d+)", vuelo).groups())
    ajuste = int(re.search(r"#define AJUSTES (\d+)", luz)[1])
    assert (turnos, paso, ajuste) == (3, 256, 192)
    anchos = list(map(int, re.search(r"MIDE\[LISTAS\] = \{(.*?)\}", luz)[1].split(",")))
    assert anchos == [64, 48, 48, 112, 80, 64, 32]
    assert all(n % 16 == 0 for n in anchos)
    for n in range(1, 1025):
        for tam in (52, 84):
            usados = tam * n
            pedido = (usados + 15) & ~15
            assert pedido % 16 == 0 and 0 <= pedido - usados < 16
    print("Anillo", turnos * paso, "B. Vértices a 1,25 M de caras", 1250000 * 36 / 2**20,
          "MiB, ocho conversiones", 8 * 1250000 * 36 / 2**20, "MiB")
    print("1080p, suma y RGBA8 en bytes", 1920 * 1080 * 52, 1920 * 1080 * 4)
    assert caminos(65, 137, 19, 1) == 169195
    assert caminos(48, 32, 9, 8) == 24576
    for muestras, total, envios in [(176, 364953600, 48), (512, 1061683200, 128)]:
        assert caminos(1920, 1080, muestras, 8) == total
        assert 8 * ((muestras // 8 + 3) // 4) == envios
        print(muestras, "muestras con ocho tandas y grupos de cuatro", envios, "envíos")
    print("Proyección para cuatro muestras con 6,20 s activas", 6200 * 4 / 176, "ms")
    assert evaluar([([100], [97])])["conservar"]
    assert evaluar([([100], [93]), ([100], [101])])["conservar"]
    assert not evaluar([([100], [80]), ([100], [102])])["conservar"]
    assert not evaluar([([100], [97, 98, 99])])["conservar"]


if __name__ == "__main__":
    probar()
