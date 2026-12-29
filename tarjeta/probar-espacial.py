"""Prueba pequeña con wgpu-py. Admite un video.inc anterior como referencia."""
from pathlib import Path
from random import Random
import struct
import sys

import wgpu


W, H = 17, 35
N = W * H
B = 25 * N
POSE = [0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 1, 0, 1,
        1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0]


def guia(k):
    azar = Random(k)
    datos = []
    for i in range(N):
        a = [azar.uniform(0.4, 0.6) for _ in range(3)]
        b = a if i % 11 == 0 else [azar.uniform(0.4, 0.6) for _ in range(3)]
        if i == 66:
            a = [20, 22, 25]  # pico y reparto
        datos.extend([8 * (x + y) for x, y in zip(a, b)] +
                     [16, 16, 16, 0, 0, -16, 16, 0, 16, 0] +
                     [8 * x for x in a + b] + [1, 0, 0, 0, 0, 16])
    return struct.pack(f"{B}f", *datos)


def cuadros(gpu, ruta, guardar):
    codigo = ruta.read_text(encoding="utf8").split("TEXTO(")[1].rsplit(");", 1)[0]
    programa = gpu.create_shader_module(code=codigo)
    paso = gpu.create_compute_pipeline(layout="auto", compute={
        "module": programa, "entry_point": "limpiar_video"})
    uso = wgpu.BufferUsage
    cajas = {}
    for i, n in [(0, 2 * len(POSE)), (6, 4 * N), (7, 2 * B + 10 * N + 2 * H), (8, 48)]:
        cajas[i] = gpu.create_buffer(size=4 * n, usage=uso.COPY_SRC | uso.COPY_DST |
                                    (uso.UNIFORM if i == 8 else uso.STORAGE))
    grupo = gpu.create_bind_group(layout=paso.get_bind_group_layout(0), entries=[
        {"binding": i, "resource": {"buffer": c}} for i, c in cajas.items()])
    cola = gpu.queue
    cola.write_buffer(cajas[0], 0, struct.pack("50f", *(POSE * 2)))

    def fase(k):
        lote = 32 if k in (6, 7, 14, 15) else H
        for y in range(0, H, lote):
            a = struct.pack("16I3f2IfI", W, H, k, B, 2 * B, 2 * B + 10 * N, 25, 1,
                            0, H, 0, H, 0, H, 0, H, 16, 0, 1.2, y, 1, 0, guardar)
            cola.write_buffer(cajas[8], 0, a)
            orden = gpu.create_command_encoder()
            p = orden.begin_compute_pass()
            p.set_pipeline(paso)
            p.set_bind_group(0, grupo)
            p.dispatch_workgroups((W + 7) // 8, (min(lote, H - y) + 7) // 8)
            p.end()
            cola.submit([orden.finish()])

    # El mismo cuadro sirve de centro y luego de vecino, y viceversa.
    for j in range(2):
        cola.write_buffer(cajas[7], 4 * B * j, guia(j))
        for f in range(3):
            fase(3 * j + f)
        if guardar:
            fase(14 + j)
    ambas = bytes(cola.read_buffer(cajas[7], 0, 8 * B))
    salida = []
    for i in range(2):
        if i:
            cola.write_buffer(cajas[7], 0, ambas[4 * B:] + ambas[:4 * B])
        fase(6)
        fase(7)
        medias = struct.unpack(f"{10*N}f", cola.read_buffer(cajas[7], 8 * B, 40 * N))
        assert max(medias[6::10]) > 1 and max(medias[7::10]) > 0
        for k in range(8, 12):
            fase(k)
        salida.append(bytes(cola.read_buffer(cajas[6], 0, 12 * N)))
    return salida


if __name__ == "__main__":
    actual = Path(__file__).parent / "gpu" / "video.inc"
    adaptador = wgpu.gpu.request_adapter_sync(power_preference="high-performance")
    print(adaptador.info["device"], adaptador.info["backend_type"])
    gpu = adaptador.request_device_sync()
    referencia = cuadros(gpu, actual, False)
    if len(sys.argv) > 1:
        assert cuadros(gpu, Path(sys.argv[1]), False) == referencia
    assert cuadros(gpu, actual, True) == referencia
    print("Dos cuadros RGB idénticos byte por byte")
