"""Pruebas numéricas del WGSL, sin compilar ni dibujar."""

import numpy as np
from probar_shader import shader, datos, base


def tablas():
    f = np.float32
    gpu = shader(f)
    m = datos(f, 1, 58, 2, 22 | (256 << 7))
    m.polvo = f(0)
    assert not gpu.deriva(m)
    def toma(ancho, u=13, v=24, w=0, axial=0, lejano=False, blanco=False):
        lisa = base(f)
        if blanco:
            lisa.color = lisa.color * f(0) + f(1)
        t = gpu.tabla_nueva(m, lisa, f(u), f(v), f(w), f(axial), f(0), f(ancho), lejano, False)
        a = np.array([*t.color, t.aspereza, t.alto])
        assert np.isfinite(a).all()
        return a

    def sin_uso(u, v):
        antes, m.desgaste = m.desgaste, f(0)
        try:
            return toma(.01, u, v)[-1]
        finally:
            m.desgaste = antes

    h = gpu.clave_tabla(f(0), f(0), f(7), m.semilla + 2)
    b = gpu.pcg32(h)
    cv = 29 + (gpu.parte_tabla(h, 8) - .5) * 87
    cw = -(.35 + 1.5 * gpu.parte_tabla(h, 24)) * 58
    toma(.07, 0, cv, cw, 1)
    k = gpu.clave_tabla(f(0), f(0), f(9), m.semilla + 3)
    toma(.07, 58 * 3.4 * (.5 + (gpu.parte_tabla(k, 8) - .5) * .35 - gpu.parte_tabla(b, 24)),
         29 + (gpu.parte_tabla(k, 16) - .5) * 29)
    assert toma(.07, v=0)[-1] < -.45
    assert not np.array_equal(toma(.07), toma(.07, v=82))
    tope = -gpu.dado32(f(0), f(5), f(1), m.semilla) * 638
    assert toma(.07, tope)[-1] > -.45
    m.n1 |= 704 << 16
    assert toma(.07, tope)[-1] < -.45
    assert toma(1)[3] > toma(1, lejano=True)[3]
    for frecuencia in (1.9, 6.67, 4.2, 3., .5, 1 / (2 + 3.6 * gpu.parte_tabla(b, 0))):
        for limite in (.5, 1.1):
            a = limite / frecuencia
            assert max(abs(toma(a - 1e-5) - toma(a + 1e-5))) < .001

    # Una raya y una grieta de verdad: su peso también baja sin saltos.
    raya = next((u, v) for u in range(2, 640, 3) for v in np.arange(.5, 58, .5)
                if toma(.01, u, v)[-1] - sin_uso(u, v) < -.03)
    grieta = min(((toma(.01, 0, v, w, 1)[-1], v, w) for v in np.arange(1, 57, 1.) for w in np.arange(0, 57, 3.)))
    assert grieta[0] < -.25
    for frecuencia, lugar in ((3., raya), (.5, (0, *grieta[1:], 1))):
        for limite in (.5, 1.1):
            a = limite / frecuencia
            assert max(abs(toma(a - 1e-5, *lugar) - toma(a + 1e-5, *lugar))) < .001
    assert max(toma(.07, blanco=True)[:3]) <= 1

    visitas = []
    def contar(p, s):
        visitas.append(int(s) - int(m.semilla))
        return gpu.ruido32(p, s)
    gpu.tabla_nueva.__globals__["ruido32"] = contar
    toma(.07)
    assert {5, 6, 7} <= set(visitas)
    visitas.clear()
    toma(.6)
    assert not {5, 6, 7}.intersection(visitas)


def lados():
    f = np.float32
    gpu = shader(f)
    m = datos(f, 4, 50, 2, 38)
    assert not gpu.deriva(m)
    q = np.array([21.5, -7.9, 6.8], dtype=f)
    for z in (0, .95, 1):
        def muestra(x):
            n = np.array([1+x, 1-x, z], dtype=f)
            n /= np.linalg.norm(n)
            p = gpu.pesos_lados(m, n)
            assert min(p) >= 0 and abs(sum(p)-1) < 1e-6
            if z == 1 and x == 0:
                assert min(p) > .33
            t = gpu.pared_lados(m, base(f), q, n, False)
            return np.array([*t.color, t.alto, t.aspereza])
        for x in (-.18, -.05, 0., .05, .18):
            assert max(abs(muestra(x-1e-6)-muestra(x+1e-6))) < .001
        muestra(0.)
    for i in np.linspace(-1, 1, 501):
        n = np.array([1+i, 1-i, 1], dtype=f)
        n /= np.linalg.norm(n)
        p = gpu.pesos_lados(m, n)
        assert min(p) >= 0 and abs(sum(p)-1) < 1e-6
        if i > -1:
            assert max(abs(p-previo)) < .1
        previo = p


if __name__ == "__main__":
    np.seterr(over="ignore", invalid="raise", divide="raise")
    tablas()
    lados()
    print("Madera y proyección correctos")
