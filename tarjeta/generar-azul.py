"""Genera la tabla propia de ruido azul (64x64, 8 pares, 8 bits por par) sobre el Sobol+Owen de FORMIR.

Método: optimización jerárquica descendente de claves de ordenación (`ranking`, Heitz et al.,
SIGGRAPH 2019) con criterio de energía filtrada gaussiana en espacio de pantalla (Belcour y
Heitz, SIGGRAPH 2021) aplicada directamente sobre `par_entero` de `pantalla/reparto.blood` y
`tarjeta/gpu/materia.inc`. Preserva exactamente la estratificación diádica (0, m, 2)-net en
cada píxel. Qué celda le toca a cada punto lo decide `lugar_azul`, para no repetir el mosaico.

Uso: python tarjeta/generar-azul.py
Escribe `pantalla/azul.blood` y `tarjeta/gpu/azul.inc` con los mismos 8192 enteros de 32 bits.
"""
from pathlib import Path
import time
import numpy as np

LADO = 64
PARES = 8
BITS = 8
INTEGRANDOS = 192
SIGMA = 1.5
SEMILLA_BASE = 2026

U64 = np.uint64
U32 = np.uint32


def revolver_u64(x):
    with np.errstate(over="ignore"):
        x = np.asarray(x, dtype=U64)
        h = (x ^ (x >> U64(30))) * U64(0xbf58476d1ce4e5b9)
        h = (h ^ (h >> U64(27))) * U64(0x94d049bb133111eb)
        return h ^ (h >> U64(31))


def invertir_bits_u32(x):
    x = np.asarray(x, dtype=U32)
    x = ((x & U32(0x55555555)) << U32(1)) | ((x >> U32(1)) & U32(0x55555555))
    x = ((x & U32(0x33333333)) << U32(2)) | ((x >> U32(2)) & U32(0x33333333))
    x = ((x & U32(0x0f0f0f0f)) << U32(4)) | ((x >> U32(4)) & U32(0x0f0f0f0f))
    x = ((x & U32(0x00ff00ff)) << U32(8)) | ((x >> U32(8)) & U32(0x00ff00ff))
    return (x << U32(16)) | (x >> U32(16))


def por_niveles(x, sal):
    with np.errstate(over="ignore"):
        v = np.asarray(x, dtype=U32) + np.asarray(sal, dtype=U32)
        v = v ^ (v * U32(0x5b3c1d66))
        v = v ^ (v * U32(0xa94f0c2a))
        v = v + ((np.asarray(sal, dtype=U32) >> U32(16)) | U32(1))
        v = v ^ (v * U32(0xd17e8b34))
        return v ^ (v * U32(0x72c9e45e))


def segunda(i):
    x = np.asarray(i, dtype=U32)
    x = x ^ ((x >> U32(8)) & U32(0x00ff))
    x = x ^ ((x >> U32(4)) & U32(0x0f0f))
    x = x ^ ((x >> U32(2)) & U32(0x3333))
    return x ^ ((x >> U32(1)) & U32(0x5555))


def par_entero(punto, muestra, cual):
    with np.errstate(over="ignore"):
        a = revolver_u64(U64(punto) ^ (U64(cual + 1) * U64(0x9e3779b97f4a7c15)))
        b = revolver_u64(a)
        i = invertir_bits_u32(por_niveles(invertir_bits_u32(muestra), (a & U64(0xffffffff)).astype(U32))) & U32(65535)
        x = invertir_bits_u32(por_niveles(i, (a >> U64(32)).astype(U32)))
        y = invertir_bits_u32(por_niveles(segunda(i), (b & U64(0xffffffff)).astype(U32)))
        return x, y


