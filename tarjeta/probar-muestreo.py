"""Verificación matemática, paridad CPU/GPU y pruebas contra referencia de 2048 muestras para Idea 4.

Comprueba sin compilar ni medir segundos:
  1. Muestreo acotado de caras visibles (Eto y Tokuyoshi, SIGGRAPH Asia 2023): conteo de rechazos,
     horno blanco (< 0.5 %), mezcla con lámparas sin sesgo y prueba del sesgo al omitir NEE/MIS.
  2. Piso del reparto entre reflejo y mate (0.12 vs 0.02): horno blanco (< 0.5 %) y varianza.
  3. Sombra correlacionada en altura de Smith (Heitz, JCGT 2014, ec. 99): simetría, cotas,
     recuperación rasante y horno blanco (< 0.5 %) con VNDF estándar y acotado.
  4. Paridad numérica CPU (f64) vs GPU (f32, incluyendo cross(n, h) de camino.inc).
  5. Tabla de ruido azul: paridad exacta pantalla/azul.blood == tarjeta/gpu/azul.inc, celdas
     diádicas (0, m, 2)-net, independencia entre ejes/pares, ganancia filtrada y sin parpadeo.
  6. Referencia independiente de 2048 muestras (64 muestras vs 2048 muestras, crudo y filtrado).
  7. Auditoría estática de código Blood, capas del sistema, traducción a_hlsl.py y medir-muestreo.py.

Uso: python tarjeta/probar-muestreo.py
"""
import ast
import importlib.util
import math
import pathlib
import re
import subprocess
import sys
import tempfile
import numpy as np

RAIZ = pathlib.Path(__file__).resolve().parent.parent
PI = math.pi


