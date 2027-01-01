"""Pruebas del enlace 6 y del WGSL de entorno sin compilar ni abrir la tarjeta.
Python 3.10+ y NumPy 2, igual que materiales/probar_shader.py.
"""
import hashlib
import re
import sys
from collections import namedtuple
from pathlib import Path
from types import SimpleNamespace

import numpy as np

GPU = Path(__file__).resolve().parent / "gpu"
sys.path.insert(0, str(GPU))
sys.path.insert(0, str(GPU.parents[1] / "materiales"))
import a_hlsl as trad
from probar_shader import expresiones

CAMINO = (GPU / "camino.inc").read_text(encoding="utf8")


def wgsl(s, v, parejas, modo):
    # TEXTO convierte cada fragmento a cadena sin espacios en los bordes.
    s = trad.camino(s.replace("TEXTO(\n", "TEXTO(\n~\n"), v, parejas)
    s = "".join(" ".join(re.sub(r"//[^\n]*", "", t).split()) for t in s.split("~"))
    s = re.sub(r"@amplio (.*?)(?:@normal(?: |(?=@))(.*?))?@finA",
               lambda m: m[1] if modo == "AMPLIO" else m[2] or "", s, flags=re.S)
    completo = modo in ("COMPLETO", "AMPLIO")
    marcas = {"@si ": completo, "@no ": not completo, "@dib ": bool(modo),
              "@medio ": modo == "DIBUJO", "@base ": not modo, "@fin": True}
    activo = True
    trozos = []
    for t in re.split(r"(@(?:si |no |dib |medio |base |fin))", s):
        if t in marcas:
            activo = marcas[t]
        elif activo:
            trozos.append(t)
    return "".join(trozos)


def textos(s):
    for v, modo in [(i, "") for i in range(10)] + [(0, "COMPLETO"), (0, "DIBUJO"), (10, "COMPLETO")]:
        for parejas in (True, False):
            yield wgsl(s, v, parejas, modo)
            fuente = trad.camino(s, v, parejas)
            yield trad.traduce(("const " + modo + "\n" if modo else "") + fuente)


def programas():
    # Huella de las 52 salidas de camino.inc en 4667ee95, incluidos los espacios.
    assert hashlib.sha256("\0".join(textos(CAMINO)).encode()).hexdigest() == (
        "a867179e1edb087db44d741fc386500effa5c15fe52056aa8239453efbdc164b")
    for v, sombra in [(10, "llega_luz"), (11, "deja")]:
        w = wgsl(CAMINO, v, False, "AMPLIO")
        h = trad.traduce("const COMPLETO\nconst AMPLIO\n" + trad.camino(CAMINO, v, False))
        assert "banco_luz: array<vec4u>" in w and "StructuredBuffer<uint4> banco_luz : register(t6)" in h
        assert "bitcast<" not in h and "claros[i]" not in w
        assert "!lejano && !con_aire && b < aj.rebotes" in w
        assert "luz += aporta(llega * (peso / (PI * pdf)), b + 1u)" in w
        assert "pdf_anterior = select(0.0, sale.seguido / PI, busca_cielo)" in w
        assert "if ((aj.sin_mezcla & 1u) != 0u) { break; }" in w
        for s in (w, h):
            assert s.count("{") == s.count("}") and s.count("busca_cielo") == 3
            assert "par_entero(h, k, BUSCA_CIELO + b)" in s and f"{sombra}(p, mira, 1.0e30" in s
            assert "manda_piel(piel, sup, mira, parte)" in s and "peso_cielo(pdf_anterior," in s
        if v == 11:
            assert "reflejo.seguido = 0.0; pdf_anterior = 0.0;" in w


def funciones(banco, bits):
    # Ejecutar las expresiones de camino.inc redondeando operación por operación.
    s = CAMINO[CAMINO.index("fn palabra_banco"):CAMINO.index("@finA\nfn fondo")]
    s = s.replace("bitcast<vec4f>", "real").replace("bitcast<f32>", "real").replace(".xyz", "[:3]")
    s += re.search(r"fn pide_muestreo.*", CAMINO)[0]
    materia = (GPU / "materia.inc").read_text(encoding="utf8")
    s += "\n" + "\n".join(re.findall(r"fn (?:suave01|escalar)\(.*", materia))
    def vec3f(*v):
        return np.array(v * 3 if len(v) == 1 else v, dtype=np.float32)
    aj = SimpleNamespace(horizonte=vec3f(.3), suelo=vec3f(.1), cielo=vec3f(.5),
                         claros=1, sin_mezcla=np.uint32(bits))
    valores = dict(banco_luz=banco.reshape(-1, 4), aj=aj, real=lambda x: x.view(np.float32),
                   f32=np.float32, u32=np.uint32, vec3f=vec3f, PI=np.float32(np.pi),
                   sin=np.sin, cos=np.cos, acos=np.arccos, atan2=np.arctan2, floor=np.floor,
                   sqrt=np.sqrt, clamp=np.clip, select=lambda a, b, c: b if c else a, dot=np.dot,
                   Entorno=namedtuple("Entorno", "mapa datos"), Claro=namedtuple("Claro", "hacia lejos tono cerca"),
                   TramoCielo=namedtuple("TramoCielo", "cual resto"),
                   SorteoCielo=namedtuple("SorteoCielo", "mira pdf"))
    exec("\n".join(expresiones(s)), valores)
    return SimpleNamespace(**valores)