def crear_integrandos(rng, cantidad):
    funcs = []
    for k in range(cantidad):
        tipo = k % 4
        if tipo == 0:
            ang = rng.uniform(0.0, 2.0 * np.pi)
            nx, ny = np.cos(ang), np.sin(ang)
            c = rng.uniform(-0.35, 0.35)
            funcs.append(lambda x, y, nx=nx, ny=ny, c=c: ((x - 0.5) * nx + (y - 0.5) * ny > c).astype(np.float32))
        elif tipo == 1:
            t = rng.uniform(0.08, 0.92)
            en_x = (k // 4) % 2 == 0
            funcs.append(lambda x, y, t=t, en_x=en_x: ((x if en_x else y) < t).astype(np.float32))
        elif tipo == 2:
            cx, cy = rng.uniform(0.15, 0.85), rng.uniform(0.15, 0.85)
            s2 = rng.uniform(0.01, 0.08)
            funcs.append(lambda x, y, cx=cx, cy=cy, s2=s2: np.exp(-((x - cx) ** 2 + (y - cy) ** 2) / s2).astype(np.float32))
        else:
            ang = rng.uniform(0.0, 2.0 * np.pi)
            nx, ny = np.cos(ang), np.sin(ang)
            funcs.append(lambda x, y, nx=nx, ny=ny: (0.5 + 0.5 * ((x - 0.5) * nx + (y - 0.5) * ny)).astype(np.float32))
    return funcs


def vecinos_toroidales(lado, sigma=SIGMA, radio=3):
    n = lado * lado
    offs, pesos = [], []
    for dy in range(-radio, radio + 1):
        for dx in range(-radio, radio + 1):
            if dx == 0 and dy == 0:
                continue
            w = float(np.exp(-(dx * dx + dy * dy) / (2.0 * sigma * sigma)))
            if w > 0.01:
                offs.append((dy, dx))
                pesos.append(w)
    pesos = np.array(pesos, dtype=np.float32)
    ys = np.arange(lado)[:, None]
    xs = np.arange(lado)[None, :]
    nbrs = np.empty((n, len(offs)), dtype=np.int32)
    for k, (dy, dx) in enumerate(offs):
        nbrs[:, k] = (((ys + dy) % lado) * lado + ((xs + dx) % lado)).ravel()
    return nbrs, pesos


def optimizar_par(h_mosaico, cual, integrandos, nbrs, pesos, semilla):
    n = LADO * LADO
    m_total = 1 << BITS
    ks = np.arange(m_total, dtype=U32)
    bx, by = par_entero(h_mosaico[:, None], ks[None, :], cual)
    ux = ((bx >> U32(8)).astype(np.float64) * 5.9604644775390625e-8).astype(np.float32)
    uy = ((by >> U32(8)).astype(np.float64) * 5.9604644775390625e-8).astype(np.float32)

    d_tot = len(integrandos)
    vals = np.empty((n, m_total, d_tot), dtype=np.float32)
    for d, fn in enumerate(integrandos):
        v = fn(ux, uy)
        vals[:, :, d] = v - v.mean()

    rng = np.random.default_rng(semilla)
    clave = np.zeros(n, dtype=U32)
    inicio = np.zeros(n, dtype=np.int32)
    filas = np.arange(n, dtype=np.int32)[:, None]

    for m in range(BITS - 1, -1, -1):
        mitad = 1 << m
        idx0 = inicio[:, None] + np.arange(mitad, dtype=np.int32)[None, :]
        idx1 = idx0 + mitad
        e0 = vals[filas, idx0].mean(axis=1)
        e1 = vals[filas, idx1].mean(axis=1)
        escala = np.sqrt(np.mean(0.5 * (e0 * e0 + e1 * e1), axis=0, keepdims=True)) + np.float32(1e-8)
        e0 /= escala
        e1 /= escala

        bit = rng.integers(0, 2, size=n, dtype=np.int8)
        actual = np.where(bit[:, None] == 0, e0, e1)
        s_vec = np.einsum("k,nkd->nd", pesos, actual[nbrs])
        delta_n = np.sum(e1 * e1 - e0 * e0, axis=1)
        d10 = e1 - e0

        for _ in range(6):
            orden = rng.permutation(n)
            cambios = 0
            for p in orden:
                if bit[p] == 0:
                    if float(delta_n[p]) + 2.0 * float(np.dot(d10[p], s_vec[p])) < -1e-6:
                        bit[p] = 1
                        s_vec[nbrs[p]] += pesos[:, None] * d10[p][None, :]
                        cambios += 1
                else:
                    if -float(delta_n[p]) - 2.0 * float(np.dot(d10[p], s_vec[p])) < -1e-6:
                        bit[p] = 0
                        s_vec[nbrs[p]] -= pesos[:, None] * d10[p][None, :]
                        cambios += 1
            if cambios == 0:
                break

        clave |= bit.astype(U32) << U32(m)
        inicio += bit.astype(np.int32) * mitad

    return clave.astype(np.uint8)


def filtro_atrous(img, pasadas=3):
    a = img.copy()
    pesos = [0.0625, 0.25, 0.375, 0.25, 0.0625]
    pasos = [-2, -1, 0, 1, 2]
    for v in range(pasadas):
        salto = 1 << v
        tmp = sum(w * np.roll(a, o * salto, axis=-1) for o, w in zip(pasos, pesos))
        a = sum(w * np.roll(tmp, o * salto, axis=-2) for o, w in zip(pasos, pesos))
    return a


def escribir_blood(ruta, bytes_tabla):
    # bytes_tabla: (LADO, LADO, PARES) uint8
    lineas = [
        "/// Tabla propia de ruido azul entre píxeles (64x64, 8 pares de dimensiones, 8 bits por par).",
        "/// Generada por `tarjeta/generar-azul.py` mediante optimización descendente de claves de ordenación",
        "/// (Heitz et al., SIGGRAPH 2019; Belcour y Heitz, SIGGRAPH 2021) sobre el Sobol+Owen de `reparto.blood`.",
        "namespace pantalla",
        "",
        "const LADO_AZUL: u64 = 64",
        "",
        "priv const FILAS_AZUL: [str; 64] = [",
    ]
    for y in range(LADO):
        hx = bytes_tabla[y].tobytes().hex()
        coma = "," if y + 1 < LADO else ""
        lineas.append(f'    "{hx}"{coma}')
    lineas.extend([
        "]",
        "",
        "priv fn hex_byte_azul(s: str, i: u64) -> u32 {",
        "    let a = s.byte(i)",
        "    let b = s.byte(i + 1)",
        "    let hi = if a >= 97u8 { (a - 87u8).to_u32() } else { (a - 48u8).to_u32() }",
        "    let lo = if b >= 97u8 { (b - 87u8).to_u32() } else { (b - 48u8).to_u32() }",
        "    (hi << 4u32) | lo",
        "}",
        "",
        "/// Desempaqueta la tabla en 8192 palabras de 32 bits (dos por píxel del mosaico 64x64).",
        "fn tabla_azul() -> Vec<u32> {",
        "    let out = std.Vec.with_capacity<u32>(LADO_AZUL * LADO_AZUL * 2)",
        "    for y in 0..LADO_AZUL {",
        "        let fila = FILAS_AZUL[y]",
        "        for i in 0..LADO_AZUL * 2 {",
        "            let k = i * 8",
        "            let w = hex_byte_azul(fila, k) | (hex_byte_azul(fila, k + 2) << 8u32) | (hex_byte_azul(fila, k + 4) << 16u32) | (hex_byte_azul(fila, k + 6) << 24u32)",
        "            out.push(w)",
        "        }",
        "    }",
        "    out",
        "}",
        "",
        "/// Claves de ordenación de la celda `(x, fila)` para los 8 pares primarios (4 bytes por palabra).",
        "@inline",
        "fn azul_par(tabla: Vec<u32>, x: u64, fila: u64) -> (u32, u32) {",
        "    let idx = ((fila & 63u64) * LADO_AZUL + (x & 63u64)) * 2u64",
        "    (tabla[idx], tabla[idx + 1])",
        "}",
        "",
        "/// Semilla de cada celda del mosaico. Va fija porque las claves se buscaron para ella; `lugar_azul` elige la celda.",
        "@inline",
        "fn semilla_azul(x: u64, fila: u64) -> u64 {",
        "    revolver(((fila & 63u64) * LADO_AZUL + (x & 63u64)).wrapping_mul(0x9e3779b97f4a7c15u64))",
        "}",
        "",
    ])
    ruta.write_text("\n".join(lineas), encoding="utf8", newline="\n")


def escribir_c(ruta, palabras):
    lineas = [
        "// Generado por tarjeta/generar-azul.py. No editar a mano.",
        "// Mosaico 64x64 de claves de ordenación de ruido azul (8 pares de 8 bits en 2 uint32 por píxel).",
        f"#define AZUL_LADO {LADO}u",
        f"#define AZUL_PALABRAS {len(palabras)}u",
        "static const uint32_t AZUL_TABLA[AZUL_PALABRAS] = {",
    ]
    for i in range(0, len(palabras), 8):
        trozo = ", ".join(f"0x{int(w):08x}u" for w in palabras[i : i + 8])
        coma = "," if i + 8 < len(palabras) else ""
        lineas.append(f"    {trozo}{coma}")
    lineas.append("};")
    lineas.append("")
    ruta.write_text("\n".join(lineas), encoding="utf8", newline="\n")


def main():
    raiz = Path(__file__).resolve().parent.parent
    ys, xs = np.meshgrid(np.arange(LADO, dtype=U64), np.arange(LADO, dtype=U64), indexing="ij")
    with np.errstate(over="ignore"):
        h_mosaico = revolver_u64((ys * U64(LADO) + xs) * U64(0x9e3779b97f4a7c15)).ravel()

    nbrs, pesos = vecinos_toroidales(LADO)
    eval_funcs = crear_integrandos(np.random.default_rng(9999), 64)
    tabla = np.zeros((LADO, LADO, PARES), dtype=np.uint8)
    t_inicio = time.perf_counter()

    for cual in range(PARES):
        t0 = time.perf_counter()
        train = crear_integrandos(np.random.default_rng(SEMILLA_BASE + cual * 97), INTEGRANDOS)
        clave = optimizar_par(h_mosaico, cual, train, nbrs, pesos, SEMILLA_BASE + 1000 + cual * 31)
        tabla[:, :, cual] = clave.reshape(LADO, LADO)

        # Verificación rápida en integrandos no vistos a 16 y 64 spp
        gan = {}
        for spp in (16, 64):
            ks = np.arange(spp, dtype=U32)
            bx, by = par_entero(h_mosaico[:, None], ks[None, :], cual)
            rx, ry = par_entero(h_mosaico[:, None], ks[None, :] ^ clave.astype(U32)[:, None], cual)
            ubx = ((bx >> U32(8)).astype(np.float64) * 5.9604644775390625e-8).reshape(LADO, LADO, spp)
            uby = ((by >> U32(8)).astype(np.float64) * 5.9604644775390625e-8).reshape(LADO, LADO, spp)
            urx = ((rx >> U32(8)).astype(np.float64) * 5.9604644775390625e-8).reshape(LADO, LADO, spp)
            ury = ((ry >> U32(8)).astype(np.float64) * 5.9604644775390625e-8).reshape(LADO, LADO, spp)
            ab, ar = [], []
            for fn in eval_funcs:
                vb = fn(ubx, uby).mean(axis=-1); vr = fn(urx, ury).mean(axis=-1)
                ab.append(np.mean(filtro_atrous(vb - vb.mean(), 3) ** 2))
                ar.append(np.mean(filtro_atrous(vr - vr.mean(), 3) ** 2))
            gan[spp] = (1.0 - np.sqrt(np.mean(ar)) / np.sqrt(np.mean(ab))) * 100.0
        print(f"par {cual}: {time.perf_counter() - t0:.1f}s | mejora à-trous 16spp={gan[16]:+.1f}% 64spp={gan[64]:+.1f}%")

    palabras = np.frombuffer(tabla.tobytes(), dtype="<u4")
    assert len(palabras) == LADO * LADO * 2
    escribir_blood(raiz / "pantalla" / "azul.blood", tabla)
    escribir_c(raiz / "tarjeta" / "gpu" / "azul.inc", palabras)
    print(f"Listo en {time.perf_counter() - t_inicio:.1f}s: {len(palabras)} palabras (32 KB) escritas en pantalla/azul.blood y tarjeta/gpu/azul.inc")


if __name__ == "__main__":
    main()
