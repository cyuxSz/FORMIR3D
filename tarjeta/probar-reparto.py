"""Uniformidad del reparto de 32 bits y presupuesto de multiplicaciones del programa de luz."""
from pathlib import Path
import re

import numpy as np

U = np.uint32


def invertir(x):
    for n, m in [(1, 0x55555555), (2, 0x33333333), (4, 0x0f0f0f0f),
                 (8, 0x00ff00ff), (16, 0xffff)]:
        x = ((x & U(m)) << n) | ((x >> n) & U(m))
    return x


def sal(x):
    h = (x ^ (x >> 16)) * U(0x7feb352d)
    h = (h ^ (h >> 15)) * U(0x846ca68b)
    return h ^ (h >> 16)


def niveles(x, s):
    v = x + s
    v ^= v * U(0x5b3c1d66)
    v ^= v * U(0xa94f0c2a)
    v += (s >> 16) | 1
    v ^= v * U(0xd17e8b34)
    return v ^ (v * U(0x72c9e45e))


def pares(lo, hi, k, cual):
    clave = lo ^ U((cual * 0x9e3779b9) & 0xffffffff)
    i = invertir(niveles(invertir(k), sal(clave ^ hi))) & 65535
    j = i.copy()
    for n, m in [(8, 0xff), (4, 0x0f0f), (2, 0x3333), (1, 0x5555)]:
        j ^= (j >> n) & m
    return (invertir(niveles(i, sal(clave + U(0x243f6a88)))) >> 8,
            invertir(niveles(j, sal(hi ^ (clave + U(0xb7e15163))))) >> 8)


def trabajo():
    gpu = (Path(__file__).parent / "gpu" / "camino.inc").read_text(encoding="utf8")
    sal32 = gpu.split("fn sal32(")[1].split("}")[0]
    par = gpu.split("fn par_camino(")[1].split("return par(punto, muestra, cual); }")[1].split("}")[0]
    assert "if (!AZAR32)" in gpu and not re.search(r"\b(revolver|por64|par)\(", sal32 + par)
    assert "par(h, k," not in gpu and gpu.count("par_camino(h, k,") >= 8
    # No contar el escalado final a flotante ni por_niveles, común a ambos.
    productos = par.split("return vec2f")[0].count("*") + par.count("sal32(") * sal32.count("*")
    assert productos == 7
    print(productos, "multiplicaciones enteras para obtener las sales")


def comprobar():
    rng = np.random.default_rng(417)
    lo, hi = rng.integers(0, 2**32, size=(2, 1024, 1), dtype=U)
    k = np.arange(512, dtype=U)[None, :]
    anterior = None
    peor_r = peor_chi = 0
    for b in range(8):
        par = pares(lo, hi, k, 4 + 5*b + 2)
        x, y = par
        # Cada rectángulo diádico de área 1/256, en dos grupos consecutivos.
        for a in range(9):
            c = ((x >> (24-a)) << (8-a)) | (y >> (16+a))
            assert (np.sort(c.reshape(-1, 256)) == np.arange(256)).all()
        if anterior is not None:
            for u in anterior:
                for v in par:
                    hist = np.bincount((((u >> 20) << 4) | (v >> 20)).ravel(), minlength=256)
                    esperado = u.size / 256
                    chi = np.sum((hist - esperado)**2 / esperado)
                    r = abs(np.corrcoef(u.ravel(), v.ravel())[0, 1])
                    peor_r, peor_chi = max(peor_r, r), max(peor_chi, chi)
        anterior = par
    print(f"8 rebotes, 1024 puntos, 512 muestras. Máximos |r|={peor_r:.5f}, chi²={peor_chi:.2f}")
    assert peor_r < 0.01 and peor_chi < 440


if __name__ == "__main__":
    trabajo()
    comprobar()
