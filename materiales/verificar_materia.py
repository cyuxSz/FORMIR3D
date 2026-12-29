"""Verificacion exacta (cuenta de operaciones y paridad bit a bit, sin medir segundos)
de las optimizaciones de materiales en `tarjeta/gpu/materia.inc` y `tarjeta/gpu/materia_rapida.inc`.
"""
import math
import random
import struct
import sys

ORIGEN = 1048576.0
M32 = 0xFFFFFFFF
M64 = 0xFFFFFFFFFFFFFFFF


def f32(x):
    return struct.unpack("<f", struct.pack("<f", float(x)))[0]


def clamp(x, a, b):
    return a if x < a else (b if x > b else x)


def mix(a, b, t):
    return a + (b - a) * t


def dot3(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def add3(a, b):
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def sub3(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def mul3(a, s):
    return (a[0] * s, a[1] * s, a[2] * s)


def len3(a):
    return math.sqrt(dot3(a, a))


class Contador:
    def __init__(self):
        self.celdas = 0
        self.sales = 0
        self.int32_sw64 = 0
        self.int32_hw64 = 0

    def cuenta_sal(self, nativo=False):
        self.sales += 1
        if nativo:
            self.int32_hw64 += 3
            self.int32_sw64 += 17
        else:
            self.int32_sw64 += 21
            self.int32_hw64 += 21

    def cuenta_celda(self, nativo=False, empaquetado_compartido=False):
        self.celdas += 1
        if nativo:
            # En HLSL SM 6.0+: uint64_t baja a ~18 ops hardware (IMAD/IMAD.HI/SHF) + empaquetado.
            self.int32_hw64 += 18 + (2 if empaquetado_compartido else 7)
            self.int32_sw64 += 57 + (2 if empaquetado_compartido else 7)
        else:
            self.int32_sw64 += 68
            self.int32_hw64 += 68


def revolver64(x):
    h = ((x ^ (x >> 30)) * 0xBF58476D1CE4E5B9) & M64
    h = ((h ^ (h >> 27)) * 0x94D049BB133111EB) & M64
    return (h ^ (h >> 31)) & M64


def revolver64_wgsl(lo, hi):
    # Verifica exactamente la emulacion en 32 bits de `revolver_nat` contra 64 bits exactos.
    def por32_k(a, bl, bh, b):
        al = a & 0xFFFF
        ah = a >> 16
        m = (ah * bl + ((al * bl) >> 16)) & M32
        n = (al * bh + (m & 0xFFFF)) & M32
        return ((a * b) & M32, (ah * bh + (m >> 16) + (n >> 16)) & M32)

    def corre(a, n):
        return (((a[0] >> n) | ((a[1] << (32 - n)) & M32)) & M32, (a[1] >> n) & M32)

    x = (lo & M32, hi & M32)
    c0 = corre(x, 30)
    a = (x[0] ^ c0[0], x[1] ^ c0[1])
    p1 = por32_k(a[0], 0xE5B9, 0x1CE4, 0x1CE4E5B9)
    h1 = (p1[0], (p1[1] + a[0] * 0xBF58476D + a[1] * 0x1CE4E5B9) & M32)
    c1 = corre(h1, 27)
    b = (h1[0] ^ c1[0], h1[1] ^ c1[1])
    p2 = por32_k(b[0], 0x11EB, 0x1331, 0x133111EB)
    h2 = (p2[0], (p2[1] + b[0] * 0x94D049BB + b[1] * 0x133111EB) & M32)
    c2 = corre(h2, 31)
    return (h2[0] ^ c2[0], h2[1] ^ c2[1])


def sal_wgsl(s):
    al = s & 0xFFFF
    ah = s >> 16
    m = (ah * 0x7C15 + ((al * 0x7C15) >> 16)) & M32
    n = (al * 0x7F4A + (m & 0xFFFF)) & M32
    plo = (s * 0x7F4A7C15) & M32
    phi = (ah * 0x7F4A + (m >> 16) + (n >> 16)) & M32
    return (plo, (phi + s * 0x9E3779B9) & M32)


def fraccion64(h):
    return ((h >> 40) & 0xFFFFFF) * 5.9604644775390625e-8


def entera(x):
    return math.floor(clamp(x, -ORIGEN, ORIGEN))


def casilla(x):
    return int(min(x, ORIGEN) + ORIGEN) & M32


def sal_de(s, cnt, nativo=False):
    cnt.cuenta_sal(nativo)
    return ((s & M32) * 0x9E3779B97F4A7C15) & M64


def celda64(x, y, z, sal, cnt, nativo=False, shared=False):
    cnt.cuenta_celda(nativo, shared)
    lo = (x | ((y << 21) & M32)) & M32
    hi = ((y >> 11) | ((z << 10) & M32)) & M32
    return fraccion64(revolver64((lo | (hi << 32)) ^ sal))


def dado64(x, y, z, s, cnt, nativo=False):
    return celda64(int(entera(x) + ORIGEN), int(entera(y) + ORIGEN), int(entera(z) + ORIGEN), sal_de(s, cnt, nativo), cnt, nativo)


def suave01(t):
    return t * t * (3.0 - 2.0 * t)


def escalar(a, b, x):
    return suave01(clamp((x - a) / (b - a), 0.0, 1.0))


def mezcla8(v, f):
    a = mix(mix(v[0], v[1], f[0]), mix(v[2], v[3], f[0]), f[1])
    b = mix(mix(v[4], v[5], f[0]), mix(v[6], v[7], f[0]), f[1])
    return mix(a, b, f[2]) * 2.0 - 1.0


def ruido64(p, s, cnt, nativo=False):
    c = (math.floor(clamp(p[0], -ORIGEN, ORIGEN)), math.floor(clamp(p[1], -ORIGEN, ORIGEN)), math.floor(clamp(p[2], -ORIGEN, ORIGEN)))
    f = tuple(suave01(clamp(p[i] - c[i], 0.0, 1.0)) for i in range(3))
    sal = sal_de(s, cnt, nativo)
    xs = (casilla(c[0]), casilla(c[0] + 1.0))
    ys = (casilla(c[1]), casilla(c[1] + 1.0))
    zs = (casilla(c[2]), casilla(c[2] + 1.0))
    v = [celda64(xs[i & 1], ys[(i >> 1) & 1], zs[(i >> 2) & 1], sal, cnt, nativo, nativo) for i in range(8)]
    return mezcla8(v, f)


def ruido3_n(p0, p1, p2, s, cnt):
    c0 = tuple(math.floor(clamp(p0[i], -ORIGEN, ORIGEN)) for i in range(3))
    f0 = tuple(suave01(clamp(p0[i] - c0[i], 0.0, 1.0)) for i in range(3))
    sal = sal_de(s, cnt, True)
    xs = (casilla(c0[0]), casilla(c0[0] + 1.0))
    ys = (casilla(c0[1]), casilla(c0[1] + 1.0))
    zs = (casilla(c0[2]), casilla(c0[2] + 1.0))
    v = [celda64(xs[i & 1], ys[(i >> 1) & 1], zs[(i >> 2) & 1], sal, cnt, True, True) for i in range(8)]
    r0 = mezcla8(v, f0)
    c1 = tuple(math.floor(clamp(p1[i], -ORIGEN, ORIGEN)) for i in range(3))
    if c1 == c0:
        f1 = tuple(suave01(clamp(p1[i] - c1[i], 0.0, 1.0)) for i in range(3))
        r1 = mezcla8(v, f1)
    else:
        r1 = ruido64(p1, s, cnt, True)
    c2 = tuple(math.floor(clamp(p2[i], -ORIGEN, ORIGEN)) for i in range(3))
    if c2 == c0:
        f2 = tuple(suave01(clamp(p2[i] - c2[i], 0.0, 1.0)) for i in range(3))
        r2 = mezcla8(v, f2)
    else:
        r2 = ruido64(p2, s, cnt, True)
    return (r0, r1, r2)


def avanza_nube(q):
    return (q[0] * 1.62 + q[1] * 1.18 + 7.3, q[1] * 1.62 - q[0] * 1.18 + 3.1, q[2] * 2.03 + 1.7)


def nubes64(p, capas, s, cnt, nativo=False):
    suma = 0.0
    peso = 0.5
    q = p
    for i in range(capas):
        suma += ruido64(q, s + i, cnt, nativo) * peso
        peso *= 0.5
        q = avanza_nube(q)
    return suma


def nubes3_n(p0, p1, p2, capas, s, cnt):
    s0 = s1 = s2 = 0.0
    peso = 0.5
    q0, q1, q2 = p0, p1, p2
    for i in range(capas):
        r0, r1, r2 = ruido3_n(q0, q1, q2, s + i, cnt)
        s0 += r0 * peso
        s1 += r1 * peso
        s2 += r2 * peso
        peso *= 0.5
        q0, q1, q2 = avanza_nube(q0), avanza_nube(q1), avanza_nube(q2)
    return (s0, s1, s2)


def orilla(x, a):
    t = x - math.floor(x / a) * a
    return min(t, a - t)


def plano_de(m, q, n):
    a = abs(dot3(n, m["u"]))
    b = abs(dot3(n, m["v"]))
    c = abs(dot3(n, m["w"]))
    if a >= b and a >= c:
        return (dot3(q, m["v"]), dot3(q, m["w"]))
    if b >= c:
        return (dot3(q, m["u"]), dot3(q, m["w"]))
    return (dot3(q, m["u"]), dot3(q, m["v"]))


def rayones(ab, gira, e, s, cnt, nativo=False):
    co, se = math.cos(gira), math.sin(gira)
    y = (ab[1] * co - ab[0] * se) / (e * 0.03)
    franja = entera(y)
    x = (ab[0] * co + ab[1] * se) / (e * 0.55) + dado64(franja, 1.0, 1.0, s, cnt, nativo) * 7.0
    r = dado64(franja, entera(x), 2.0, s, cnt, nativo)
    if r < 0.86:
        return 0.0
    largo = 0.15 + 0.35 * dado64(franja, entera(x), 3.0, s, cnt, nativo)
    punta = 1.0 - escalar(largo * 0.6, largo, abs(x - math.floor(x) - 0.5))
    return (1.0 - escalar(0.03, 0.11, abs(y - math.floor(y) - 0.5))) * punta * (r - 0.86) * 7.0


def crateres(p, s, cnt, nativo=False):
    cp = (entera(p[0]), entera(p[1]), entera(p[2]))
    antes = sub3(p, cp)
    despues = (cp[0] + 1.0 - p[0], cp[1] + 1.0 - p[1], cp[2] + 1.0 - p[2])
    suma = 0.0
    for i in range(27):
        ix, iy, iz = i % 3, (i // 3) % 3, i // 9
        fx = antes[0] if ix == 0 else (0.0 if ix == 1 else despues[0])
        fy = antes[1] if iy == 0 else (0.0 if iy == 1 else despues[1])
        fz = antes[2] if iz == 0 else (0.0 if iz == 1 else despues[2])
        f2 = fx * fx + fy * fy + fz * fz
        if f2 > 0.4:
            continue
        c = (cp[0] + ix - 1.0, cp[1] + iy - 1.0, cp[2] + iz - 1.0)
        r = 0.15 + 0.3 * dado64(c[0], c[1], c[2], s + 3, cnt, nativo)
        if nativo and min(fx, fy, fz) >= 0 and f2 > 2.0 * r * r:
            continue
        medio = (c[0] + dado64(c[0], c[1], c[2], s, cnt, nativo), c[1] + dado64(c[0], c[1], c[2], s + 1, cnt, nativo), c[2] + dado64(c[0], c[1], c[2], s + 2, cnt, nativo))
        d = len3(sub3(p, medio)) / r
        if d < 1.0:
            suma += r * (d * d * 1.2 - 1.0)
        elif d < 1.4:
            suma += r * 0.2 * (1.0 - (d - 1.0) / 0.4)
    return suma


def verificar_64_bits():
    rng = random.Random(12345)
    for _ in range(10000):
        x = rng.getrandbits(64)
        ref = revolver64(x)
        lo, hi = revolver64_wgsl(x & M32, x >> 32)
        assert (lo | (hi << 32)) == ref, "revolver_nat WGSL difiere de 64 bits exactos"
        s = rng.getrandbits(32)
        slo, shi = sal_wgsl(s)
        assert (slo | (shi << 32)) == ((s * 0x9E3779B97F4A7C15) & M64), "sal_nat WGSL difiere"
    print("OK 64-bit: 10000 entradas identicas entre revolver_nat (WGSL/HLSL) y SplitMix64.")


def verificar_ruido3_y_capas():
    rng = random.Random(77)
    # 1. ruido3_n y nubes3_n: 0 bits de diferencia frente a 3 llamadas a ruido/nubes.
    c_ref = Contador()
    c_opt = Contador()
    for _ in range(500):
        p0 = (rng.uniform(-50, 50), rng.uniform(-50, 50), rng.uniform(-50, 50))
        p1 = add3(p0, (0.05 * rng.uniform(-1, 1), 0.05 * rng.uniform(-1, 1), 0.05 * rng.uniform(-1, 1)))
        p2 = add3(p0, (0.05 * rng.uniform(-1, 1), 0.05 * rng.uniform(-1, 1), 0.05 * rng.uniform(-1, 1)))
        s = rng.randint(1, 5000)
        a = (nubes64(p0, 4, s, c_ref), nubes64(p1, 4, s, c_ref), nubes64(p2, 4, s, c_ref))
        b = nubes3_n(p0, p1, p2, 4, s, c_opt)
        assert a == b, f"nubes3_n difiere: {a} vs {b}"
    # 2. crateres_n con recorte conservador: 0 bits de diferencia.
    cc_ref = Contador()
    cc_opt = Contador()
    for _ in range(500):
        p = (rng.uniform(-20, 20), rng.uniform(-20, 20), rng.uniform(-20, 20))
        assert crateres(p, 303, cc_ref, False) == crateres(p, 303, cc_opt, True), "crateres_n difiere"
    # 3. salta_aporta en rango (-0.7, 0.12): escalar(0.3, 0.75, canto*(1+1.6*nubes(3))) == 0 siempre.
    for _ in range(1000):
        canto = rng.uniform(-0.699, 0.119)
        p = (rng.uniform(-50, 50), rng.uniform(-50, 50), rng.uniform(-50, 50))
        v = escalar(0.3, 0.75, canto * (1.0 + 1.6 * nubes64(p, 3, 11, Contador())))
        assert v == 0.0, f"salta_aporta fallo con canto={canto}: v={v}"
    print(f"OK nubes3_n (500x4 octavas): 0 bits diff | celdas {c_ref.celdas} -> {c_opt.celdas} (-{(1-c_opt.celdas/c_ref.celdas)*100:.1f}%) | ops hw64 {c_ref.int32_sw64} -> {c_opt.int32_hw64} (-{(1-c_opt.int32_hw64/c_ref.int32_sw64)*100:.1f}%)")
    print(f"OK crateres_n (500 pts): 0 bits diff | celdas {cc_ref.celdas} -> {cc_opt.celdas} (-{(1-cc_opt.celdas/cc_ref.celdas)*100:.1f}%)")


def suave01_d(t):
    return (t * t * (3.0 - 2.0 * t), 6.0 * t * (1.0 - t))


def escalar_d(a, b, x):
    u = (x - a) / (b - a)
    if u <= 0.0:
        return (0.0, 0.0)
    if u >= 1.0:
        return (1.0, 0.0)
    return (u * u * (3.0 - 2.0 * u), 6.0 * u * (1.0 - u) / (b - a))


def orilla_d(x, a):
    t = x - math.floor(x / a) * a
    if t == 0.0 or t == a - t:
        return (min(t, a - t), 0.0)
    return (min(t, a - t), 1.0 if t < a - t else -1.0)


def signo0(x):
    if x == 0.0:
        return 0.0
    return 1.0 if x > 0.0 else -1.0


def plano_ejes(m, n):
    a = abs(dot3(n, m["u"]))
    b = abs(dot3(n, m["v"]))
    c = abs(dot3(n, m["w"]))
    if a >= b and a >= c:
        return (m["v"], m["w"])
    if b >= c:
        return (m["u"], m["w"])
    return (m["u"], m["v"])


def ruido_grad64(p, s, cnt, nativo=False):
    cx = math.floor(clamp(p[0], -ORIGEN, ORIGEN))
    cy = math.floor(clamp(p[1], -ORIGEN, ORIGEN))
    cz = math.floor(clamp(p[2], -ORIGEN, ORIGEN))
    fx, dfx = suave01_d(clamp(p[0] - cx, 0.0, 1.0))
    fy, dfy = suave01_d(clamp(p[1] - cy, 0.0, 1.0))
    fz, dfz = suave01_d(clamp(p[2] - cz, 0.0, 1.0))
    sal = sal_de(s, cnt, nativo)
    x0, x1 = casilla(cx), casilla(cx + 1.0)
    y0, y1 = casilla(cy), casilla(cy + 1.0)
    z0, z1 = casilla(cz), casilla(cz + 1.0)
    v000 = celda64(x0, y0, z0, sal, cnt, nativo, nativo); v100 = celda64(x1, y0, z0, sal, cnt, nativo, nativo)
    v010 = celda64(x0, y1, z0, sal, cnt, nativo, nativo); v110 = celda64(x1, y1, z0, sal, cnt, nativo, nativo)
    v001 = celda64(x0, y0, z1, sal, cnt, nativo, nativo); v101 = celda64(x1, y0, z1, sal, cnt, nativo, nativo)
    v011 = celda64(x0, y1, z1, sal, cnt, nativo, nativo); v111 = celda64(x1, y1, z1, sal, cnt, nativo, nativo)
    k0 = v000; k1 = v100 - v000; k2 = v010 - v000; k3 = v001 - v000
    k4 = v000 - v100 - v010 + v110; k5 = v000 - v010 - v001 + v011
    k6 = v000 - v100 - v001 + v101; k7 = -v000 + v100 + v010 - v110 + v001 - v101 - v011 + v111
    val = (k0 + k1 * fx + k2 * fy + k3 * fz + k4 * fx * fy + k5 * fy * fz + k6 * fz * fx + k7 * fx * fy * fz) * 2.0 - 1.0
    dx = 2.0 * dfx * (k1 + k4 * fy + k6 * fz + k7 * fy * fz)
    dy = 2.0 * dfy * (k2 + k5 * fz + k4 * fx + k7 * fz * fx)
    dz = 2.0 * dfz * (k3 + k6 * fx + k5 * fy + k7 * fx * fy)
    return (val, (dx, dy, dz))


def nubes_grad64(p, capas, s, cnt, nativo=False):
    suma = 0.0; gx = gy = gz = 0.0; peso = 0.5; q = p
    ci, si, zi = 1.0, 0.0, 1.0
    for i in range(capas):
        val, g = ruido_grad64(q, s + i, cnt, nativo)
        suma += val * peso
        gx += (ci * g[0] - si * g[1]) * peso
        gy += (si * g[0] + ci * g[1]) * peso
        gz += (zi * g[2]) * peso
        peso *= 0.5
        q = avanza_nube(q)
        ci, si, zi = 1.62 * ci - 1.18 * si, 1.62 * si + 1.18 * ci, 2.03 * zi
    return (suma, (gx, gy, gz))


def rayones_grad(ab, gira, e, s, cnt, nativo=False):
    co, se = math.cos(gira), math.sin(gira)
    inv_y = 1.0 / (e * 0.03); inv_x = 1.0 / (e * 0.55)
    y = (ab[1] * co - ab[0] * se) * inv_y; franja = entera(y)
    x = (ab[0] * co + ab[1] * se) * inv_x + dado64(franja, 1.0, 1.0, s, cnt, nativo) * 7.0
    r = dado64(franja, entera(x), 2.0, s, cnt, nativo)
    if r < 0.86:
        return (0.0, 0.0, 0.0)
    largo = 0.15 + 0.35 * dado64(franja, entera(x), 3.0, s, cnt, nativo)
    fx = x - math.floor(x) - 0.5; fy = y - math.floor(y) - 0.5
    ex, dex = escalar_d(largo * 0.6, largo, abs(fx))
    ey, dey = escalar_d(0.03, 0.11, abs(fy))
    punta = 1.0 - ex; banda = 1.0 - ey; amp = (r - 0.86) * 7.0
    dval_dx = banda * (-dex * signo0(fx)) * amp
    dval_dy = (-dey * signo0(fy)) * punta * amp
    return (banda * punta * amp, dval_dx * (co * inv_x) + dval_dy * (-se * inv_y), dval_dx * (se * inv_x) + dval_dy * (co * inv_y))


def crateres_grad(p, s, cnt, nativo=False):
    cp = (entera(p[0]), entera(p[1]), entera(p[2]))
    antes = sub3(p, cp); despues = (cp[0] + 1.0 - p[0], cp[1] + 1.0 - p[1], cp[2] + 1.0 - p[2])
    suma = 0.0; gx = gy = gz = 0.0
    for i in range(27):
        ix, iy, iz = i % 3, (i // 3) % 3, i // 9
        fx = antes[0] if ix == 0 else (0.0 if ix == 1 else despues[0])
        fy = antes[1] if iy == 0 else (0.0 if iy == 1 else despues[1])
        fz = antes[2] if iz == 0 else (0.0 if iz == 1 else despues[2])
        f2 = fx * fx + fy * fy + fz * fz
        if f2 > 0.4:
            continue
        c = (cp[0] + ix - 1.0, cp[1] + iy - 1.0, cp[2] + iz - 1.0)
        r = 0.15 + 0.3 * dado64(c[0], c[1], c[2], s + 3, cnt, nativo)
        if nativo and min(fx, fy, fz) >= 0 and f2 > 2.0 * r * r:
            continue
        medio = (c[0] + dado64(c[0], c[1], c[2], s, cnt, nativo), c[1] + dado64(c[0], c[1], c[2], s + 1, cnt, nativo), c[2] + dado64(c[0], c[1], c[2], s + 2, cnt, nativo))
        diff = sub3(p, medio); L = len3(diff); d = L / r
        if d < 1.0:
            suma += r * (d * d * 1.2 - 1.0); k = 2.4 / r
            gx += diff[0] * k; gy += diff[1] * k; gz += diff[2] * k
        elif d < 1.4:
            suma += r * 0.2 * (1.0 - (d - 1.0) / 0.4); k = -0.5 / max(L, 1e-6)
            gx += diff[0] * k; gy += diff[1] * k; gz += diff[2] * k
    return (suma, (gx, gy, gz))


def alto_material(m, q, mira, canto, cnt, nativo=False):
    s = m["semilla"]; e = m["escala"]; cl = m["clase"]
    u = dot3(q, m["u"]); v = dot3(q, m["v"]); w = dot3(q, m["w"])
    if cl == 1:
        r = dado64(entera(v / e), 5.0, 1.0, s, cnt, nativo)
        tuerce = nubes64((u * 0.011 + r * 61.0, v * 0.045, w * 0.045), 3, s + 1, cnt, nativo)
        veta = suave01(0.5 + 0.5 * math.sin(v * 0.42 + w * 0.6 + tuerce * 17.0 + r * 40.0))
        fibra = ruido64((u * 0.09 + r * 31.0, v * 2.6, w * 2.6), s + 5, cnt, nativo)
        poro = escalar(0.5, 0.85, ruido64((u * 0.14, v * 3.7 + r * 11.0, w * 3.7), s + 6, cnt, nativo))
        junta = 1.0 - escalar(0.25, 1.1, orilla(v, e))
        raya = escalar(0.955, 0.985, 1.0 - abs(ruido64((u * 0.03 + v * 0.05, v * 0.33 - u * 0.06, 2.0), s + 17, cnt, nativo))) * escalar(0.1, 0.5, ruido64((u * 0.03, v * 0.03, 9.0), s + 18, cnt, nativo)) * m["desgaste"]
        alto = 0.035 * fibra + 0.05 * veta - 0.07 * poro - 0.7 * junta - 0.12 * raya
    elif cl == 2:
        salta = escalar(0.3, 0.75, canto * (1.0 + 1.6 * nubes64(mul3(q, 30.0 / e), 3, s + 11, cnt, nativo))) * m["desgaste"]
        alto = 0.006 * ruido64(mul3(q, 2.2), s + 7, cnt, nativo) - 0.02 * salta
    elif cl == 3:
        raya = ruido64((u * 0.05, v * 5.5, w * 5.5), s, cnt, nativo) * 0.6 + ruido64((u * 0.11, v * 13.0, w * 13.0), s + 1, cnt, nativo) * 0.4
        ab = plano_de(m, q, mira)
        rayon = max(rayones(ab, 0.31, e, s + 6, cnt, nativo), max(rayones(ab, 1.27, e, s + 7, cnt, nativo), rayones(ab, -0.86, e, s + 8, cnt, nativo))) * m["desgaste"]
        alto = 0.004 * raya - 0.012 * rayon
    elif cl == 4:
        a, b = plano_de(m, q, mira); pn = (a, b, 0.0)
        grano = nubes64(mul3(pn, 0.35), 4, s, cnt, nativo)
        onda = nubes64(mul3(pn, 1.6 / e), 4, s + 5, cnt, nativo)
        falta = escalar(0.16, 0.2, nubes64(mul3(pn, 2.7 / e), 5, s + 12, cnt, nativo) - 0.24 * (1.0 - m["desgaste"])) * escalar(0.0, 0.05, m["desgaste"])
        alto = 0.45 * grano + 0.8 * onda - 0.9 * falta
    elif cl == 5:
        a, b = plano_de(m, q, mira); pn = (a, b, 0.0)
        grano = nubes64(mul3(pn, 0.35), 4, s, cnt, nativo)
        al = e * 0.32; fila = entera(b / al)
        x = a + (0.0 if math.floor(fila * 0.5) * 2.0 == fila else e * 0.5) + ruido64((a * 0.05, b * 0.05, 3.0), s + 8, cnt, nativo) * e * 0.012
        y = b + ruido64((a * 0.05, b * 0.05, 7.0), s + 9, cnt, nativo) * e * 0.012
        cual = entera(x / e); r = dado64(cual, fila, 2.0, s + 2, cnt, nativo)
        dx = orilla(x, e); dy = orilla(y, al); vuelta = e * 0.06
        cerca = min(dx, dy)
        if dx < vuelta and dy < vuelta:
            cerca = vuelta - math.sqrt((vuelta - dx) ** 2 + (vuelta - dy) ** 2)
        mordida = escalar(0.1, 0.55, ruido64(mul3(pn, 7.0 / e), s + 10, cnt, nativo)) * (0.3 + m["desgaste"]) * e * 0.045
        borde = cerca - mordida + grano * e * 0.014
        junta = 1.0 - escalar(e * 0.016, e * 0.034, borde)
        lomo = escalar(e * 0.03, e * 0.085, borde)
        poro = escalar(0.4, 0.75, ruido64(mul3(pn, 0.8), s + 11, cnt, nativo)) * escalar(-0.2, 0.3, ruido64(mul3(pn, 0.12), s + 16, cnt, nativo))
        ladeo = (dado64(cual, fila, 5.0, s + 2, cnt, nativo) - 0.5) * (x / e - cual - 0.5) + (dado64(cual, fila, 6.0, s + 2, cnt, nativo) - 0.5) * (y / al - math.floor(y / al) - 0.5)
        cuerpo = 0.02 * grano + 0.045 * (r - 0.5) + 0.035 * ladeo - 0.022 * (1.0 - lomo) - 0.016 * poro
        alto = e * mix(cuerpo, 0.012 * grano - 0.085, junta)
    elif cl == 7:
        d = mul3(q, 1.0 / e)
        hoyo = crateres(mul3(d, 1.3), s, cnt, nativo) + 0.45 * crateres(mul3(d, 3.7), s + 10, cnt, nativo) + 0.2 * crateres(mul3(d, 9.1), s + 20, cnt, nativo)
        fino = nubes64(mul3(d, 6.0), 5, s + 40, cnt, nativo)
        alto = e * (0.16 * hoyo + 0.03 * fino)
    elif cl == 8:
        a, b = plano_de(m, q, mira)
        pa, pb = e, e * 0.62; ca, cb = entera(a / pa), entera(b / pb)
        corte = dado64(ca, cb, 3.0, s + 20, cnt, nativo)
        if corte > 0.45: pa *= 0.5; ca = entera(a / pa) + 5000.0
        if corte > 0.72: pb *= 0.5; cb = entera(b / pb) + 5000.0
        r = dado64(ca, cb, 1.0, s + 21, cnt, nativo); grueso = e * 0.012
        oa, ob = orilla(a, pa), orilla(b, pb)
        junta = 1.0 - escalar(grueso * 0.4, grueso, min(oa, ob))
        remache = 1.0 - escalar(grueso * 0.7, grueso * 1.1, math.hypot(oa - grueso * 4.0, ob - grueso * 4.0))
        salta = escalar(0.3, 0.75, canto * (1.0 + 1.6 * nubes64(mul3(q, 30.0 / e), 3, s + 11, cnt, nativo))) * m["desgaste"]
        alto = 0.006 * ruido64(mul3(q, 2.2), s + 7, cnt, nativo) + grueso * (0.5 * remache - 1.3 * junta + 0.25 * r) - 0.02 * salta
    elif cl == 9:
        alto = 0.5 * nubes64(mul3(q, 5.0 / e), 4, s, cnt, nativo)
    elif cl == 10:
        a, b = plano_de(m, q, mira); hilo = e * 0.02
        cruce = math.sin(a * 6.283185307 / hilo) * math.sin(b * 6.283185307 / hilo)
        grueso = ruido64((a * 0.4 / hilo, b * 0.05 / hilo, 1.0), s, cnt, nativo) + ruido64((a * 0.05 / hilo, b * 0.4 / hilo, 2.0), s + 1, cnt, nativo)
        alto = hilo * (0.16 * cruce + 0.1 * grueso)
    elif cl == 11:
        hoja = e * 0.012
        corre_hoja = ruido64((v * 1.5 / e, w * 1.5 / e, 3.0), s, cnt, nativo) * hoja * 1.5
        r = dado64(entera((u + corre_hoja) / hoja), 1.0, 1.0, s + 1, cnt, nativo)
        grupo = ruido64(((u + corre_hoja) * 0.18 / hoja, v * 0.6 / e, w * 0.6 / e), s + 2, cnt, nativo)
        alto = hoja * (0.5 * r + 0.8 * grupo)
    elif cl == 12:
        a, b = plano_de(m, q, mira)
        onda = math.sin(a * 6.283185307 / (e * 0.075))
        fibra = ruido64((a * 9.0 / e, b * 60.0 / e, 1.0), s, cnt, nativo) + 0.6 * ruido64((a * 70.0 / e, b * 14.0 / e, 2.0), s + 1, cnt, nativo)
        golpe = nubes64(mul3(q, 2.6 / e), 4, s + 2, cnt, nativo)
        alto = e * (0.0003 * onda + 0.0004 * fibra + 0.009 * golpe)
    elif cl == 13:
        onda = nubes64(mul3(q, 2.2 / e), 3, s, cnt, nativo)
        g = add3(mul3(q, 9.0 / e), (0.3 * onda, 0.3 * onda, 0.3 * onda))
        c = (entera(g[0]), entera(g[1]), entera(g[2]))
        r = 0.26 * dado64(c[0], c[1], c[2], s + 8, cnt, nativo) - 0.06
        peca = 0.0
        if r > 0.02:
            en = (0.3 + 0.4 * dado64(c[0], c[1], c[2], s + 5, cnt, nativo), 0.3 + 0.4 * dado64(c[0], c[1], c[2], s + 6, cnt, nativo), 0.3 + 0.4 * dado64(c[0], c[1], c[2], s + 7, cnt, nativo))
            peca = 1.0 - escalar(r * 0.6, r, len3(sub3(sub3(g, c), en)))
        alto = e * (0.006 * onda - 0.0015 * peca)
    else:
        alto = 0.0
    return alto * m["relieve"]


def alto_grad_material(m, q, mira, canto, cnt, nativo=False):
    s = m["semilla"]; e = m["escala"]; cl = m["clase"]
    u = dot3(q, m["u"]); v = dot3(q, m["v"]); w = dot3(q, m["w"])
    grad = (0.0, 0.0, 0.0)
    if cl == 1:
        r = dado64(entera(v / e), 5.0, 1.0, s, cnt, nativo)
        tu, gtu = nubes_grad64((u * 0.011 + r * 61.0, v * 0.045, w * 0.045), 3, s + 1, cnt, nativo)
        ang = v * 0.42 + w * 0.6 + tu * 17.0 + r * 40.0
        vd, dvd = suave01_d(0.5 + 0.5 * math.sin(ang)); dvk = dvd * (0.5 * math.cos(ang))
        fg, gfg = ruido_grad64((u * 0.09 + r * 31.0, v * 2.6, w * 2.6), s + 5, cnt, nativo)
        pg, gpg = ruido_grad64((u * 0.14, v * 3.7 + r * 11.0, w * 3.7), s + 6, cnt, nativo)
        pd, dpd = escalar_d(0.5, 0.85, pg)
        ov, dov = orilla_d(v, e); jd, djd = escalar_d(0.25, 1.1, ov); junta = 1.0 - jd
        raya = 0.0; dru = drv = 0.0
        if m["desgaste"] > 0.0:
            r1, gr1 = ruido_grad64((u * 0.03 + v * 0.05, v * 0.33 - u * 0.06, 2.0), s + 17, cnt, nativo)
            e1, de1 = escalar_d(0.955, 0.985, 1.0 - abs(r1))
            if e1 > 0.0:
                r2, gr2 = ruido_grad64((u * 0.03, v * 0.03, 9.0), s + 18, cnt, nativo)
                e2, de2 = escalar_d(0.1, 0.5, r2)
                raya = e1 * e2 * m["desgaste"]; sg = -signo0(r1)
                de1u = de1 * sg * (gr1[0] * 0.03 - gr1[1] * 0.06)
                de1v = de1 * sg * (gr1[0] * 0.05 + gr1[1] * 0.33)
                dru = (de1u * e2 + e1 * de2 * gr2[0] * 0.03) * m["desgaste"]
                drv = (de1v * e2 + e1 * de2 * gr2[1] * 0.03) * m["desgaste"]
        alto = 0.035 * fg + 0.05 * vd - 0.07 * pd - 0.7 * junta - 0.12 * raya
        gu = 0.035 * gfg[0] * 0.09 + 0.05 * dvk * (gtu[0] * 0.011 * 17.0) - 0.07 * dpd * gpg[0] * 0.14 - 0.12 * dru
        gv = 0.035 * gfg[1] * 2.6 + 0.05 * dvk * (0.42 + gtu[1] * 0.045 * 17.0) - 0.07 * dpd * gpg[1] * 3.7 + 0.7 * djd * dov - 0.12 * drv
        gw = 0.035 * gfg[2] * 2.6 + 0.05 * dvk * (0.6 + gtu[2] * 0.045 * 17.0) - 0.07 * dpd * gpg[2] * 3.7
        grad = add3(add3(mul3(m["u"], gu), mul3(m["v"], gv)), mul3(m["w"], gw))
    elif cl == 2:
        salta = 0.0; gsalta = (0.0, 0.0, 0.0)
        if m["desgaste"] > 0.0 and not (canto > -0.7 and canto < 0.12):
            ns, gns = nubes_grad64(mul3(q, 30.0 / e), 3, s + 11, cnt, nativo)
            es, des = escalar_d(0.3, 0.75, canto * (1.0 + 1.6 * ns))
            salta = es * m["desgaste"]
            gsalta = mul3(gns, des * canto * 1.6 * (30.0 / e) * m["desgaste"])
        rn, grn = ruido_grad64(mul3(q, 2.2), s + 7, cnt, nativo)
        alto = 0.006 * rn - 0.02 * salta
        grad = sub3(mul3(grn, 0.006 * 2.2), mul3(gsalta, 0.02))
    elif cl == 3:
        r0, gr0 = ruido_grad64((u * 0.05, v * 5.5, w * 5.5), s, cnt, nativo)
        r1, gr1 = ruido_grad64((u * 0.11, v * 13.0, w * 13.0), s + 1, cnt, nativo)
        raya = r0 * 0.6 + r1 * 0.4
        graya = add3(add3(mul3(m["u"], 0.6 * gr0[0] * 0.05 + 0.4 * gr1[0] * 0.11), mul3(m["v"], 0.6 * gr0[1] * 5.5 + 0.4 * gr1[1] * 13.0)), mul3(m["w"], 0.6 * gr0[2] * 5.5 + 0.4 * gr1[2] * 13.0))
        rayon = 0.0; gray = (0.0, 0.0, 0.0)
        if m["desgaste"] > 0.0:
            ea, eb = plano_ejes(m, mira); ab = (dot3(q, ea), dot3(q, eb))
            y0 = rayones_grad(ab, 0.31, e, s + 6, cnt, nativo)
            y1 = rayones_grad(ab, 1.27, e, s + 7, cnt, nativo)
            y2 = rayones_grad(ab, -0.86, e, s + 8, cnt, nativo)
            ym, gam, gbm = y0
            if y1[0] > ym: ym, gam, gbm = y1
            elif y1[0] == ym and ym > 0.0: gam, gbm = 0.5 * (gam + y1[1]), 0.5 * (gbm + y1[2])
            if y2[0] > ym: ym, gam, gbm = y2
            elif y2[0] == ym and ym > 0.0: gam, gbm = 0.5 * (gam + y2[1]), 0.5 * (gbm + y2[2])
            rayon = ym * m["desgaste"]
            gray = mul3(add3(mul3(ea, gam), mul3(eb, gbm)), m["desgaste"])
        alto = 0.004 * raya - 0.012 * rayon
        grad = sub3(mul3(graya, 0.004), mul3(gray, 0.012))
    elif cl == 4:
        ea, eb = plano_ejes(m, mira); a, b = dot3(q, ea), dot3(q, eb); pn = (a, b, 0.0)
        grano, ggr = nubes_grad64(mul3(pn, 0.35), 4, s, cnt, nativo)
        on, gon = nubes_grad64(mul3(pn, 1.6 / e), 4, s + 5, cnt, nativo)
        falta = 0.0; gfa = gfb = 0.0; kd = escalar(0.0, 0.05, m["desgaste"])
        if kd > 0.0:
            nf, gnf = nubes_grad64(mul3(pn, 2.7 / e), 5, s + 12, cnt, nativo)
            ef, def_ = escalar_d(0.16, 0.2, nf - 0.24 * (1.0 - m["desgaste"]))
            falta = ef * kd; gfa = def_ * gnf[0] * (2.7 / e) * kd; gfb = def_ * gnf[1] * (2.7 / e) * kd
        alto = 0.45 * grano + 0.8 * on - 0.9 * falta
        grad = add3(mul3(ea, 0.45 * ggr[0] * 0.35 + 0.8 * gon[0] * (1.6 / e) - 0.9 * gfa), mul3(eb, 0.45 * ggr[1] * 0.35 + 0.8 * gon[1] * (1.6 / e) - 0.9 * gfb))
    elif cl == 5:
        ea, eb = plano_ejes(m, mira); a, b = dot3(q, ea), dot3(q, eb); pn = (a, b, 0.0)
        grano, ggr = nubes_grad64(mul3(pn, 0.35), 4, s, cnt, nativo)
        ggra, ggrb = ggr[0] * 0.35, ggr[1] * 0.35
        al = e * 0.32; fila = entera(b / al)
        rx, grx = ruido_grad64((a * 0.05, b * 0.05, 3.0), s + 8, cnt, nativo)
        ry, gry = ruido_grad64((a * 0.05, b * 0.05, 7.0), s + 9, cnt, nativo)
        x = a + (0.0 if math.floor(fila * 0.5) * 2.0 == fila else e * 0.5) + rx * e * 0.012
        y = b + ry * e * 0.012
        dxa = 1.0 + grx[0] * 0.05 * e * 0.012; dxb = grx[1] * 0.05 * e * 0.012
        dya = gry[0] * 0.05 * e * 0.012; dyb = 1.0 + gry[1] * 0.05 * e * 0.012
        cual = entera(x / e); r = dado64(cual, fila, 2.0, s + 2, cnt, nativo)
        dx, ddx = orilla_d(x, e); dy, ddy = orilla_d(y, al); vuelta = e * 0.06
        if dx < vuelta and dy < vuelta:
            ux, uy = vuelta - dx, vuelta - dy; rho = math.hypot(ux, uy)
            cerca = vuelta - rho; dcx, dcy = (ux / rho, uy / rho) if rho > 0.0 else (0.0, 0.0)
        elif dx < dy: cerca, dcx, dcy = dx, 1.0, 0.0
        elif dy < dx: cerca, dcx, dcy = dy, 0.0, 1.0
        else: cerca, dcx, dcy = dx, 0.5, 0.5
        dca = dcx * ddx * dxa + dcy * ddy * dya; dcb = dcx * ddx * dxb + dcy * ddy * dyb
        rm, grm = ruido_grad64(mul3(pn, 7.0 / e), s + 10, cnt, nativo)
        em, dem = escalar_d(0.1, 0.55, rm); km = (0.3 + m["desgaste"]) * e * 0.045
        borde = cerca - em * km + grano * e * 0.014
        dba = dca - dem * grm[0] * (7.0 / e) * km + ggra * e * 0.014
        dbb = dcb - dem * grm[1] * (7.0 / e) * km + ggrb * e * 0.014
        ej, dej = escalar_d(e * 0.016, e * 0.034, borde); junta = 1.0 - ej
        el, del_ = escalar_d(e * 0.03, e * 0.085, borde)
        rp1, grp1 = ruido_grad64(mul3(pn, 0.8), s + 11, cnt, nativo); ep1, dep1 = escalar_d(0.4, 0.75, rp1)
        poro = 0.0; dpoa = dpob = 0.0
        if ep1 > 0.0:
            rp2, grp2 = ruido_grad64(mul3(pn, 0.12), s + 16, cnt, nativo); ep2, dep2 = escalar_d(-0.2, 0.3, rp2)
            poro = ep1 * ep2
            dpoa = dep1 * grp1[0] * 0.8 * ep2 + ep1 * dep2 * grp2[0] * 0.12
            dpob = dep1 * grp1[1] * 0.8 * ep2 + ep1 * dep2 * grp2[1] * 0.12
        sx = dado64(cual, fila, 5.0, s + 2, cnt, nativo) - 0.5; sy = dado64(cual, fila, 6.0, s + 2, cnt, nativo) - 0.5
        ladeo = sx * (x / e - cual - 0.5) + sy * (y / al - math.floor(y / al) - 0.5)
        dlada = sx * (dxa / e) + sy * (dya / al); dladb = sx * (dxb / e) + sy * (dyb / al)
        cuerpo = 0.02 * grano + 0.045 * (r - 0.5) + 0.035 * ladeo - 0.022 * (1.0 - el) - 0.016 * poro
        dcua = 0.02 * ggra + 0.035 * dlada + 0.022 * del_ * dba - 0.016 * dpoa
        dcub = 0.02 * ggrb + 0.035 * dladb + 0.022 * del_ * dbb - 0.016 * dpob
        fj = 0.012 * grano - 0.085
        alto = e * mix(cuerpo, fj, junta)
        ga = e * (dcua * (1.0 - junta) + 0.012 * ggra * junta + (fj - cuerpo) * (-dej * dba))
        gb = e * (dcub * (1.0 - junta) + 0.012 * ggrb * junta + (fj - cuerpo) * (-dej * dbb))
        grad = add3(mul3(ea, ga), mul3(eb, gb))
    elif cl == 7:
        d = mul3(q, 1.0 / e)
        h0, gh0 = crateres_grad(mul3(d, 1.3), s, cnt, nativo)
        h1, gh1 = crateres_grad(mul3(d, 3.7), s + 10, cnt, nativo)
        h2, gh2 = crateres_grad(mul3(d, 9.1), s + 20, cnt, nativo)
        hoyo = h0 + 0.45 * h1 + 0.2 * h2
        ghoyo = add3(add3(mul3(gh0, 1.3), mul3(gh1, 0.45 * 3.7)), mul3(gh2, 0.2 * 9.1))
        fino, gfino = nubes_grad64(mul3(d, 6.0), 5, s + 40, cnt, nativo)
        alto = e * (0.16 * hoyo + 0.03 * fino)
        grad = add3(mul3(ghoyo, 0.16), mul3(gfino, 0.03 * 6.0))
    elif cl == 8:
        ea, eb = plano_ejes(m, mira); a, b = dot3(q, ea), dot3(q, eb)
        pa, pb = e, e * 0.62; ca, cb = entera(a / pa), entera(b / pb)
        corte = dado64(ca, cb, 3.0, s + 20, cnt, nativo)
        if corte > 0.45: pa *= 0.5; ca = entera(a / pa) + 5000.0
        if corte > 0.72: pb *= 0.5; cb = entera(b / pb) + 5000.0
        r = dado64(ca, cb, 1.0, s + 21, cnt, nativo); grueso = e * 0.012
        oa, doa = orilla_d(a, pa); ob, dob = orilla_d(b, pb)
        if oa < ob: bm, dbma, dbmb = oa, doa, 0.0
        elif ob < oa: bm, dbma, dbmb = ob, 0.0, dob
        else: bm, dbma, dbmb = oa, 0.5 * doa, 0.5 * dob
        ej, dej = escalar_d(grueso * 0.4, grueso, bm); junta = 1.0 - ej
        rx, ry = oa - grueso * 4.0, ob - grueso * 4.0; rl = math.hypot(rx, ry)
        er, der = escalar_d(grueso * 0.7, grueso * 1.1, rl); remache = 1.0 - er
        drema, dremb = (-der * (rx / rl) * doa, -der * (ry / rl) * dob) if rl > 0.0 else (0.0, 0.0)
        salta = 0.0; gsalta = (0.0, 0.0, 0.0)
        if m["desgaste"] > 0.0 and not (canto > -0.7 and canto < 0.12):
            ns, gns = nubes_grad64(mul3(q, 30.0 / e), 3, s + 11, cnt, nativo)
            es, des = escalar_d(0.3, 0.75, canto * (1.0 + 1.6 * ns))
            salta = es * m["desgaste"]
            gsalta = mul3(gns, des * canto * 1.6 * (30.0 / e) * m["desgaste"])
        rn, grn = ruido_grad64(mul3(q, 2.2), s + 7, cnt, nativo)
        alto = 0.006 * rn + grueso * (0.5 * remache - 1.3 * junta + 0.25 * r) - 0.02 * salta
        ga = grueso * (0.5 * drema + 1.3 * dej * dbma); gb = grueso * (0.5 * dremb + 1.3 * dej * dbmb)
        grad = sub3(add3(mul3(grn, 0.006 * 2.2), add3(mul3(ea, ga), mul3(eb, gb))), mul3(gsalta, 0.02))
    elif cl == 9:
        dob, gdob = nubes_grad64(mul3(q, 5.0 / e), 4, s, cnt, nativo)
        alto = 0.5 * dob; grad = mul3(gdob, 0.5 * 5.0 / e)
    elif cl == 10:
        ea, eb = plano_ejes(m, mira); a, b = dot3(q, ea), dot3(q, eb); hilo = e * 0.02; k = 6.283185307 / hilo
        sa, ca_ = math.sin(a * k), math.cos(a * k); sb, cb_ = math.sin(b * k), math.cos(b * k); cruce = sa * sb
        r0, gr0 = ruido_grad64((a * 0.4 / hilo, b * 0.05 / hilo, 1.0), s, cnt, nativo)
        r1, gr1 = ruido_grad64((a * 0.05 / hilo, b * 0.4 / hilo, 2.0), s + 1, cnt, nativo)
        alto = hilo * (0.16 * cruce + 0.1 * (r0 + r1))
        ga = hilo * (0.16 * ca_ * k * sb + 0.1 * (gr0[0] * (0.4 / hilo) + gr1[0] * (0.05 / hilo)))
        gb = hilo * (0.16 * sa * cb_ * k + 0.1 * (gr0[1] * (0.05 / hilo) + gr1[1] * (0.4 / hilo)))
        grad = add3(mul3(ea, ga), mul3(eb, gb))
    elif cl == 11:
        hoja = e * 0.012
        rc, grc = ruido_grad64((v * 1.5 / e, w * 1.5 / e, 3.0), s, cnt, nativo); corre = rc * hoja * 1.5
        r = dado64(entera((u + corre) / hoja), 1.0, 1.0, s + 1, cnt, nativo)
        gp, ggp = ruido_grad64(((u + corre) * 0.18 / hoja, v * 0.6 / e, w * 0.6 / e), s + 2, cnt, nativo)
        alto = hoja * (0.5 * r + 0.8 * gp); ku = ggp[0] * (0.18 / hoja)
        dcv = grc[0] * (1.5 / e) * hoja * 1.5; dcw = grc[1] * (1.5 / e) * hoja * 1.5
        grad = add3(add3(mul3(m["u"], hoja * 0.8 * ku), mul3(m["v"], hoja * 0.8 * (ku * dcv + ggp[1] * (0.6 / e)))), mul3(m["w"], hoja * 0.8 * (ku * dcw + ggp[2] * (0.6 / e))))
    elif cl == 12:
        ea, eb = plano_ejes(m, mira); a, b = dot3(q, ea), dot3(q, eb); k = 6.283185307 / (e * 0.075)
        onda = math.sin(a * k)
        r0, gr0 = ruido_grad64((a * 9.0 / e, b * 60.0 / e, 1.0), s, cnt, nativo)
        r1, gr1 = ruido_grad64((a * 70.0 / e, b * 14.0 / e, 2.0), s + 1, cnt, nativo)
        fibra = r0 + 0.6 * r1; golpe, ggol = nubes_grad64(mul3(q, 2.6 / e), 4, s + 2, cnt, nativo)
        alto = e * (0.0003 * onda + 0.0004 * fibra + 0.009 * golpe)
        ga = e * (0.0003 * math.cos(a * k) * k + 0.0004 * (gr0[0] * (9.0 / e) + 0.6 * gr1[0] * (70.0 / e)))
        gb = e * (0.0004 * (gr0[1] * (60.0 / e) + 0.6 * gr1[1] * (14.0 / e)))
        grad = add3(add3(mul3(ea, ga), mul3(eb, gb)), mul3(ggol, 0.009 * 2.6))
    elif cl == 13:
        on, gon = nubes_grad64(mul3(q, 2.2 / e), 3, s, cnt, nativo); gon_q = mul3(gon, 2.2 / e)
        g = add3(mul3(q, 9.0 / e), (0.3 * on, 0.3 * on, 0.3 * on))
        c = (entera(g[0]), entera(g[1]), entera(g[2]))
        r = 0.26 * dado64(c[0], c[1], c[2], s + 8, cnt, nativo) - 0.06
        peca = 0.0; gpeca = (0.0, 0.0, 0.0)
        if r > 0.02:
            en = (0.3 + 0.4 * dado64(c[0], c[1], c[2], s + 5, cnt, nativo), 0.3 + 0.4 * dado64(c[0], c[1], c[2], s + 6, cnt, nativo), 0.3 + 0.4 * dado64(c[0], c[1], c[2], s + 7, cnt, nativo))
            diff = sub3(sub3(g, c), en); L = len3(diff); ep, dep = escalar_d(r * 0.6, r, L); peca = 1.0 - ep
            if L > 0.0 and dep != 0.0:
                dpg = mul3(diff, -dep / L)
                gpeca = add3(mul3(dpg, 9.0 / e), mul3(gon_q, 0.3 * (dpg[0] + dpg[1] + dpg[2])))
        alto = e * (0.006 * on - 0.0015 * peca)
        grad = mul3(sub3(mul3(gon_q, 0.006), mul3(gpeca, 0.0015)), e)
    else:
        alto = 0.0
    return (alto * m["relieve"], mul3(grad, m["relieve"]))


def verificar_derivadas_y_quiebres():
    rng = random.Random(42)
    u = mul3((0.7, 0.5, 0.3), 1.0 / len3((0.7, 0.5, 0.3)))
    ref = (0.0, 0.0, 1.0)
    v = (ref[1] * u[2] - ref[2] * u[1], ref[2] * u[0] - ref[0] * u[2], ref[0] * u[1] - ref[1] * u[0])
    v = mul3(v, 1.0 / len3(v))
    w = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
    nombres = {1: "madera", 2: "pintura", 3: "metal", 4: "pared", 5: "ladrillo", 7: "roca", 8: "paneles", 9: "plano", 10: "tela", 12: "carton", 13: "ceramica"}
    eps = 1e-5
    for cl, nom in nombres.items():
        m = {"clase": cl, "u": u, "v": v, "w": w, "escala": 42.0, "semilla": 303, "relieve": 0.9, "desgaste": 0.7}
        peor = 0.0; c_fd = Contador(); c_an = Contador()
        for _ in range(150):
            q = (rng.uniform(-80, 80), rng.uniform(-80, 80), rng.uniform(-80, 80))
            mira = (rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-1, 1))
            mira = mul3(mira, 1.0 / len3(mira))
            canto = rng.uniform(0.0, 1.0)
            va, ga = alto_grad_material(m, q, mira, canto, c_an, True)
            vr = alto_material(m, q, mira, canto, c_fd, False)
            assert abs(va - vr) < 1e-12, f"{nom}: altura difiere {abs(va - vr)}"
            # Tambien cuenta el costo de 2 evaluaciones extra de relieve (3x total).
            alto_material(m, add3(q, (0.05, 0.0, 0.0)), mira, canto, c_fd, False)
            alto_material(m, add3(q, (0.0, 0.05, 0.0)), mira, canto, c_fd, False)
            for ax in range(3):
                dp = [0.0, 0.0, 0.0]; dp[ax] = eps
                d1 = (alto_material(m, add3(q, dp), mira, canto, Contador()) - alto_material(m, sub3(q, dp), mira, canto, Contador())) / (2.0 * eps)
                dp2 = [0.0, 0.0, 0.0]; dp2[ax] = eps * 0.5
                d2 = (alto_material(m, add3(q, dp2), mira, canto, Contador()) - alto_material(m, sub3(q, dp2), mira, canto, Contador())) / eps
                if abs(d1 - d2) <= 1e-3 * (1.0 + abs(d1)):
                    peor = max(peor, abs(ga[ax] - d1))
        # Quiebres explicitos: origen, costuras exactas, borde ±ORIGEN -> siempre finito, sin NaN.
        for qk in [(0.0, 0.0, 0.0), mul3(v, 42.0), mul3(v, 21.0), (ORIGEN, -ORIGEN, 0.0)]:
            vk, gk = alto_grad_material(m, qk, (0.0, 0.0, 1.0), 0.5, Contador(), True)
            assert math.isfinite(vk) and all(math.isfinite(x) for x in gk), f"{nom}: no finito en quiebre {qk}"
        assert peor < 1e-5, f"{nom}: error de derivada {peor}"
        print(f"OK derivada {nom:8s}: max_err={peor:.2e} | celdas_relieve {c_fd.celdas//150:3d} -> {c_an.celdas//150:3d} (-{(1-c_an.celdas/c_fd.celdas)*100:.1f}%)")


def pcg32(v):
    v &= M32
    st = (v * 747796405 + 2891336453) & M32
    w = (((st >> ((st >> 28) + 4)) ^ st) * 277803737) & M32
    return ((w >> 22) ^ w) & M32


def dado32(x, y, z, s):
    a = int(entera(x) + ORIGEN) & M32
    b = int(entera(y) + ORIGEN) & M32
    c = int(entera(z) + ORIGEN) & M32
    return (pcg32(a ^ pcg32(b ^ pcg32(c ^ pcg32(s & M32)))) >> 8) * 5.9604644775390625e-8


def verificar_azar32():
    # 1. Reparto uniforme (chi-cuadrado en 256 cubos, N=131072)
    N = 131072
    cubos = [0] * 256
    suma = 0.0; suma2 = 0.0
    for i in range(N):
        u = dado32(float(i % 64) - 32.0, float((i // 64) % 64) - 32.0, float(i // 4096) - 16.0, 303)
        assert 0.0 <= u < 1.0
        # Exactitud bit a bit f32 == f64 (multiplo exacto de 2^-24)
        assert f32(u) == u
        suma += u; suma2 += u * u
        cubos[int(u * 256)] += 1
    media = suma / N; var = suma2 / N - media * media
    esp = N / 256.0
    chi2 = sum((c - esp) ** 2 / esp for c in cubos)
    assert abs(media - 0.5) < 0.004 and abs(var - 1.0 / 12.0) < 0.002 and chi2 < 325.0

    # 2. Correlacion en X, Y, Z, diagonal y semilla consecutiva
    M = 32768
    cx = cy = cz = cd = cs = 0.0
    for i in range(M):
        x, y, z = float(i % 64) - 32.0, float((i // 64) % 32) - 16.0, float(i // 2048) - 8.0
        a = dado32(x, y, z, 101) - 0.5
        cx += a * (dado32(x + 1.0, y, z, 101) - 0.5) * 12.0
        cy += a * (dado32(x, y + 1.0, z, 101) - 0.5) * 12.0
        cz += a * (dado32(x, y, z + 1.0, 101) - 0.5) * 12.0
        cd += a * (dado32(x + 1.0, y + 1.0, z + 1.0, 101) - 0.5) * 12.0
        cs += a * (dado32(x, y, z, 102) - 0.5) * 12.0
    corrs = [cx / M, cy / M, cz / M, cd / M, cs / M]
    assert all(abs(r) < 0.02 for r in corrs), f"correlacion alta: {corrs}"

    # 3. Avalancha en los 24 bits altos
    peor_av = 0.0
    for eje in range(4):
        for bit in range(21):
            cambios = 0
            for t in range(512):
                inp = [1048576 + t * 3, 1048576 + t * 7, 1048576 + t * 11, 101 + t]
                h0 = pcg32(inp[0] ^ pcg32(inp[1] ^ pcg32(inp[2] ^ pcg32(inp[3])))) >> 8
                inp[eje] ^= (1 << bit)
                h1 = pcg32(inp[0] ^ pcg32(inp[1] ^ pcg32(inp[2] ^ pcg32(inp[3])))) >> 8
                cambios += bin(h0 ^ h1).count("1")
            peor_av = max(peor_av, abs(cambios / (512 * 24.0) - 0.5))
    assert peor_av < 0.03, f"avalancha mala: {peor_av}"
    print(f"OK azar32: media={media:.5f} var={var:.5f} chi2={chi2:.1f}/255 | corr_max={max(abs(r) for r in corrs):.4f} | avalancha_max={peor_av:.4f}")


if __name__ == "__main__":
    verificar_64_bits()
    verificar_ruido3_y_capas()
    verificar_derivadas_y_quiebres()
    verificar_azar32()