def tabla(pico):
    y, x = np.indices((256, 512))
    luz = 1.0 + (y + 2*x) % 11
    luz[0, 2] += pico
    z = np.cos(np.arange(257) * np.pi / 256)
    area = -np.diff(z) * (2*np.pi / 512)
    media = np.sum(luz * area[:, None]) / (4*np.pi)
    columnas = np.cumsum(luz + media/49, axis=1)
    filas = np.cumsum(columnas[:, -1] * area)
    return z, np.insert(filas, 0, 0), np.insert(columnas, 0, 0, axis=1)


def empacar(mapa, filas, columnas):
    # Un claro, un mapa de ancho impar y la tabla contigua sin alinear por fila.
    def umbrales(v):
        return np.ceil(v[..., :-1] / v[..., -1:] * 2**32).astype(np.uint32)
    def reales(v):
        return np.asarray(v, dtype=np.float32).view(np.uint32)
    base = 24 + mapa.size
    banco = np.zeros((base + 256 + 2*256*512 + 7) // 8 * 8, dtype=np.uint32)
    banco[:4] = [2, 1, 4, banco.size//4 - 4]
    banco[8:16] = reales([0, 0, 1, .5, 1, 2, 3, .75])
    banco[16:18] = mapa.shape[::-1]
    banco[18:20] = reales([.25, 1.25])
    banco[20:24] = [0, 24, base, base + 256]
    banco[24:base] = mapa.ravel()
    banco[base:base+256] = umbrales(filas)
    base += 256
    banco[base:base+256*512] = umbrales(columnas).ravel()
    base += 256*512
    banco[base:base+256*512] = reales(np.diff(columnas) / filas[-1]).ravel()
    return banco


def intervalo(v, u):
    busca = int(u) * 2**-32 * v[-1]
    a = np.searchsorted(v, busca, side="right") - 1
    return a, np.clip((busca - v[a]) / (v[a+1] - v[a]), 1e-10, 1-1e-10)


def sortear(z, filas, columnas, par):
    y, dy = intervalo(filas, par[0])
    x, dx = intervalo(columnas[y], par[1])
    altura = z[y] + dy * (z[y+1] - z[y])
    a = ((x+dx)/512 - .5) * (2*np.pi)
    r = np.sqrt(max(0, 1-altura**2))
    return np.array([r*np.cos(a), r*np.sin(a), altura])


def celda(d, alto, ancho, giro=0):
    u = .5 + np.arctan2(d[1], d[0]) / (2*np.pi) - giro
    y = min(int(np.arccos(np.clip(d[2], -1, 1)) / np.pi * alto), alto-1)
    return y, int((u-np.floor(u))*ancho) % ancho


def color(mapa, d):
    p = int(mapa[celda(d, *mapa.shape, .25)])
    e = min(p >> 24, 178)
    rgb = np.array([p & 255, (p >> 8) & 255, (p >> 16) & 255], dtype=np.float64)
    return rgb * (2.**(e-136) * 1.25 if e else 0)


def extremo():
    _, filas, columnas = tabla(0.)
    banco = empacar(np.array([[0xffffffff]], dtype=np.uint32), filas, columnas)
    g = funciones(banco, 1 << 22)
    m = g.entorno_de()
    for e in range(179):
        banco[24] = (e << 24) | 0xff8040
        leido = g.color_mapa(g.vec3f(1, 0, 0), m)
        normal = np.array([64, 128, 255], np.float32) * np.float32(1.25 * 2.**(e-136) if e else 0)
        np.testing.assert_array_equal(leido.view(np.uint32), normal.view(np.uint32))
    banco[24] = 0xffffffff
    banco[19] = np.float32(1000).view(np.uint32)
    banco[20] = 1
    with np.errstate(over="raise", invalid="raise"):
        luz = g.luz_del_entorno(g.vec3f(1, 0, 0), True)
        np.testing.assert_array_equal(luz, np.full(3, 255 * 2.**42 * 1000))
        duda = np.float32(0)
        for _ in range(512):
            duda = g.sumar_duda(duda, luz[0], np.float32(1.02))
        assert duda == np.finfo(np.float32).max


def paridad():
    azar = np.random.default_rng(34)
    mapa = azar.integers(0, 2**32, (7, 13), dtype=np.uint32)
    mapa[0, :4] = [0x7fc01234, 0xff800000, 1, 0x01ffffff]
    for pico in (0., 1e16):
        z, filas, columnas = tabla(pico)
        banco = empacar(mapa, filas, columnas)
        g = funciones(banco, 3 << 22)
        m = g.entorno_de()
        assert g.palabra_banco(m.datos[1]) == 0x7fc01234
        assert g.claro_de(2, 0).cerca == .75
        arriba = g.vec3f(0, 0, 1)
        sin_banco = funciones(banco[8:16], 0)
        np.testing.assert_array_equal(sin_banco.luz_del_entorno(arriba, True), [1.5, 2.5, 3.5])
        np.testing.assert_array_equal(g.luz_del_entorno(arriba, True), [1.5, 2.5, 3.5])
        esperado = color(mapa, arriba.astype(np.float64)) + [1, 2, 3]
        np.testing.assert_allclose(g.luz_del_entorno(arriba, False), esperado, rtol=2e-6)
        g.aj.sin_mezcla = np.uint32(1 << 23)
        np.testing.assert_array_equal(g.luz_del_entorno(arriba, False), [1.5, 2.5, 3.5])
        g.aj.sin_mezcla = np.uint32(1 << 22)
        banco[20] = 1
        np.testing.assert_allclose(g.luz_del_entorno(arriba, True), esperado, rtol=2e-6)
        banco[20] = 3
        np.testing.assert_allclose(g.luz_del_entorno(arriba, True), esperado, rtol=2e-6)
        np.testing.assert_array_equal(g.luz_del_entorno(arriba, False), [1.5, 2.5, 3.5])
        banco[20] = 2
        np.testing.assert_array_equal(g.luz_del_entorno(arriba, True), [1.5, 2.5, 3.5])
        banco[20] = 1
        g.aj.sin_mezcla = np.uint32(3 << 22)
        for y, x in np.ndindex(mapa.shape):
            a = ((x+.5)/mapa.shape[1] - .25)*2*np.pi
            t = (y+.5)/mapa.shape[0]*np.pi
            d = np.array([np.sin(t)*np.cos(a), np.sin(t)*np.sin(a), np.cos(t)])
            np.testing.assert_allclose(g.color_mapa(d.astype(np.float32), m), color(mapa, d), rtol=2e-6)
        # Tras un foco en el polo hay intervalos de apenas seis enteros.
        inicio = m.datos[3]
        for i, u in enumerate(banco[inicio:inicio+512]):
            assert g.intervalo_cielo(inicio, 9, u).cual == i
        error = 0.
        def pdf_de(y, x):
            return (columnas[y, x+1] - columnas[y, x]) / filas[-1]
        def mira_en_celda(mira, y, x):
            # La celda se busca con las cuentas de la tarjeta: en 64 bits el borde cae en la vecina.
            assert g.fila_hdr(mira, 256) == y
            if mira[0] != 0 or mira[1] != 0:
                assert g.columna_hdr(mira, 512, np.float32(0)) == x
        for par in azar.integers(0, 2**32, (4096, 2), dtype=np.uint32):
            d = sortear(z, filas, columnas, par)
            f = g.sortear_cielo(par)
            assert f.mira.dtype == np.float32
            error = max(error, np.linalg.norm(d-f.mira))
            y, x = celda(d, 256, 512)
            pdf = pdf_de(y, x)
            assert abs(g.densidad_cielo(d.astype(np.float32)) / pdf - 1) < 1e-6
            assert abs(f.pdf / pdf - 1) < 1e-6
            mira_en_celda(f.mira, y, x)
            peso = g.peso_cielo(np.float32(pdf), np.float32(.37))
            assert abs(peso - pdf**2 / (pdf**2 + .37**2)) < 2e-7
        # El primero y el último entero de cada intervalo, en filas y en columnas.
        filas_en = m.datos[2]
        cols_en = m.datos[3]
        def extremos(inicio, n):
            bordes = [int(banco[inicio + i]) for i in range(n)] + [1 << 32]
            out = []
            for i in range(n):
                if bordes[i + 1] <= bordes[i]:
                    continue
                out.append(bordes[i])
                if bordes[i + 1] - 1 != bordes[i]:
                    out.append(bordes[i + 1] - 1)
            return out
        for u in extremos(filas_en, 256):
            y = int(g.intervalo_cielo(filas_en, 8, np.uint32(u)).cual)
            for v in (0, 0xffffffff):
                x = int(g.intervalo_cielo(cols_en + y * 512, 9, np.uint32(v)).cual)
                f = g.sortear_cielo(np.array([u, v], np.uint32))
                pdf = pdf_de(y, x)
                assert abs(f.pdf / pdf - 1) < 1e-6
                mira_en_celda(f.mira, y, x)
        for y in range(256):
            u = int(banco[filas_en + y])
            if y + 1 < 256 and int(banco[filas_en + y + 1]) <= u:
                continue
            for v in extremos(cols_en + y * 512, 512):
                x = int(g.intervalo_cielo(cols_en + y * 512, 9, np.uint32(v)).cual)
                f = g.sortear_cielo(np.array([u, v], np.uint32))
                pdf = pdf_de(y, x)
                assert abs(f.pdf / pdf - 1) < 1e-6
                mira_en_celda(f.mira, y, x)
        assert error < 1e-5, error
        print(f"Pico {pico:g}, error máximo de dirección {error:.3g}")


if __name__ == "__main__":
    programas()
    extremo()
    paridad()
    print("Paridad de entorno, banco y textos correctos")
