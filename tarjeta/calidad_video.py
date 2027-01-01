"""Compara cuadros ya revelados con una referencia. Requiere NumPy y Pillow.

El borde incluye los dos extremos de un salto RGB de al menos 10 niveles
entre vecinos horizontales o verticales de la referencia. La máscara se
calcula sin mirar los resultados. El parpadeo compara el cambio de error,
para descontar el movimiento real. Todas las medias absolutas son RGB / 255.

Con --mitades A B se mide en luz lineal, con los archivos .luz de FORMIR_CRUDO.
A y B son dos referencias con semillas distintas (FORMIR_REFERENCIA=1 y =2). El
error al cuadrado se estima con (x - A)(x - B): el ruido de cada mitad no se
parece al de la otra y se cancela, así que no se suma al de la imagen. Todo se
divide entre el brillo de la referencia, y se da la raíz por mil. La máscara de
orillas sale del promedio de las dos: si `ruido-ref` se acerca a lo que se mide,
esa máscara escoge ruido y `orillas` y `estelas` salen de más.
"""
import argparse
import json
from pathlib import Path

import numpy as np
from PIL import Image


def leer(ruta):
    with Image.open(ruta) as im:
        return np.asarray(im.convert("RGB"), dtype=np.float32)


def bordes(ref, salto):
    mascara = np.zeros(ref.shape[:2], bool)
    for eje in (0, 1):
        cambios = np.abs(np.diff(ref, axis=eje)).max(axis=2) >= salto
        vista = np.swapaxes(mascara, 0, eje)
        cambios = np.swapaxes(cambios, 0, eje)
        vista[1:] |= cambios
        vista[:-1] |= cambios
    return mascara


def medir(referencia, carpeta, salto):
    cuadros = sorted(referencia.glob("cuadro-*.png"))
    if len(cuadros) < 2 or [p.name for p in cuadros] != sorted(p.name for p in carpeta.glob("cuadro-*.png")):
        raise ValueError("Se necesitan los mismos dos o más cuadros en ambas carpetas")
    anterior = None
    totales = np.zeros(4)
    cuentas = np.zeros(4)
    for ruta in cuadros:
        ref = leer(ruta)
        salida = leer(carpeta / ruta.name)
        if salida.shape != ref.shape:
            raise ValueError(f"Tamaño diferente en {ruta.name}")
        error = (salida - ref) / 255
        borde = bordes(ref, salto)
        for i, grupo in enumerate((error, error[borde], error[~borde])):
            totales[i] += np.abs(grupo).sum(dtype=np.float64)
            cuentas[i] += grupo.size
        if anterior is not None:
            totales[3] += np.abs(error - anterior).sum(dtype=np.float64)
            cuentas[3] += error.size
        anterior = error
    if not cuentas.all():
        raise ValueError("La referencia necesita tanto bordes como zonas lisas")
    return dict(zip(("error", "bordes", "liso", "parpadeo"), totales / cuentas))


def leer_luz(ruta):
    crudo = ruta.read_bytes()
    ancho, alto = np.frombuffer(crudo, "<u4", 2)
    return np.frombuffer(crudo, "<f4", ancho * alto * 3, 8).reshape(alto, ancho, 3).astype(np.float64)


def dilatar(mascara):
    m = np.pad(mascara, 1)
    return np.any([m[j:j + mascara.shape[0], i:i + mascara.shape[1]] for j in range(3) for i in range(3)], axis=0)


def comparar_luz(ternas, salto=10):
    """`ternas` da por cuadro (mitad A, mitad B, imagen). Raíz del error relativo, por mil; negativa si queda por debajo de lo que
    se alcanza a medir. `detalle` compara el salto entre puntos vecinos y `estelas` solo mira donde la referencia cambió."""
    grupos = {k: [0.0, 0] for k in ("error", "orillas", "liso", "detalle", "parpadeo", "estelas", "ruido-ref")}
    entrada = salida = 0.0

    def suma(k, x):
        grupos[k][0] += float(x.sum())
        grupos[k][1] += x.size

    antes = None
    for ra, rb, x in ternas:
        media = (ra + rb) / 2
        # El divisor sale de un promedio de 3x3: así casi no depende del ruido del punto que se mide.
        m = np.pad(media.mean(2), 1, mode="edge")
        escala = 0.02 + sum(m[j:j + x.shape[0], i:i + x.shape[1]] for j in range(3) for i in range(3)) / 9
        ea, eb = (x - ra) / escala[..., None], (x - rb) / escala[..., None]
        cruz = ea * eb
        tono = 255 * np.clip(media, 0, None) / (1 + np.clip(media, 0, None))
        orilla = dilatar(bordes(tono.astype(np.float32), salto))
        suma("error", cruz)
        suma("orillas", cruz[orilla])
        suma("liso", cruz[~orilla])
        suma("ruido-ref", ((ra - rb) / escala[..., None]) ** 2 / 4)
        for eje in (0, 1):
            suma("detalle", np.diff(ea, axis=eje) * np.diff(eb, axis=eje))
        if antes is not None:
            suma("parpadeo", (ea - antes[0]) * (eb - antes[1]))
            suma("estelas", cruz[np.abs(tono - antes[2]).max(2) >= salto])
        antes = ea, eb, tono
        entrada += media.sum()
        salida += x.sum()
    r = {k: float(1000 * np.sign(s) * np.sqrt(abs(s / c))) if c else float("nan") for k, (s, c) in grupos.items()}
    return dict(r, brillo=float(100 * (salida / entrada - 1)))


def medir_luz(a, b, carpeta, salto):
    nombres = sorted(p.name for p in a.glob("cuadro-*.luz"))
    if not nombres or any(sorted(p.name for p in c.glob("cuadro-*.luz")) != nombres for c in (b, carpeta)):
        raise ValueError("Se necesitan los mismos cuadros .luz en las tres carpetas")
    return comparar_luz(((leer_luz(a / n), leer_luz(b / n), leer_luz(carpeta / n)) for n in nombres), salto)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("carpetas", nargs="+", type=Path, help="La referencia y lo que se compara; con --mitades, solo lo que se compara")
    parser.add_argument("--mitades", nargs=2, type=Path, metavar=("A", "B"))
    parser.add_argument("--salto", type=int, default=10)
    parser.add_argument("--exigir-176", action="store_true", help="Aplica las metas a la última carpeta")
    args = parser.parse_args()
    if args.mitades:
        if args.exigir_176:
            parser.error("--exigir-176 es para cuadros revelados")
        for carpeta in args.carpetas:
            print(json.dumps(dict(carpeta=str(carpeta), salto=args.salto, **medir_luz(*args.mitades, carpeta, args.salto))))
        return
    if len(args.carpetas) < 2:
        parser.error("faltan las carpetas que se comparan")
    args.referencia = args.carpetas.pop(0)
    objetivos = dict(bordes=0.0069, liso=0.0011, parpadeo=0.0016)
    for carpeta in args.carpetas:
        resultado = medir(args.referencia, carpeta, args.salto)
        print(json.dumps(dict(carpeta=str(carpeta), salto=args.salto, **resultado)))
    if args.exigir_176:
        fallas = [k for k, limite in objetivos.items() if resultado[k] > limite]
        if fallas:
            raise SystemExit("Fuera de meta en " + ", ".join(fallas))


if __name__ == "__main__":
    main()
