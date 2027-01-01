"""Tamaños de búferes, bajadas y simulación aritmética a 1080p para el revelado en tarjeta.

Ejecutable sin compilar ni abrir la tarjeta:
    python tarjeta/cuentas_revelar.py
"""
import math
from pathlib import Path
import struct
import sys

MIB = 1024 * 1024
TOPE_RAM_NUEVA = 1_000_000_000


def f32(x):
    return struct.unpack("<f", struct.pack("<f", float(x)))[0]


def niveles_halo(w, h):
    niveles = []
    cw, ch = w, h
    while True:
        cw = max(cw // 2, 1)
        ch = max(ch // 2, 1)
        niveles.append((cw, ch))
        if len(niveles) >= 7 or cw <= 8 or ch <= 8:
            break
    return niveles


def cuenta_memoria_1080p(w=1920, h=1080, piezas=16384):
    px = w * h
    niv = niveles_halo(w, h)
    halo_floats = sum(nw * nh * 3 for nw, nh in niv)
    halo_bytes = halo_floats * 4
    halo_niv0_bytes = niv[0][0] * niv[0][1] * 3 * 4
    rgba8 = px * 4
    rgb_f32 = px * 12
    suma_f32 = px * 52

    # --- Camino A: foto_en_tarjeta (limpiar = 0) ---
    # Antes: L.suma (102.83 MiB) + G.baja (102.83 MiB) en GPU/lectura;
    # en RAM: suma (102.83) + limpiar a/guia/out (31.64+79.10+23.73) + derramar base/niv/junta + bytes (7.91).
    limpiar_cpu_ram = px * (16 + 40 + 12)  # a + guia + out
    derramar_cpu_ram = rgb_f32 + halo_bytes + halo_niv0_bytes  # base + niveles + junta pico
    # Los temporales de limpiar se liberan antes de derramar. La tabla y el RGBA
    # se crean al acabar el halo. Solo contamos datos de imagen, no el codificador,
    # las capacidades sobrantes de los vectores ni las páginas del controlador.
    color_cpu = rgb_f32 + 16384 + rgba8
    halo_cpu = rgb_f32 + derramar_cpu_ram
    foto_antes = dict(
        bajada_bytes=suma_f32,
        gpu_frame_bytes=suma_f32 + suma_f32,
        ram_sin_halo=suma_f32 + max(limpiar_cpu_ram, color_cpu),
        ram_con_halo=suma_f32 + max(limpiar_cpu_ram, halo_cpu, color_cpu),
    )
    foto_despues = dict(
        bajada_bytes=rgba8,
        gpu_frame_sin_halo=suma_f32 + rgba8 + 16 + rgba8,
        gpu_frame_con_halo=suma_f32 + rgba8 + halo_bytes + rgba8,
        ram_1_lugar=rgba8,
        ram_2_lugares=2 * rgba8,
    )

    # --- Camino B: video_en_tarjeta (limpiar > 0, muestras >= 2, directo) ---
    poses = 2 * (13 + 12 * piezas) * 4
    trabajo = 240 * px + 8 * h
    v_rgb = 16 * px
    subida = poses // 2 + 256
    video_antes = dict(
        bajada_bytes=rgb_f32,
        gpu_base_bytes=poses + trabajo + v_rgb + rgb_f32 + subida + 256,
        ram_sin_halo=color_cpu,
        ram_con_halo=max(color_cpu, halo_cpu),
    )
    # En video se reutiliza V.trabajo (474.62 MiB) para la pirámide de derrame (7.91 MiB): 0 B de VRAM extra de halo.
    # Los primeros dos bloques de 25 flotantes guardan centro y vecina.
    assert trabajo - 2 * 25 * px * 4 >= halo_bytes
    video_despues = dict(
        bajada_bytes=rgba8,
        bajada_con_capa_resplandor=rgba8 + halo_niv0_bytes,
        gpu_base_bytes=poses + trabajo + v_rgb + rgba8 + rgba8 + subida + 256,
        ram_1_lugar=rgba8,
        ram_2_lugares=2 * rgba8,
    )

    # Verificaciones exactas del presupuesto
    assert rgba8 == 8_294_400
    assert suma_f32 == 107_827_200
    assert rgb_f32 == 24_883_200
    assert halo_bytes == 8_292_240
    assert halo_niv0_bytes == 6_220_800
    assert foto_antes["ram_sin_halo"] == foto_antes["ram_con_halo"] == 120 * px
    assert video_antes["ram_con_halo"] == 2 * rgb_f32 + halo_bytes + halo_niv0_bytes
    # Con capas y dos lugares el guardado sí añade RAM. Cada plaza puede
    # contener el principal y las 15 capas de la unión. No incluye los canales lineales.
    plazas = 2 * 16 * rgba8
    assert plazas == 265_420_800 and plazas + 3 * rgba8 < TOPE_RAM_NUEVA
    print(f"Dos lugares con todas las capas: {plazas:,} B de imágenes sin codificar")
    # Caso directo sin capas.
    delta_ram_foto = foto_despues["ram_2_lugares"] - foto_antes["ram_sin_halo"]
    delta_ram_video = video_despues["ram_2_lugares"] - video_antes["ram_sin_halo"]
    delta_gpu_foto = foto_despues["gpu_frame_con_halo"] - foto_antes["gpu_frame_bytes"]
    delta_gpu_video = video_despues["gpu_base_bytes"] - video_antes["gpu_base_bytes"]
    assert delta_ram_foto < 0 and delta_ram_foto <= TOPE_RAM_NUEVA
    assert delta_ram_video < 0 and delta_ram_video <= TOPE_RAM_NUEVA
    assert delta_gpu_foto < 0 and delta_gpu_video < 0
    assert video_despues["gpu_base_bytes"] + 2 * MIB < 1_000_000_000

    print("=== Búferes de imagen a 1920x1080, sin PNG ni sobrecostes del sistema ===")
    print(f"Pirámide derrame ({len(niv)} niveles): {halo_bytes:,} B ({halo_bytes/MIB:.2f} MiB), nivel 0: {halo_niv0_bytes:,} B ({halo_niv0_bytes/MIB:.2f} MiB)")
    print(f"Bajada RGBA8: {rgba8:,} B ({rgba8/MIB:.2f} MiB) vs suma {suma_f32:,} B ({suma_f32/MIB:.2f} MiB, {suma_f32/rgba8:.1f}x) vs RGB lineal {rgb_f32:,} B ({rgb_f32/MIB:.2f} MiB, {rgb_f32/rgba8:.1f}x)")
    print(f"Bajada RGBA8 + capa resplandor: {video_despues['bajada_con_capa_resplandor']:,} B ({video_despues['bajada_con_capa_resplandor']/MIB:.2f} MiB)")
    print(f"Foto (limpiar=0): GPU antes {foto_antes['gpu_frame_bytes']/MIB:.2f} MiB -> después {foto_despues['gpu_frame_sin_halo']/MIB:.2f}/{foto_despues['gpu_frame_con_halo']/MIB:.2f} MiB (ahorro {-delta_gpu_foto/MIB:.2f} MiB)")
    print(f"Foto (limpiar=0): RAM antes {foto_antes['ram_sin_halo']/MIB:.2f}/{foto_antes['ram_con_halo']/MIB:.2f} MiB -> después 2 lugares {foto_despues['ram_2_lugares']/MIB:.2f} MiB (delta {delta_ram_foto/MIB:+.2f} MiB)")
    print(f"Vídeo (limpiar>0): GPU base antes {video_antes['gpu_base_bytes']/MIB:.2f} MiB -> después {video_despues['gpu_base_bytes']/MIB:.2f} MiB (delta {delta_gpu_video/MIB:+.2f} MiB)")
    print(f"Vídeo (limpiar>0): RAM antes {video_antes['ram_sin_halo']/MIB:.2f}/{video_antes['ram_con_halo']/MIB:.2f} MiB -> después 2 lugares {video_despues['ram_2_lugares']/MIB:.2f} MiB (delta {delta_ram_video/MIB:+.2f} MiB)")


def verificar_precision():
    def clamp(x, a, b):
        return a if x < a else (b if x > b else x)

    def escalar(a, b, x):
        t = clamp((x - a) / (b - a), 0.0, 1.0)
        return t * t * (3.0 - 2.0 * t)

    def brillo(c):
        return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]

    def revolver64(x):
        m = (1 << 64) - 1
        h = x & m
        h = ((h ^ (h >> 30)) * 0xbf58476d1ce4e5b9) & m
        h = ((h ^ (h >> 27)) * 0x94d049bb133111eb) & m
        return (h ^ (h >> 31)) & m

    def por32(a, b):
        a &= 0xffffffff
        b &= 0xffffffff
        al, ah = a & 0xffff, a >> 16
        bl, bh = b & 0xffff, b >> 16
        m = (ah * bl + ((al * bl) >> 16)) & 0xffffffff
        n = (al * bh + (m & 0xffff)) & 0xffffffff
        return ((a * b) & 0xffffffff, (ah * bh + (m >> 16) + (n >> 16)) & 0xffffffff)

    def por64(a, b):
        px, py = por32(a[0], b[0])
        return (px, (py + a[0] * b[1] + a[1] * b[0]) & 0xffffffff)

    def corre(a, n):
        return (((a[0] >> n) | (a[1] << (32 - n))) & 0xffffffff, a[1] >> n)

    def suma64(a, b):
        lo = (a[0] + b[0]) & 0xffffffff
        return (lo, (a[1] + b[1] + (1 if lo < a[0] else 0)) & 0xffffffff)

    def revolver32(x):
        c = corre(x, 30)
        h = por64((x[0] ^ c[0], x[1] ^ c[1]), (0x1ce4e5b9, 0xbf58476d))
        c = corre(h, 27)
        h = por64((h[0] ^ c[0], h[1] ^ c[1]), (0x133111eb, 0x94d049bb))
        c = corre(h, 31)
        return (h[0] ^ c[0], h[1] ^ c[1])

    def a_byte_cpu(v):
        s = 12.92 * v if v <= 0.0031308 else 1.055 * (v ** (1.0 / 2.4)) - 0.055
        return int(s * 255.0 + 0.5)

    tabla = [a_byte_cpu(i / 16383.0) for i in range(16384)]

    def a_byte_gpu(e):
        c = f32(clamp(f32(e), 0.0, 1.0))
        v = f32(math.floor(f32(c * f32(16383.0) + f32(0.5))) / f32(16383.0))
        s = f32(f32(12.92) * v) if v <= f32(0.0031308) else f32(f32(1.055) * f32(v ** f32(1.0 / 2.4)) - f32(0.055))
        return int(clamp(math.floor(f32(s * f32(255.0) + f32(0.5))), 0.0, 255.0))

    max_tab = max(abs(tabla[i] - a_byte_gpu(i / 16383.0)) for i in range(16384))
    assert max_tab <= 1

    # Un canal HDR borraba el gris medio al saturar, y x^4 desbordaba f32.
    l = f32(brillo([1e11, 0.18, 0.1]))
    assert f32(l + f32(f32(0.18) - l)) == 0 and 1e11**4 > 3.403e38
    for x in (0.1, 0.18, 1.0, 1e8, 1e11):
        pivote = 0.18**4 * (0.82 / 0.18)
        cpu = x**4 / (x**4 + pivote)
        gpu = f32(1 / (1 + f32(pivote) * f32(x**-4))) if x > 1 else f32(f32(x**4) / f32(x**4 + pivote))
        assert abs(a_byte_cpu(cpu) - a_byte_gpu(gpu)) <= 1

    # SplitMix64, película y grano en una muestra sintética, sin ejecutar la tarjeta.
    sem = 0x3fd999999999999a
    sem_mul = (sem * 0x9e3779b97f4a7c15) & ((1 << 64) - 1)
    max_canal = 0
    for idx in range(512):
        h64 = revolver64(idx ^ sem_mul)
        h32 = revolver32((idx ^ (sem_mul & 0xffffffff), (sem_mul >> 32) & 0xffffffff))
        assert h64 == (h32[0] | (h32[1] << 32))
        c = ((idx % 32) / 16.0, ((idx // 32) % 16) / 12.0, 0.3 + (idx % 7) * 0.5)
        cont = 1.35
        piv = (0.18 ** cont) * (0.82 / 0.18)
        v64 = [0.0 if x <= 0 else (x ** cont) / (x ** cont + piv) for x in c]
        v32 = [0.0 if f32(x) <= 0 else f32(f32(f32(x) ** f32(cont)) / f32(f32(f32(x) ** f32(cont)) + f32(piv))) for x in c]
        a64 = [h64]
        a32 = [h32]

        def va64():
            a64[0] = (a64[0] + 0x9e3779b97f4a7c15) & ((1 << 64) - 1)
            return (revolver64(a64[0]) >> 11) * 1.1102230246251565e-16

        def va32():
            a32[0] = suma64(a32[0], (0x7f4a7c15, 0x9e3779b9))
            return f32(f32(revolver32(a32[0])[1] >> 8) * f32(5.9604644775390625e-8))

        g64 = brillo(v64)
        p64 = (va64() + va64() + va64() - 1.5) * 0.3 * 0.35 * math.sqrt(max(g64 * (1.0 - g64), 0.0))
        g32 = f32(f32(0.2126) * v32[0] + f32(0.7152) * v32[1] + f32(0.0722) * v32[2])
        p32 = f32(f32(va32() + va32() + va32() - f32(1.5)) * f32(0.3) * f32(0.35) * f32(math.sqrt(max(f32(g32 * (1.0 - g32)), 0.0))))
        for k in range(3):
            b64 = tabla[int(clamp(v64[k] + p64 * math.sqrt(max(v64[k], 0.0)) + (va64() - 0.5) * 0.0006 * math.sqrt(max(v64[k], 0.0)), 0.0, 1.0) * 16383.0 + 0.5)]
            b32 = a_byte_gpu(f32(v32[k] + f32(p32 * f32(math.sqrt(max(v32[k], 0.0)))) + f32(f32(va32() - f32(0.5)) * f32(0.0006) * f32(math.sqrt(max(v32[k], 0.0))))))
            max_canal = max(max_canal, abs(b64 - b32))
    assert max_canal <= 1
    print(f"Precisión sRGB tabla={max_tab}/255, película y grano simulados={max_canal}/255 (tope 1/255)")


def verificar_hlsl():
    import os
    sys.dont_write_bytecode = True
    gpu_dir = Path(__file__).resolve().parent / "gpu"
    sys.path.insert(0, str(gpu_dir))
    import a_hlsl
    antes = os.getcwd()
    try:
        os.chdir(gpu_dir)
        hlsl = a_hlsl.traduce(a_hlsl.texto("revelar_gpu.inc"))
    finally:
        os.chdir(antes)
    for malo in ("vec2u(", "vec3f(", "f32(", "u32(", "bitcast<", "select(", "@group", "@compute"):
        assert malo not in hlsl, f"Token WGSL sin traducir en HLSL: {malo}"
    assert "void revelar_imagen(uint3 id : SV_DispatchThreadID)" in hlsl
    assert hlsl.count(f"[RootSignature({a_hlsl.FIRMA})]") == 1
    for registro in ("t0", "u6", "u7", "b8"):
        assert hlsl.count(f"register({registro})") == 1
    assert hlsl.count("halo_en(aj.src_off, aj.src_w, aj.src_h, u, v)") == 2
    assert "halo_en(0u," not in hlsl
    print("Traducción WGSL -> HLSL de revelar_gpu.inc comprobada")


if __name__ == "__main__":
    cuenta_memoria_1080p()
    verificar_precision()
    verificar_hlsl()