def cargar_generador():
    spec = importlib.util.spec_from_file_location("generar_azul", RAIZ / "tarjeta" / "generar-azul.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def smith(c, a2):
    return 2.0 * c / (c + np.sqrt(a2 + (1.0 - a2) * c * c))


def smith_g2_correlada(nv, nl, a2):
    tv = np.sqrt(a2 + (1.0 - a2) * nv * nv)
    tl = np.sqrt(a2 + (1.0 - a2) * nl * nl)
    return 2.0 * nv * nl / (nl * tv + nv * tl)


def factor_acotado(nv, a2):
    a2c = np.minimum(a2, 1.0)
    s = 1.0 + np.sqrt(np.maximum(1.0 - nv * nv, 0.0))
    s2 = s * s
    return np.where(nv > 0.0, (1.0 - a2c) * s2 / (s2 + a2c * nv * nv), 1.0)


def cota_acotada(nv, a2):
    k = factor_acotado(nv, a2)
    t = np.sqrt(a2 + (1.0 - a2) * nv * nv)
    return (nv + t) / (k * nv + t)


def cara_vista_vec(v, alfa, u1, u2, acotado=False):
    ex, ey, ez = v[0] * alfa, v[1] * alfa, v[2]
    el = math.sqrt(ex * ex + ey * ey + ez * ez)
    ex, ey, ez = ex / el, ey / el, ez / el
    if acotado:
        a = min(alfa, 1.0)
        a2 = a * a
        s = 1.0 + math.hypot(v[0], v[1])
        s2 = s * s
        k = (1.0 - a2) * s2 / (s2 + a2 * v[2] * v[2]) if v[2] > 0.0 else 1.0
        b = k * ez
    else:
        b = ez
    z = (1.0 - u1) * (1.0 + b) - b
    r = np.sqrt(np.maximum(1.0 - z * z, 0.0))
    g = 2.0 * PI * u2
    hx = (r * np.cos(g) + ex) * alfa
    hy = (r * np.sin(g) + ey) * alfa
    hz = np.maximum(z + ez, 0.0)
    hl = np.sqrt(hx * hx + hy * hy + hz * hz)
    return hx / hl, hy / hl, hz / hl


def manda_vec(v, nv, difusa, f0, a2, sale, lx, ly, lz, parte, acotado, cota, correlada):
    nl = lz
    ok = nl > 0.0
    hx, hy, hz = v[0] + lx, v[1] + ly, v[2] + lz
    hl = np.maximum(np.sqrt(hx * hx + hy * hy + hz * hz), 1e-30)
    hx, hy, hz = hx / hl, hy / hl, hz / hl
    nh = np.clip(hz, 0.0, 1.0)
    vh = np.clip(v[0] * hx + v[1] * hy + v[2] * hz, 0.0, 1.0)
    fresnel = f0 + (1.0 - f0) * ((1.0 - vh) ** 5)
    d = 1.0 + (a2 - 1.0) * nh * nh
    ndf = a2 / (d * d)
    visto = ndf * sale / (4.0 * nv)
    pdf_ref = visto * cota if acotado else visto
    if correlada:
        ref = fresnel * (ndf * smith_g2_correlada(nv, np.maximum(nl, 1e-30), a2) / (4.0 * nv))
    else:
        ref = fresnel * (visto * smith(np.maximum(nl, 1e-30), a2))
    mate = difusa * (1.0 - fresnel) * nl
    seg = parte * pdf_ref + (1.0 - parte) * nl
    return np.where(ok, mate, 0.0), np.where(ok, ref, 0.0), np.where(ok, seg, 0.0)


def energia_horno_exacta(nv, asp, difusa, f0, correlada=False):
    v = (math.sqrt(1.0 - nv * nv), 0.0, nv)
    alfa = asp * asp
    a2 = alfa * alfa
    sale = float(smith(nv, a2))
    i = np.arange(300)
    j = np.arange(300)
    z = (i + 0.5) / 300.0
    g = 2.0 * PI * (j + 0.5) / 300.0
    r = np.sqrt(1.0 - z * z)
    lx = r[:, None] * np.cos(g)[None, :]
    ly = r[:, None] * np.sin(g)[None, :]
    lz = np.broadcast_to(z[:, None], (300, 300))
    mate, ref, _ = manda_vec(v, nv, difusa, f0, a2, sale, lx, ly, lz, 1.0, False, 1.0, correlada)
    return float(np.sum(mate + ref) * 2.0 / 90000.0)


def prueba_acotado(ga):
    print("\n[1] Muestreo acotado de caras visibles (Eto y Tokuyoshi 2023)")
    ks = np.arange(16384, dtype=np.uint32)
    rx, ry = ga.par_entero(np.uint64(19), ks, 2)
    tx, _ = ga.par_entero(np.uint64(19), ks, 3)
    ux = rx.astype(np.float64) * 2.3283064365386963e-10
    uy = ry.astype(np.float64) * 2.3283064365386963e-10
    ut = tx.astype(np.float64) * 2.3283064365386963e-10

    for nv, asp, metal in [(0.9, 0.85, 1.0), (0.3, 0.85, 1.0), (0.6, 0.6, 1.0), (0.9, 1.0, 1.0), (0.4, 0.9, 0.0)]:
        v = (math.sqrt(1.0 - nv * nv), 0.0, nv)
        alfa = asp * asp
        a2 = alfa * alfa
        f0 = 1.0 if metal > 0.5 else 0.04
        dif = 0.5 * (1.0 - metal)
        sale = float(smith(nv, a2))
        parte = 1.0 if metal > 0.5 else 0.4
        cota = float(cota_acotada(nv, a2))
        bien = energia_horno_exacta(nv, asp, dif, f0, False)

        # Estándar vs acotado
        res = {}
        for ac in (False, True):
            hx, hy, hz = cara_vista_vec(v, alfa, ux, uy, acotado=ac)
            vh = v[0] * hx + v[1] * hy + v[2] * hz
            sx, sy, sz = 2.0 * vh * hx - v[0], 2.0 * vh * hy - v[1], 2.0 * vh * hz - v[2]
            rej = float(np.mean(sz <= 0.0))
            rr = np.sqrt(ux)
            gg = 2.0 * PI * uy
            dx, dy, dz = rr * np.cos(gg), rr * np.sin(gg), np.sqrt(np.maximum(1.0 - ux, 0.0))
            es_ref = ut < parte
            lx = np.where(es_ref, sx, dx)
            ly = np.where(es_ref, sy, dy)
            lz = np.where(es_ref, sz, dz)
            mate, ref, seg = manda_vec(v, nv, dif, f0, a2, sale, lx, ly, lz, parte, ac, cota, False)
            pesa = np.where(seg > 0.0, (mate + ref) / np.maximum(seg, 1e-30), 0.0)
            assert float(np.max(pesa)) <= 1.0 / parte + 1e-5
            res[ac] = (float(np.mean(pesa)), float(np.var(pesa)), rej)

        err_bnd = abs(res[True][0] - bien) / bien * 100.0
        var_x = res[False][1] / max(res[True][1], 1e-18)
        print(f"  nv={nv:.1f} r={asp:.2f} m={metal:.0f}: rechazo {res[False][2]*100:5.2f}%->{res[True][2]*100:5.2f}% | horno err={err_bnd:.4f}% | var {var_x:.2f}x")
        assert res[True][2] < res[False][2]
        assert err_bnd < 0.5

    # Comprobación MIS con lámpara de disco: exacto con cota en ambos lados vs sesgo si se omite en NEE
    nv, asp = 0.7, 0.85
    v = (math.sqrt(1.0 - nv * nv), 0.0, nv)
    alfa = asp * asp
    a2 = alfa * alfa
    sale = float(smith(nv, a2))
    cota = float(cota_acotada(nv, a2))
    lp = np.array([0.0, 0.0, 2.5])
    radio = 0.8
    area = PI * radio * radio
    rng = np.random.default_rng(2026)
    n_mc = 200000
    u1, u2, u3, u4 = rng.random(n_mc), rng.random(n_mc), rng.random(n_mc), rng.random(n_mc)

    # NEE: disco en z=2.5 normal hacia abajo
    rq = np.sqrt(u1) * radio
    gq = 2.0 * PI * u2
    px, py, pz = rq * np.cos(gq), rq * np.sin(gq), np.full(n_mc, lp[2])
    largo = np.sqrt(px * px + py * py + pz * pz)
    lx, ly, lz = px / largo, py / largo, pz / largo
    k_cos = np.maximum(lz, 1e-6)
    pdf_l = (lp[2] ** 2) / (area * k_cos ** 3)  # densidad_luz sobre disco perpendicular a va=(0,0,2.5)
    # Nota: en FORMIR el disco gira hacia p, así que k_cos = dot(d, va)/|va| = lz y lejos2 = |va|^2.
    m_std = manda_vec(v, nv, 0.0, 1.0, a2, sale, lx, ly, lz, 1.0, False, 1.0, False)
    m_bnd = manda_vec(v, nv, 0.0, 1.0, a2, sale, lx, ly, lz, 1.0, True, cota, False)
    # Irradiancia de disco unitario orientado hacia p: tono_eff = 1 / (pdf_l * PI) en unidades de FORMIR (manda incluye 1/PI)
    w_std_nee = pdf_l / (pdf_l + m_std[2] / PI)
    w_bnd_nee = pdf_l / (pdf_l + m_bnd[2] / PI)
    # Estimador NEE (dividido entre pdf_l * PI porque manda ya divide por PI):
    nee_std = np.mean(m_std[1] * w_std_nee / (pdf_l * PI))
    nee_bnd = np.mean(m_bnd[1] * w_bnd_nee / (pdf_l * PI))
    nee_sin_corregir = np.mean(m_std[1] * w_std_nee / (pdf_l * PI))  # si alguien olvida cota en NEE

    # BSDF bounce
    def bsdf_mis(ac):
        hx, hy, hz = cara_vista_vec(v, alfa, u3, u4, acotado=ac)
        vh = v[0] * hx + v[1] * hy + v[2] * hz
        rx2, ry2, rz2 = 2.0 * vh * hx - v[0], 2.0 * vh * hy - v[1], 2.0 * vh * hz - v[2]
        hit = rz2 > 0.0
        t_hit = np.where(hit, lp[2] / np.maximum(rz2, 1e-9), -1.0)
        qx, qy = rx2 * t_hit, ry2 * t_hit
        cruza = hit & (qx * qx + qy * qy <= radio * radio)
        pl = (lp[2] ** 2) / (area * np.maximum(rz2, 1e-6) ** 3)
        _, ref, seg = manda_vec(v, nv, 0.0, 1.0, a2, sale, rx2, ry2, rz2, 1.0, ac, cota, False)
        w_bsdf = (seg / PI) / (pl + seg / PI)
        # Equivalente a peso_lampara en camino.inc: 1 - w_lampara = (seg/PI)/(pl + seg/PI)
        contrib = np.where(cruza & (seg > 0.0), (ref / np.maximum(seg, 1e-30)) * w_bsdf, 0.0)
        return float(np.mean(contrib))

    tot_std = float(nee_std) + bsdf_mis(False)
    tot_bnd = float(nee_bnd) + bsdf_mis(True)
    tot_bug = float(nee_sin_corregir) + bsdf_mis(True)
    err_mis = abs(tot_bnd - tot_std) / tot_std * 100.0
    err_bug = (tot_bug - tot_std) / tot_std * 100.0
    print(f"  MIS disco: std={tot_std:.6f}, acotado={tot_bnd:.6f} (dif={err_mis:.3f}%, <0.5%) | sin corregir NEE: sesgo={err_bug:+.2f}%")
    assert err_mis < 0.5
    assert abs(err_bug) > 1.0


def prueba_potencia():
    # Como en camino.inc, el cociente siempre cabe entre cero y uno.
    for tipo in (np.float32, np.float64):
        luz, rebote = np.meshgrid(np.logspace(-12, 12, 97, dtype=tipo), np.r_[tipo(0), np.logspace(-12, 12, 97, dtype=tipo)])
        t = np.minimum(luz, rebote) / np.maximum(luz, rebote)
        directo = np.where(rebote > luz, t * t, tipo(1)) / (1 + t * t)
        cruce = t / (1 + t * t)
        margen = 5 * np.finfo(tipo).eps
        np.testing.assert_allclose(directo * luz + cruce * rebote, luz, rtol=margen)
        np.testing.assert_allclose(directo, luz ** 2 / (luz ** 2 + rebote ** 2), rtol=margen, atol=margen)
    print("  Potencia de las lámparas en f32 y f64: OK")


def prueba_piso(ga):
    print("\n[2] Piso del reparto entre reflejo y mate (0.12 vs 0.02)")
    ks = np.arange(16384, dtype=np.uint32)
    rx, ry = ga.par_entero(np.uint64(42), ks, 2)
    _, ty = ga.par_entero(np.uint64(42), ks, 3)
    ux = rx.astype(np.float64) * 2.3283064365386963e-10
    uy = ry.astype(np.float64) * 2.3283064365386963e-10
    ut = ty.astype(np.float64) * 2.3283064365386963e-10

    casos = [
        ("yeso claro", 0.8, 0.85, 0.8),
        ("madera media", 0.7, 0.80, 0.4),
        ("cerámica pulida", 0.7, 0.15, 0.5),
        ("plástico oscuro", 0.7, 0.70, 0.1),
    ]
    for nombre, nv, asp, dif in casos:
        v = (math.sqrt(1.0 - nv * nv), 0.0, nv)
        alfa = asp * asp
        a2 = alfa * alfa
        f0 = 0.04
        sale = float(smith(nv, a2))
        lado = 1.0 - min(nv, 1.0)
        borde = f0 + (1.0 - f0) * (lado ** 5 * (1.0 - asp * 0.7))
        bien = energia_horno_exacta(nv, asp, dif, f0, False)
        out = {}
        for piso in (0.12, 0.02):
            parte = max(piso, min(0.9, borde / (borde + dif)))
            hx, hy, hz = cara_vista_vec(v, alfa, ux, uy, acotado=False)
            vh = v[0] * hx + v[1] * hy + v[2] * hz
            sx, sy, sz = 2.0 * vh * hx - v[0], 2.0 * vh * hy - v[1], 2.0 * vh * hz - v[2]
            rr = np.sqrt(ux)
            gg = 2.0 * PI * uy
            dx, dy, dz = rr * np.cos(gg), rr * np.sin(gg), np.sqrt(np.maximum(1.0 - ux, 0.0))
            es_ref = ut < parte
            lx, ly, lz = np.where(es_ref, sx, dx), np.where(es_ref, sy, dy), np.where(es_ref, sz, dz)
            mate, ref, seg = manda_vec(v, nv, dif, f0, a2, sale, lx, ly, lz, parte, False, 1.0, False)
            pesa = np.where((lz > 0.0) & (seg > 0.0), (mate + ref) / np.maximum(seg, 1e-30), 0.0)
            err = abs(float(np.mean(pesa)) - bien) / bien * 100.0
            assert err < 0.5
            out[piso] = (parte, err, float(np.var(pesa)))
        razon = out[0.12][2] / max(out[0.02][2], 1e-18)
        print(f"  {nombre:16s}: parte {out[0.12][0]:.3f}->{out[0.02][0]:.3f} | horno err={out[0.02][1]:.4f}% | var {razon:.2f}x")
        if dif >= 0.4:
            assert out[0.02][2] < 0.85 * out[0.12][2]


def prueba_g2(ga):
    print("\n[3] Sombra correlacionada en altura de Smith (Heitz, JCGT 2014, ec. 99)")
    ks = np.arange(16384, dtype=np.uint32)
    rx, ry = ga.par_entero(np.uint64(13), ks, 2)
    ux = rx.astype(np.float64) * 2.3283064365386963e-10
    uy = ry.astype(np.float64) * 2.3283064365386963e-10

    for nv, asp in [(0.05, 0.85), (0.15, 0.85), (0.30, 0.85), (0.60, 0.85), (0.15, 0.60), (0.15, 1.00)]:
        v = (math.sqrt(1.0 - nv * nv), 0.0, nv)
        alfa = asp * asp
        a2 = alfa * alfa
        sale = float(smith(nv, a2))
        cota = float(cota_acotada(nv, a2))
        g2_a = float(smith_g2_correlada(nv, 0.4, a2))
        g2_b = float(smith_g2_correlada(0.4, nv, a2))
        assert abs(g2_a - g2_b) < 1e-12
        assert float(smith(nv, a2) * smith(0.4, a2)) <= g2_a <= 1.0
        e_sep = energia_horno_exacta(nv, asp, 0.0, 1.0, False)
        e_cor = energia_horno_exacta(nv, asp, 0.0, 1.0, True)
        assert e_sep < e_cor <= 1.0
        errs = []
        for ac in (False, True):
            hx, hy, hz = cara_vista_vec(v, alfa, ux, uy, acotado=ac)
            vh = v[0] * hx + v[1] * hy + v[2] * hz
            lx, ly, lz = 2.0 * vh * hx - v[0], 2.0 * vh * hy - v[1], 2.0 * vh * hz - v[2]
            _, ref, seg = manda_vec(v, nv, 0.0, 1.0, a2, sale, lx, ly, lz, 1.0, ac, cota, True)
            pesa = np.where((lz > 0.0) & (seg > 0.0), ref / np.maximum(seg, 1e-30), 0.0)
            assert float(np.max(pesa)) <= 1.0 + 1e-6
            errs.append(abs(float(np.mean(pesa)) - e_cor) / e_cor * 100.0)
            assert errs[-1] < 0.5
        gan = (e_cor / e_sep - 1.0) * 100.0
        print(f"  nv={nv:.2f} r={asp:.2f}: E_sep={e_sep:.4f} -> E_cor={e_cor:.4f} ({gan:+6.2f}%) | horno err std={errs[0]:.4f}% acot={errs[1]:.4f}%")


def prueba_paridad_f32():
    print("\n[4] Paridad CPU (f64) vs GPU (f32, con cross(n,h) de camino.inc)")
    rng = np.random.default_rng(7)
    n = 10000
    r = rng.uniform(0.045, 1.0, n)
    nv = rng.uniform(0.02, 1.0, n)
    nl = rng.uniform(0.02, 1.0, n)
    phi = rng.uniform(0.0, 2.0 * PI, n)
    a2_64 = r ** 4
    a2_32 = (r.astype(np.float32) ** 4)
    nv_32, nl_32 = nv.astype(np.float32), nl.astype(np.float32)

    c64 = cota_acotada(nv, a2_64)
    c32 = cota_acotada(nv_32, a2_32).astype(np.float64)
    g64 = smith_g2_correlada(nv, nl, a2_64)
    g32 = smith_g2_correlada(nv_32, nl_32, a2_32).astype(np.float64)

    # NDF: CPU usa 1+(a2-1)*nh^2, GPU usa a2+(1-a2)*|cross(n,h)|^2
    vx, vz = np.sqrt(1.0 - nv * nv), nv
    lx, ly, lz = np.sqrt(1.0 - nl * nl) * np.cos(phi), np.sqrt(1.0 - nl * nl) * np.sin(phi), nl
    hx, hy, hz = vx + lx, ly, vz + lz
    hl = np.sqrt(hx * hx + hy * hy + hz * hz)
    hx, hy, hz = hx / hl, hy / hl, hz / hl
    d64 = 1.0 + (a2_64 - 1.0) * hz * hz
    ndf64 = a2_64 / (d64 * d64)
    hx32, hy32, hz32 = hx.astype(np.float32), hy.astype(np.float32), hz.astype(np.float32)
    sen2_32 = np.clip(hx32 * hx32 + hy32 * hy32, np.float32(0.0), np.float32(1.0))
    d32 = a2_32 + (np.float32(1.0) - a2_32) * sen2_32
    ndf32 = (a2_32 / (d32 * d32)).astype(np.float64)

    err_cota = float(np.max(np.abs(c64 - c32) / c64))
    err_g2 = float(np.max(np.abs(g64 - g32) / g64))
    err_ndf = float(np.max(np.abs(ndf64 - ndf32) / ndf64))
    print(f"  max err rel f64 vs f32: cota={err_cota:.2e}, g2={err_g2:.2e}, ndf={err_ndf:.2e} (< 1e-4)")
    assert err_cota < 1e-5 and err_g2 < 1e-5 and err_ndf < 1e-4


def prueba_azul(ga):
    print("\n[5] Tabla de ruido azul: paridad CPU/GPU, diádicas, espectro y anti-parpadeo")
    blood = (RAIZ / "pantalla" / "azul.blood").read_text(encoding="utf8")
    filas = re.findall(r'"([0-9a-f]{1024})"', blood)
    assert len(filas) == 64
    raw = b"".join(bytes.fromhex(f) for f in filas)
    palabras_cpu = np.frombuffer(raw, dtype="<u4")
    inc = (RAIZ / "tarjeta" / "gpu" / "azul.inc").read_text(encoding="utf8")
    palabras_gpu = np.array([int(x, 16) for x in re.findall(r"0x([0-9a-f]{8})u", inc)], dtype=np.uint32)
    assert len(palabras_cpu) == 8192 and np.array_equal(palabras_cpu, palabras_gpu)
    print(f"  paridad pantalla/azul.blood == tarjeta/gpu/azul.inc: exacta ({len(palabras_cpu)} u32 = {len(raw)//1024} KB)")

    tabla = np.frombuffer(raw, dtype=np.uint8).reshape(64, 64, 8)
    ys, xs = np.meshgrid(np.arange(64, dtype=np.uint64), np.arange(64, dtype=np.uint64), indexing="ij")
    with np.errstate(over="ignore"):
        h = ga.revolver_u64((ys * np.uint64(64) + xs) * np.uint64(0x9e3779b97f4a7c15))

    # Estratificación diádica (0, m, 2)-net en los 8 pares
    for px, py in [(0, 0), (13, 27), (63, 41)]:
        hp = h[py, px]
        for cual in range(8):
            cl = np.uint32(tabla[py, px, cual])
            for n, veces in [(16, 4), (64, 6), (256, 8)]:
                for grupo in range(2):
                    ks = (grupo * n + np.arange(n, dtype=np.uint32)) ^ cl
                    bx, by = ga.par_entero(hp, ks, cual)
                    ux = bx.astype(np.float64) * 2.3283064365386963e-10
                    uy = by.astype(np.float64) * 2.3283064365386963e-10
                    assert np.all((ux >= 0.0) & (ux < 1.0) & (uy >= 0.0) & (uy < 1.0))
                    for a in range(veces + 1):
                        cols = 1 << a
                        fils = n // cols
                        celdas = (uy * fils).astype(np.int64) * cols + (ux * cols).astype(np.int64)
                        assert len(np.unique(celdas)) == n
    print("  celdas diádicas (0, m, 2)-net en 8 pares x {16, 64, 256} x 2 grupos: 100% exactas")

    # Independencia entre ejes y entre pares RUMBO (6) y CUAL (7)
    ks64 = np.arange(64, dtype=np.uint32)
    rx6, ry6 = ga.par_entero(h.ravel()[:, None], ks64[None, :] ^ tabla[:, :, 6].ravel().astype(np.uint32)[:, None], 6)
    rx7, _ = ga.par_entero(h.ravel()[:, None], ks64[None, :] ^ tabla[:, :, 7].ravel().astype(np.uint32)[:, None], 7)
    u6x = rx6.astype(np.float64) * 2.3283064365386963e-10 - 0.5
    u6y = ry6.astype(np.float64) * 2.3283064365386963e-10 - 0.5
    u7x = rx7.astype(np.float64) * 2.3283064365386963e-10 - 0.5
    corr_ejes = abs(float(np.mean(u6x * u6y) * 12.0))
    corr_pares = abs(float(np.mean(u6x * u7x) * 12.0))
    print(f"  correlación: ejes={corr_ejes:.4f}, RUMBO vs CUAL={corr_pares:.4f} (< 0.02)")
    assert corr_ejes < 0.02 and corr_pares < 0.02

    # Ganancia filtrada en 64 integrandos no vistos + demostración de fallo de Cranley-Patterson
    eval_funcs = ga.crear_integrandos(np.random.default_rng(12345), 64)
    rng_cp = np.random.default_rng(54321)
    cp_off_x = rng_cp.random((64, 64, 1))
    cp_off_y = rng_cp.random((64, 64, 1))
    for spp in (1, 4, 16, 64, 128, 256):
        ks = np.arange(spp, dtype=np.uint32)
        bx, by = ga.par_entero(h.ravel()[:, None], ks[None, :], 6)
        rx, ry = ga.par_entero(h.ravel()[:, None], ks[None, :] ^ tabla[:, :, 6].ravel().astype(np.uint32)[:, None], 6)
        ubx = ((bx >> np.uint32(8)).astype(np.float64) * 5.9604644775390625e-8).reshape(64, 64, spp)
        uby = ((by >> np.uint32(8)).astype(np.float64) * 5.9604644775390625e-8).reshape(64, 64, spp)
        urx = ((rx >> np.uint32(8)).astype(np.float64) * 5.9604644775390625e-8).reshape(64, 64, spp)
        ury = ((ry >> np.uint32(8)).astype(np.float64) * 5.9604644775390625e-8).reshape(64, 64, spp)
        ab, ar, rb, rr, rcp = [], [], [], [], []
        for fn in eval_funcs:
            vb = fn(ubx, uby).mean(axis=-1)
            vr = fn(urx, ury).mean(axis=-1)
            eb, er = vb - vb.mean(), vr - vr.mean()
            rb.append(np.mean(eb * eb))
            rr.append(np.mean(er * er))
            ab.append(np.mean(ga.filtro_atrous(eb, 3) ** 2))
            ar.append(np.mean(ga.filtro_atrous(er, 3) ** 2))
            if spp == 64:
                vcp = fn((ubx + cp_off_x) % 1.0, (uby + cp_off_y) % 1.0).mean(axis=-1)
                ecp = vcp - vcp.mean()
                rcp.append(np.mean(ecp * ecp))
        g_at = (1.0 - math.sqrt(float(np.mean(ar))) / math.sqrt(float(np.mean(ab)))) * 100.0
        g_raw = (1.0 - math.sqrt(float(np.mean(rr))) / math.sqrt(float(np.mean(rb)))) * 100.0
        extra = ""
        if spp == 64:
            cp_loss = (math.sqrt(float(np.mean(rcp))) / math.sqrt(float(np.mean(rb))) - 1.0) * 100.0
            extra = f" | Cranley-Patterson empeora crudo {cp_loss:+.1f}%"
            assert cp_loss > 15.0
        print(f"  spp={spp:3d} (par 6): à-trous {g_at:+5.1f}% | crudo {g_raw:+5.2f}%{extra}")
        if spp in (1, 4, 16, 64):
            assert g_at > 4.0
        if spp == 256:
            assert abs(g_at) < 1e-4 and abs(g_raw) < 1e-4


def lugar_azul(ga, x, y, semilla=0):
    """Lo mismo que `lugar_azul` de pantalla/muestreo.blood: devuelve la celda (columna, fila)."""
    x, y = np.asarray(x, np.uint64), np.asarray(y, np.uint64)
    sies = np.uint64(63)
    with np.errstate(over="ignore"):
        bloque = ((x >> np.uint64(6)) | ((y >> np.uint64(6)) << np.uint64(32))) * np.uint64(0x9E3779B97F4A7C15)
        q = ga.revolver_u64(bloque ^ (np.uint64(semilla) * np.uint64(0xD1342543DE82EF95)))
    return ((x + (q & sies)) & sies).astype(int), ((y + ((q >> np.uint64(6)) & sies)) & sies).astype(int)


def lugar_azul_wgsl(x, y, semilla):
    """Las cuentas de camino.inc con pares de 32 bits, una por una."""
    M = 0xFFFFFFFF
    def por64(a, b):
        p = a[0] * b[0]
        return p & M, ((p >> 32) + a[0] * b[1] + a[1] * b[0]) & M
    def corre(a, n):
        return ((a[0] >> n) | (a[1] << (32 - n))) & M, a[1] >> n
    xor = lambda a, b: (a[0] ^ b[0], a[1] ^ b[1])
    aj = (semilla * 0xD1342543DE82EF95) & (2**64 - 1)
    v = xor(por64((x >> 6, y >> 6), (0x7F4A7C15, 0x9E3779B9)), (aj & M, aj >> 32))
    h = por64(xor(v, corre(v, 30)), (0x1CE4E5B9, 0xBF58476D))
    h = por64(xor(h, corre(h, 27)), (0x133111EB, 0x94D049BB))
    c = xor(h, corre(h, 31))[0]
    return (x + (c & 63)) & 63, (y + ((c >> 6) & 63)) & 63


def prueba_sin_repetir(ga):
    print("\n[5b] La tabla azul no se repite entre bloques ni entre cuadros")
    camino = (RAIZ / "tarjeta" / "gpu" / "camino.inc").read_text(encoding="utf8")
    for t in ("revolver(por64(vec2u(x >> 6u, fila >> 6u), vec2u(0x7f4a7c15u, 0x9e3779b9u)) ^ del_cuadro).x",
              "((fila + ((corre_azul >> 6u) & 63u)) & 63u) * 64u + ((x + (corre_azul & 63u)) & 63u)"):
        assert t in camino
    rng = np.random.default_rng(3)
    otra = int(np.float64(0.5).view(np.uint64))
    for x, y in rng.integers(0, 4096, (400, 2)):
        for s in (0, otra):
            a, b = lugar_azul(ga, x, y, s)
            assert (int(a), int(b)) == lugar_azul_wgsl(int(x), int(y), s)
    blood = (RAIZ / "pantalla" / "azul.blood").read_text(encoding="utf8")
    tabla = np.frombuffer(b"".join(bytes.fromhex(f) for f in re.findall(r'"([0-9a-f]{1024})"', blood)), np.uint8).reshape(64, 64, 8)
    ys, xs = np.mgrid[0:192, 0:192]
    def cuadro(cx, cy, spp, azul=True):
        with np.errstate(over="ignore"):
            h = ga.revolver_u64((cy.astype(np.uint64) * np.uint64(64) + cx.astype(np.uint64)) * np.uint64(0x9E3779B97F4A7C15))
        ks = np.arange(spp, dtype=np.uint32)[None, :] ^ (tabla[cy, cx, 6].ravel().astype(np.uint32)[:, None] if azul else np.uint32(0))
        u, v = ga.par_entero(h.ravel()[:, None], ks, 6)
        return u * 2.0**-32, v * 2.0**-32
    funcs = ga.crear_integrandos(np.random.default_rng(77), 24)
    for spp in (1, 16):
        dos = [cuadro(*lugar_azul(ga, xs, ys, s), spp) for s in (0, otra)]
        quieto, base = cuadro(xs & 63, ys & 63, spp), cuadro(*lugar_azul(ga, xs, ys, 0), spp, False)
        veces, saltos, filtrado = [], [], [[], [], []]
        for f in funcs:
            e = [f(*d).mean(axis=1).astype(float).reshape(192, 192) for d in (*dos, quieto, base)]
            e = [i - i.mean() for i in e]
            veces.append((e[0] * np.roll(e[0], 64, 1)).mean() / (e[0] ** 2).mean())
            saltos.append((e[0] * e[1]).mean() / (e[0] ** 2).mean())
            for k, i in enumerate((e[0], e[2], e[3])):
                filtrado[k].append((ga.filtro_atrous(i, 3) ** 2).mean())
        nuevo, mosaico, sin = (math.sqrt(np.mean(k)) for k in filtrado)
        print(f"  spp={spp:2d}: parecido a 64 puntos {np.mean(veces):+.3f}, entre cuadros {np.mean(saltos):+.3f} (antes 1.000) | filtrado: sin azul {sin:.5f}, mosaico {mosaico:.5f}, corrido {nuevo:.5f}")
        assert abs(np.mean(veces)) < 0.05 and abs(np.mean(saltos)) < 0.05
        assert nuevo < 1.05 * mosaico and nuevo < 0.95 * sin


def prueba_referencia_2048(ga):
    print("\n[6] Error contra referencia independiente de 2048 muestras (16 y 64 muestras, 64x64)")
    blood = (RAIZ / "pantalla" / "azul.blood").read_text(encoding="utf8")
    raw = b"".join(bytes.fromhex(f) for f in re.findall(r'"([0-9a-f]{1024})"', blood))
    tabla = np.frombuffer(raw, dtype=np.uint8).reshape(64, 64, 8)
    ys, xs = np.meshgrid(np.arange(64, dtype=np.uint64), np.arange(64, dtype=np.uint64), indexing="ij")
    with np.errstate(over="ignore"):
        h = ga.revolver_u64((ys * np.uint64(64) + xs) * np.uint64(0x9e3779b97f4a7c15))
        h_ref = ga.revolver_u64(((ys * np.uint64(64) + xs) * np.uint64(0x9e3779b97f4a7c15)) ^ np.uint64(0x873126b9))

    def evaluar(h_in, spp, nv, asp, dif, metal, acotado, piso, azul):
        v = (math.sqrt(1.0 - nv * nv), 0.0, nv)
        alfa = asp * asp
        a2 = alfa * alfa
        f0 = 1.0 if metal > 0.5 else 0.04
        sale = float(smith(nv, a2))
        cota = float(cota_acotada(nv, a2)) if acotado else 1.0
        lado = 1.0 - min(nv, 1.0)
        borde = f0 + (1.0 - f0) * (lado ** 5 * (1.0 - asp * 0.7))
        parte = 1.0 if dif <= 0.0001 else max(piso, min(0.9, borde / (borde + dif)))
        ks = np.arange(spp, dtype=np.uint32)[None, :]
        k6 = ks ^ tabla[:, :, 6].ravel().astype(np.uint32)[:, None] if azul else ks
        k7 = ks ^ tabla[:, :, 7].ravel().astype(np.uint32)[:, None] if azul else ks
        rx, ry = ga.par_entero(h_in.ravel()[:, None], k6, 6)
        _, ty = ga.par_entero(h_in.ravel()[:, None], k7, 7)
        ux = rx.astype(np.float64) * 2.3283064365386963e-10
        uy = ry.astype(np.float64) * 2.3283064365386963e-10
        ut = ty.astype(np.float64) * 2.3283064365386963e-10
        hx, hy, hz = cara_vista_vec(v, alfa, ux, uy, acotado=acotado)
        vh = v[0] * hx + v[1] * hy + v[2] * hz
        sx, sy, sz = 2.0 * vh * hx - v[0], 2.0 * vh * hy - v[1], 2.0 * vh * hz - v[2]
        rr = np.sqrt(ux)
        gg = 2.0 * PI * uy
        dx, dy, dz = rr * np.cos(gg), rr * np.sin(gg), np.sqrt(np.maximum(1.0 - ux, 0.0))
        es_ref = ut < parte
        lx, ly, lz = np.where(es_ref, sx, dx), np.where(es_ref, sy, dy), np.where(es_ref, sz, dz)
        mate, ref, seg = manda_vec(v, nv, dif, f0, a2, sale, lx, ly, lz, parte, acotado, cota, False)
        cielo = 0.6 + 0.8 * np.maximum(lz, 0.0) + 0.7 * (lx > 0.15)
        est = np.where((lz > 0.0) & (seg > 0.0), cielo * (mate + ref) / np.maximum(seg, 1e-30), 0.0)
        return est.mean(axis=-1).reshape(64, 64)

    for nombre, nv, asp, dif, metal in [
        ("metal áspero r=0.85", 0.7, 0.85, 0.0, 1.0),
        ("mate claro r=0.85", 0.8, 0.85, 0.8, 0.0),
    ]:
        ref_img = evaluar(h_ref, 2048, nv, asp, dif, metal, False, 0.12, False)
        ref_val = float(np.mean(ref_img))
        for spp in (16, 64):
            base = evaluar(h, spp, nv, asp, dif, metal, False, 0.12, False)
            juntos = evaluar(h, spp, nv, asp, dif, metal, True, 0.02, True)
            rmse_b = math.sqrt(float(np.mean((base - ref_val) ** 2)))
            rmse_j = math.sqrt(float(np.mean((juntos - ref_val) ** 2)))
            f_b = math.sqrt(float(np.mean(ga.filtro_atrous(base - ref_val, 3) ** 2)))
            f_j = math.sqrt(float(np.mean(ga.filtro_atrous(juntos - ref_val, 3) ** 2)))
            sesgo = abs(float(np.mean(juntos)) - ref_val) / ref_val * 100.0
            eq_crudo = (1.0 - (rmse_j / rmse_b) ** 2) * 100.0
            eq_at = (1.0 - (f_j / f_b) ** 2) * 100.0
            print(
                f"  {nombre:20s} {spp:2d}spp: crudo {rmse_b:.5f}->{rmse_j:.5f} (RMSE {(1-rmse_j/rmse_b)*100:+5.1f}%, t_eq {eq_crudo:+5.1f}%) "
                f"| à-trous {f_b:.5f}->{f_j:.5f} (t_eq {eq_at:+5.1f}%) | sesgo={sesgo:.3f}%"
            )
            assert sesgo < 0.5
            assert rmse_j < 0.92 * rmse_b
            assert f_j < 0.90 * f_b


def prueba_guion(med):
    """El guion de medida contra un programa de mentira del que se sabe la respuesta."""
    import argparse
    # Error 1/sqrt(n): al mismo tiempo, uno que cuesta el doble y se equivoca la mitad gana 1 - 0.5 * sqrt(2).
    cuentas = [32, 64, 128, 256]
    curva = lambda k: [k / math.sqrt(n) for n in cuentas]
    assert abs(med.a_igual_tiempo(cuentas, (1.0, curva(1.0)), (2.0, curva(0.5))) - 100 * (1 - math.sqrt(0.5))) < 1e-9
    assert abs(med.a_igual_tiempo(cuentas, (1.0, curva(1.0)), (1.0, curva(1.0)))) < 1e-9
    assert abs(med.costo_por_muestra(cuentas, [500 + 3 * n for n in cuentas]) - 3.0) < 1e-9
    assert med.ms_de_trazar("trazar=9000 descanso=4000 x\ntrazar=3000 descanso=0") == 8.0

    plano = 0.2 + 0.6 * np.mgrid[0:96, 0:160][1][:, :, None] / 160.0 * np.ones(3)
    def de_mentira(binario, escena, carpeta, n, args, extra):
        carpeta = pathlib.Path(carpeta)
        carpeta.mkdir(exist_ok=True)
        ref = "FORMIR_REFERENCIA" in extra
        nivel, costo, brillo = 1.0, 1.0, 1.0
        if "FORMIR_REFLEJO" in extra:
            nivel, costo = 0.8, 1.1
        if "FORMIR_PISO" in extra:
            brillo = 1.02
        for k in range(args.cuadros):
            ruido = 0.0 if ref else np.random.default_rng([k, n, len(extra)]).normal(size=plano.shape)
            luz = (plano * brillo + 0.2 * nivel / math.sqrt(n) * ruido).astype("<f4")
            (carpeta / f"cuadro-{k:04d}.luz").write_bytes(np.array([160, 96], "<u4").tobytes() + luz.tobytes())
        return 50.0 + costo * n
    verdadero, med.correr = med.correr, de_mentira
    try:
        with tempfile.TemporaryDirectory() as td:
            args = argparse.Namespace(tamano="160x96", cuadros=2, cuentas=cuentas, referencia=4096, vueltas=2)
            r = med.medir("x", ["a:b"], {k: v for k, v in med.MODOS.items() if k in ("base", "acotado", "piso002")}, {}, args, pathlib.Path(td))
    finally:
        med.correr = verdadero
    justo = 100 * (1 - 0.8 * math.sqrt(1.1))
    assert abs(r["acotado"]["a:b"]["crudo_pct"] - justo) < 1.5, (r["acotado"], justo)
    assert abs(r["piso002"]["a:b"]["sesgo_pct"] - 2.0) < 0.01
    v = med.veredicto(r)
    assert v["acotado"] and not v["piso002"]


def prueba_estatica():
    print("\n[7] Auditoría estática (Blood, capas, WGSL->HLSL y guion de medida)")
    # Regla de construir.sh revisar
    paquetes = ("biblioteca", "corto", "modulos", "orden", "escena", "pantalla", "proyecto", "puente", "revisor", "tarjeta", "trazo")
    for p in RAIZ.rglob("*.blood"):
        rel = p.relative_to(RAIZ)
        if rel.parts[0] not in paquetes:
            continue
        for i, line in enumerate(p.read_text(encoding="utf8").splitlines(), 1):
            s = re.sub(r'"([^"\\]|\\.)*"', '""', line).split("//", 1)[0]
            assert not (
                re.search(r"(^|[^A-Za-z0-9_])(ui|visor)\s*\.", s)
                or (p.name == "package.blood" and re.search(r'"(ui|visor)"', line))
                or re.search(r"d3d12|direct3d\s*12", s, re.I)
            ), f"Violación revisar en {rel}:{i}: {line}"

    # Sin operadores binarios al inicio de línea ni capas del sistema fuera de entrada
    for d in ("pantalla", "tarjeta"):
        for p in (RAIZ / d).glob("*.blood"):
            txt = p.read_text(encoding="utf8")
            for i, line in enumerate(txt.splitlines(), 1):
                assert not re.match(r"^\s*(\||\+|&&|\|\|)", line), f"Operador al inicio en {p}:{i}"
            if not p.name.endswith("_tests.blood") and p.name not in ("pantalla.blood", "main.blood", "materia_modo.blood"):
                for tok in ("SystemEnv", "SystemStdio", "Env.var", "provide {"):
                    assert tok not in txt, f"Capa de sistema {tok} fuera de entrada en {p}"

    # Los ocho primeros pares son los que lleva la tabla azul: esos pasan todos por par_azul en camino.inc
    camino = (RAIZ / "tarjeta" / "gpu" / "camino.inc").read_text(encoding="utf8")
    assert not [l for l in camino.splitlines() if re.search(r"(?<!_)par\(h, \w+, (?:[0-7]u|toca_par(?: \+ [0-3]u)?)\)", l)]

    # WebGPU da ocho listas por programa si no se piden más: sin pedirlas, el programa de luz no abre ni apagado.
    rayos = (RAIZ / "tarjeta" / "gpu" / "rayos.inc").read_text(encoding="utf8").split("const PASOS")[0]
    listas = {m for t in (rayos, camino) for m in re.findall(r"@binding\((\d+)\) var<storage", t)}
    pide = "quiere.maxStorageBuffersPerShaderStage = lim.maxStorageBuffersPerShaderStage;" in (RAIZ / "tarjeta" / "gpu" / "tarjeta.c").read_text(encoding="utf8")
    assert len(listas) <= 8 or pide, f"{len(listas)} listas sin pedir el límite"

    # Traducción a_hlsl.py de los 4 programas de generar.sh
    with tempfile.TemporaryDirectory() as td:
        for args in [
            ["luz.hlsl", "rayos.inc:RAYOS", "vuelta.inc", "materia.inc", "camino.inc"],
            ["unidad.hlsl", "--rayquery", "rayos.inc:RAYOS", "vuelta.inc", "materia.inc", "camino.inc"],
            ["contraste.hlsl", "--contrastar", "rayos.inc:RAYOS"],
            ["materia.hlsl", "materia.inc", "../../materiales/gpu.c:PRUEBA"],
        ]:
            cmd = [sys.executable, "a_hlsl.py", str(pathlib.Path(td) / args[0]), *args[1:]]
            r = subprocess.run(cmd, cwd=RAIZ / "tarjeta" / "gpu", capture_output=True, text=True)
            assert r.returncode == 0, f"a_hlsl.py falló en {args[0]}: {r.stderr}"
        luz = (pathlib.Path(td) / "luz.hlsl").read_text(encoding="utf8")
        assert "StructuredBuffer<uint> azul : register(t9);" in luz
        assert "SRV(t9), StaticSampler(s4" in luz

    # Sintaxis de medir-muestreo.py y generar-azul.py
    for guion in ("generar-azul.py", "medir-muestreo.py"):
        ruta = RAIZ / "tarjeta" / guion
        if ruta.exists():
            ast.parse(ruta.read_text(encoding="utf8"), filename=str(ruta))
    spec_m = importlib.util.spec_from_file_location("medir_muestreo", RAIZ / "tarjeta" / "medir-muestreo.py")
    mod_m = importlib.util.module_from_spec(spec_m)
    spec_m.loader.exec_module(mod_m)
    prueba_guion(mod_m)
    print("  revisar, capas del sistema, par_azul, 4 shaders HLSL y sintaxis Python: OK")


def main():
    ga = cargar_generador()
    prueba_acotado(ga)
    prueba_potencia()
    prueba_piso(ga)
    prueba_g2(ga)
    prueba_paridad_f32()
    prueba_azul(ga)
    prueba_sin_repetir(ga)
    prueba_referencia_2048(ga)
    prueba_estatica()
    print("\nTodas las comprobaciones de muestreo pasaron.")


if __name__ == "__main__":
    main()
