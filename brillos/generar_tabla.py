"""Hace la tabla de `brillos/vuelta.blood` y `tarjeta/gpu/rayos.inc`. Desde la raíz: python brillos/generar_tabla.py (NumPy).

Cuánta luz devuelve un reflejo GGX visto con coseno m, integrada con caras visibles: E = f0 * A + B.
Se guardan A - 1 + q y B - q, con q = (1 - m)^5, porque lo que queda es suave. El eje es m / (m + alfa).
"""
import re
import numpy as np

N = 16
R0 = 0.045
U, W = [x.ravel() for x in np.meshgrid((np.arange(400) + 0.5) / 400, (np.arange(240) + 0.5) / 240, indexing="ij")]


def ab(r, m, correlada):
    a = r * r
    a2 = a * a
    v = np.array([np.sqrt(1 - m * m), 0.0, m])
    e = v * [a, a, 1.0]
    e /= np.linalg.norm(e)
    z = (1 - U) * (1 + e[2]) - e[2]
    s = np.sqrt(np.maximum(1 - z * z, 0))
    h = np.stack([(s * np.cos(2 * np.pi * W) + e[0]) * a, (s * np.sin(2 * np.pi * W) + e[1]) * a, np.maximum(z + e[2], 0)], 1)
    h /= np.linalg.norm(h, axis=1)[:, None]
    vh = np.clip(h @ v, 0, 1)
    l = 2 * vh * h[:, 2] - m
    ok = l > 0
    l = np.where(ok, l, 1.0)
    tl = np.sqrt(a2 + (1 - a2) * l * l)
    tv = np.sqrt(a2 + (1 - a2) * m * m)
    g = l * (m + tv) / (l * tv + m * tl) if correlada else 2 * l / (l + tl)
    g = np.where(ok, g, 0.0)
    f = (1 - vh) ** 5
    return np.array([(g * (1 - f)).mean(), (g * f).mean()])


def tabla(correlada):
    t = np.zeros((N, N, 2))
    for i in range(N):
        r = R0 + (1 - R0) * i / (N - 1)
        a = r * r
        for j in range(N):
            q = j / (N - 1) / (1 + a)
            m = min(max(a * q / (1 - q), 1e-4), 1.0)
            t[i, j] = ab(r, m, correlada) + np.array([-1, 0]) + np.array([1, -1]) * (1 - m) ** 5
    return t


def leer(t, r, m):
    a = r * r
    x = (r - R0) / (1 - R0) * (N - 1)
    y = m / (m + a) * (1 + a) * (N - 1)
    i, j = min(int(x), N - 2), min(int(y), N - 2)
    u, w = x - i, y - j
    q = (1 - m) ** 5
    return (1 - u) * ((1 - w) * t[i, j] + w * t[i, j + 1]) + u * ((1 - w) * t[i + 1, j] + w * t[i + 1, j + 1]) + np.array([1 - q, q])


def media(t):
    x, w = np.polynomial.legendre.leggauss(64)
    x, w = (x + 1) / 2, w / 2
    return np.array([sum(w[k] * 2 * x[k] * leer(t, R0 + (1 - R0) * i / (N - 1), x[k]) for k in range(64)) for i in range(N)])


def poner(ruta, trozo):
    s = open(ruta, encoding="utf8", newline="").read()
    nl = "\r\n" if "\r\n" in s else "\n"
    s, n = re.subn(r"(// TABLA\n).*?(// FIN TABLA)", lambda m: m[1] + trozo + m[2], s.replace("\r\n", "\n"), flags=re.S)
    assert n == 1, ruta
    open(ruta, "w", encoding="utf8", newline="").write(s.replace("\n", nl))


if __name__ == "__main__":
    ts = [tabla(False), tabla(True)]
    ms = np.concatenate([media(t) for t in ts])
    ts = np.concatenate([t.reshape(-1, 2) for t in ts])
    num = lambda x: f"{x + 0.0:.5f}"
    filas = lambda t, f: ",\n".join("    " + ", ".join(f(p) for p in t[i:i + 8]) for i in range(0, len(t), 8))
    par = lambda p: f"{num(p[0])}, {num(p[1])}"
    vec = lambda p: f"vec2f({num(p[0])}, {num(p[1])})"
    poner("brillos/vuelta.blood", f"priv const VUELTAS: [f64; {2 * len(ts)}] = [\n{filas(ts, par)}\n]\npriv const MEDIAS: [f64; {2 * len(ms)}] = [\n{filas(ms, par)}\n]\n")
    poner("tarjeta/gpu/vuelta.inc", f"const VUELTAS: array<vec2f, {len(ts)}> = array<vec2f, {len(ts)}>(\n{filas(ts, vec)});\nconst MEDIAS: array<vec2f, {len(ms)}> = array<vec2f, {len(ms)}>(\n{filas(ms, vec)});\n")
