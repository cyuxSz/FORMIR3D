"""Comprueba que la captura de `--prueba-gpu` muestra los colores de gpu.c en el panel central.

Uso: python revisar_captura.py captura-gpu.png   (ventana de 1280×800 puntos con los dos paneles a la vista)
"""
import struct
import sys
import zlib

# En puntos, como `Zones.of` en visor/vista.blood.
VENTANA = (1280, 800)
PANEL = (226, 44, 808, 748)
FONDO, NARANJA, VERDE = (24, 64, 160), (240, 140, 32), (40, 180, 90)
# Fracciones del panel, como en `fg_draw`: centro y cerca de los bordes de cada zona, lejos de los ejes y la nota.
PUNTOS = [
    (0.06, 0.06, FONDO), (0.56, 0.30, FONDO), (0.94, 0.50, FONDO), (0.30, 0.60, FONDO), (0.75, 0.20, FONDO), (0.75, 0.80, FONDO),
    (0.31, 0.31, NARANJA), (0.14, 0.14, NARANJA), (0.48, 0.48, NARANJA),
    (0.75, 0.50, VERDE), (0.64, 0.27, VERDE), (0.86, 0.73, VERDE),
]
MARGEN = 3


def leer_png(ruta):
    """Devuelve ancho, alto, bytes por píxel y filas de un PNG de 8 bits RGB o RGBA sin entrelazar."""
    datos = open(ruta, "rb").read()
    if datos[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("no es un PNG")
    pos, comprimido, forma = 8, b"", None
    while pos < len(datos):
        largo, tipo = struct.unpack(">I4s", datos[pos:pos + 8])
        cuerpo = datos[pos + 8:pos + 8 + largo]
        pos += 12 + largo
        if tipo == b"IHDR":
            forma = struct.unpack(">IIBBBBB", cuerpo)
        elif tipo == b"IDAT":
            comprimido += cuerpo
    if not forma or forma[2] != 8 or forma[3] not in (2, 6) or forma[6] != 0:
        raise ValueError(f"formato de PNG no previsto: {forma}")
    ancho, alto, n = forma[0], forma[1], 4 if forma[3] == 6 else 3
    crudo, paso = zlib.decompress(comprimido), ancho * n
    if len(crudo) != (paso + 1) * alto:
        raise ValueError("PNG incompleto")
    filas, antes = [], bytearray(paso)
    for y in range(alto):
        filtro, fila = crudo[y * (paso + 1)], bytearray(crudo[y * (paso + 1) + 1:(y + 1) * (paso + 1)])
        for i in range(paso):
            a, b, c = fila[i - n] if i >= n else 0, antes[i], antes[i - n] if i >= n else 0
            if filtro == 1:
                suma = a
            elif filtro == 2:
                suma = b
            elif filtro == 3:
                suma = (a + b) // 2
            elif filtro == 4:
                p = a + b - c
                suma = min((abs(p - a), 0, a), (abs(p - b), 1, b), (abs(p - c), 2, c))[2]
            else:
                suma = 0
            fila[i] = (fila[i] + suma) & 255
        filas.append(fila)
        antes = fila
    return ancho, alto, n, filas


def main():
    ancho, alto, n, filas = leer_png(sys.argv[1])
    escala = ancho / VENTANA[0]
    if alto != round(VENTANA[1] * escala):
        sys.exit(f"tamaño inesperado: {ancho}x{alto}")
    mal = 0
    for fx, fy, color in PUNTOS:
        x = int((PANEL[0] + PANEL[2] * fx) * escala)
        y = int((PANEL[1] + PANEL[3] * fy) * escala)
        visto = tuple(filas[y][x * n:x * n + 3])
        if any(abs(a - b) > MARGEN for a, b in zip(visto, color)):
            mal += 1
            print(f"en ({x}, {y}) se esperaba {color} y hay {visto}")
    if mal:
        sys.exit(f"{mal} de {len(PUNTOS)} puntos no coinciden")
    print(f"{ancho}x{alto}: los {len(PUNTOS)} puntos del panel tienen el color esperado")


if __name__ == "__main__":
    main()
