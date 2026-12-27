"""Dibuja `ladrillo.jpg` y su relieve, sin imágenes de nadie más. Se repite sin que se note la unión. Pide numpy y Pillow."""
import numpy as np
from PIL import Image

LADO, FILAS, JUNTA, ORILLA = 256, 4, 5.0, 4.0
azar = np.random.default_rng(12)


def ruido(tamano):
    """Manchas de 0 a 1 que continúan de un lado al otro."""
    onda = np.fft.fftfreq(LADO)
    filtro = np.exp(-(onda[:, None] ** 2 + onda[None, :] ** 2) * (tamano * 3.0) ** 2)
    v = np.fft.ifft2(np.fft.fft2(azar.standard_normal((LADO, LADO))) * filtro).real
    return (v - v.min()) / (v.max() - v.min())


y, x = np.mgrid[0:LADO, 0:LADO] + 0.5
alto, ancho = LADO / FILAS, LADO / 2
fila = (y // alto).astype(int)
corrido = (x + (fila % 2) * ancho / 2) % LADO
cual = (corrido // ancho).astype(int)
# Distancia a la orilla de su ladrillo, algo irregular.
borde = np.minimum(np.minimum(corrido % ancho, ancho - corrido % ancho), np.minimum(y % alto, alto - y % alto)) - JUNTA + (ruido(3) - 0.5) * 3
dentro = np.clip(borde / ORILLA, 0, 1)
dentro = dentro * dentro * (3 - 2 * dentro)

tono = azar.uniform(0.82, 1.12, (FILAS, 2))[fila, cual]
barro = np.array([178, 84, 58]) * (tono * (0.84 + 0.3 * ruido(2)))[..., None]
mezcla = np.array([190, 184, 172]) * (0.88 + 0.2 * ruido(1))[..., None]
color = mezcla + (barro - mezcla) * dentro[..., None]
Image.fromarray(np.clip(color, 0, 255).astype(np.uint8)).save("ladrillo.jpg", quality=88)

altura = dentro * 4 + ruido(2) * 1.6 * dentro + ruido(1) * 0.8
dx = (np.roll(altura, -1, 1) - np.roll(altura, 1, 1)) / 2
dy = (np.roll(altura, -1, 0) - np.roll(altura, 1, 0)) / 2
normal = np.stack([-dx, dy, np.ones_like(altura)], -1)
normal /= np.linalg.norm(normal, axis=-1, keepdims=True)
Image.fromarray(np.round((normal * 0.5 + 0.5) * 255).astype(np.uint8)).save("ladrillo-relieve.png", optimize=True)
