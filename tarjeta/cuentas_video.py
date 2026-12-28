"""Comprueba el presupuesto y los ejemplos sintéticos, sin abrir la tarjeta."""
from math import sqrt


def presupuesto(w, h, piezas):
    franja = w * min(100, h) * 25 * 4
    poses = 2 * (13 + 12 * piezas) * 4
    cajas = {
        "poses": poses,
        "trabajo": 2 * franja + w * min(64, h) * 10 * 4 + h * 2 * 4,
        "resultado": w * h * 4 * 4,
        "subida": max(franja, poses // 2, 256),
        "bajada": w * h * 3 * 4,
        "uniforme": 256,
    }
    for nombre, n in cajas.items():
        print(f"{nombre:12} {n:12} bytes")
    print("desglose trabajo", franja, franja, w * min(64, h) * 40, h * 8)
    print("desglose resultado", w * h * 12, w * h * 4)
    redondeado = sum((n + 65535) // 65536 * 65536 for n in cajas.values())
    print("total", sum(cajas.values()), "con bloques de 64 KiB", redondeado)
    assert redondeado <= 140_000_000


def franjas(h):
    # Los halos cubren el despacho espacial, la varianza y los picos.
    assert max(9 + 9, 5 + 1 + 1 + 9) == 18
    assert 5 + 1 + 1 + 9 == 16
    for radio in (18, 16):
        for y in range(h):
            fin = min(h, y + 64)
            a, b = max(0, y - radio), min(h, fin + radio)
            assert 0 < b - a <= min(100, h)
            assert 0 <= y - a < fin - a <= b - a
            for rondas in range(15):
                inicio = max(0, y - radio - 2 * rondas)
                limite = min(h, fin + radio + 2 * rondas)
                assert inicio <= a and b <= limite and limite - inicio <= 156


def ejemplos():
    assert (26 + 1) / 3 - 1 == 8
    assert 3 * (72 - 54 + 1) - 1 == 56
    # Espejo a tres unidades. La imagen virtual está a 4.5.
    assert int(16.5 + 0.55 * 16.5 / 4.5) == 18
    assert abs(1 / sqrt(9 + (0.55 * 3 / 4.5)**2) - 1 / 3) < 0.04 / 3
    varianza = 3 * (0.03 + 0.06)**2 / 4
    assert 3 * 0.05**2 < 2 * varianza
    assert 3 * (0.65 - 0.03)**2 > 16 * 2 * varianza
    # La línea y su fondo son dos poblaciones constantes con peso temporal 1.
    # Aplica la compensación global, pues también podría cambiar el parpadeo.
    serie = []
    for k in range(9):
        d = [0.01 * (-1)**j for j in range(max(0, k - 2), min(9, k + 3))]
        media = sum(d) / len(d)
        linea, fondo = 0.75 + media, 0.1 - media / 8
        q = (0.75 + 8 * 0.1) / (linea + 8 * fondo)
        escala = max(0.997 * q, min(1, 1.003 * q))
        assert (linea - fondo) * escala > 0.62
        serie.append(linea * escala)
    rms = sqrt(sum((a-b)**2 for a, b in zip(serie, serie[1:])) / 8)
    print("RMS teórico lineal", rms)
    assert rms < 0.01


if __name__ == "__main__":
    presupuesto(1920, 1080, 16384)
    for alto in (1, 63, 64, 65, 96, 100, 101, 1080):
        franjas(alto)
    ejemplos()
