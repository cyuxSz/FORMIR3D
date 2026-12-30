"""Ladrillo nuevo: sin saltos, sin NaN y con piezas distintas. Lee el WGSL, sin compilar ni dibujar."""
import numpy as np
from probar_shader import base, datos, shader

E = 210


def probar():
    f = np.float32
    gpu = shader(f)

    def material(variedad=256, desgaste=.6):
        m = datos(f, 5, E, 2, 20 | (variedad << 7))
        m.desgaste, m.polvo = f(desgaste), f(0)
        m.otro = np.array([.55, .53, .5], dtype=f)
        return m

    def toma(m, a, b, ancho=.07, solo=False):
        t = gpu.ladrillo_nuevo(m, base(f), f(a), f(b), f(ancho), False, solo)
        v = np.array([*t.color, t.aspereza, t.alto])
        assert np.isfinite(v).all() and (v[:3] >= 0).all() and (v[:3] <= 1).all()
        return v

    m = material()
    assert not gpu.deriva(m)
    rng = np.random.default_rng(28)
    lugares = rng.uniform(-3000, 3000, (150, 2))
    for a, b in lugares:
        v = toma(m, a, b)
        assert toma(m, a, b, solo=True)[-1] == v[-1]
        toma(m, a, b, 40)
    # A lo largo de una hilada y a través de varias, ningún escalón de altura.
    for direccion in ((1, 0), (0, 1), (.8, .6)):
        for k in range(12):
            p = lugares[k]
            y = np.array([toma(m, *(p + np.array(direccion) * i * .02), solo=True)[-1] for i in range(120)])
            assert abs(np.diff(y)).max() < .35, (direccion, k, abs(np.diff(y)).max())
    # Con variedad 0 las piezas miden igual; con 1, no.
    alto = E * .32
    centros = [((i + .5) * E, alto * .5) for i in range(24)]
    igual = np.array([toma(material(0, 0), a, b)[0] for a, b in centros])
    otro = np.array([toma(material(256, 0), a, b)[0] for a, b in centros])
    assert np.std(otro) > 1.4 * np.std(igual), (np.std(igual), np.std(otro))
    # Alejarse no da saltos.
    for a, b in lugares[:20]:
        for ciclos in (1.5, .75, .35, .7, 1.4, 2.8, 5 / E, 10 / E):
            for limite in (.5, 1.1):
                w = limite / ciclos
                assert abs(toma(m, a, b, w * (1 - 1e-4)) - toma(m, a, b, w * (1 + 1e-4))).max() < .01


if __name__ == "__main__":
    with np.errstate(over="ignore", divide="raise", invalid="raise"):
        probar()
    print("Ladrillo correcto")
