"""Vigila cuadro-N.luz en orden numérico. Solo lee la carpeta."""
import argparse
import json
from pathlib import Path
import re
import struct

import numpy as np

PISOS = dict(luz=0.20, franja=0.16, destello=0.50)


def zonas(mascara):
    # Un rectángulo por grupo de filas y columnas contiguas.
    def tramos(v):
        bordes = np.flatnonzero(np.diff(np.r_[False, v, False]))
        return bordes.reshape(-1, 2)

    for a, b in tramos(mascara.any(axis=1)):
        for x, fin in tramos(mascara[a:b].any(axis=0)):
            yield [int(x), int(a), int(fin-1), int(b-1)]


def leer(ruta):
    datos = ruta.read_bytes()
    w, h = struct.unpack_from("<II", datos)
    if not w or not h or len(datos) != 8 + 12*w*h:
        raise ValueError("tamaño incorrecto")
    return np.frombuffer(datos, "<f4", offset=8).reshape(h, w, 3)


def analizar(carpeta, cortes=(), limites=PISOS, rango=None):
    archivos = {int(m[1]): p for p in carpeta.glob("cuadro-*.luz")
                if (m := re.fullmatch(r"cuadro-(\d+)\.luz", p.name))}
    if not archivos and not rango:
        raise ValueError("No hay cuadros .luz")
    primero, ultimo = rango or (min(archivos), max(archivos))
    if primero > ultimo:
        raise ValueError("Rango invertido")
    avisos = []
    medidas = {k: [] for k in PISOS}

    def aviso(k, tipo, zona="todo"):
        avisos.append(dict(cuadro=k, fallo=tipo, zona=zona))

    previo = anterior = viejo = forma = None
    for k in range(primero, ultimo+1):
        if k in cortes:
            previo = anterior = viejo = forma = None
        if k not in archivos:
            aviso(k, "faltante")
            previo = anterior = viejo = None
            continue
        try:
            rgb = leer(archivos[k])
            if forma and rgb.shape != forma:
                raise ValueError("otra resolución")
        except (ValueError, struct.error):
            aviso(k, "incompleto")
            previo = anterior = viejo = None
            continue
        forma = rgb.shape
        mal = ~np.isfinite(rgb).all(axis=2)
        if mal.any():
            for zona in zonas(mal):
                aviso(k, "no finito", zona)
            previo = anterior = viejo = None
            continue
        # Comprimir luces altas sin perder el negro. El máximo incluye luces saturadas.
        y = np.log(0.01 + np.maximum(0, rgb @ [0.2126, 0.7152, 0.0722]))
        pico = np.log1p(np.maximum(0, rgb.max(axis=2)))
        if previo is not None:
            iguales = (rgb == previo).all(axis=(1, 2))
            activas = (rgb != previo).any(axis=2).mean(axis=1) > 0.5
            if iguales.all():
                aviso(k, "repetido")
            elif iguales.any() and viejo is not None:
                # Una copia parcial puede no tener una costura luminosa.
                # Exigir actividad alrededor para ignorar márgenes fijos.
                alto, ancho = forma[:2]
                for _, a, _, b in zonas((iguales & actividad_previa)[:, None]):
                    if b-a+1 >= max(2, alto//8) and activas.sum() >= max(1, alto//4):
                        aviso(k, "copia parcial", [0, a, ancho-1, b])
            actividad_previa = activas
            cambio = y - anterior
            salto = abs(float(np.median(cambio)))
            medidas["luz"].append(salto)
            if salto > limites["luz"]:
                aviso(k, "luz")
            # La mediana exige que el salto afecte al menos media fila.
            borde = np.median(np.abs(np.diff(cambio, axis=0)), axis=1)
            medidas["franja"].append(float(borde.max(initial=0)))
            for fila in np.flatnonzero(borde > limites["franja"]):
                aviso(k, "franja", [0, int(fila), forma[1]-1, int(fila+1)])
            if viejo is not None:
                exceso = medio - np.maximum(viejo, pico)
                medidas["destello"].append(float(exceso.max(initial=0)))
                for zona in zonas(exceso > limites["destello"]):
                    aviso(k-1, "destello", zona)
            viejo = medio
        previo, anterior, medio = rgb, y, pico
    return avisos, medidas


def calibrar(medidas):
    if not all(medidas.values()):
        raise ValueError("Se necesitan tres cuadros sanos consecutivos sin corte")
    return {k: max(PISOS[k], 1.25 * max(v)) for k, v in medidas.items()}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("carpeta", type=Path)
    ap.add_argument("--cortes", type=int, nargs="*", default=[])
    ap.add_argument("--rango", type=int, nargs=2)
    modo = ap.add_mutually_exclusive_group()
    modo.add_argument("--calibrar", action="store_true")
    modo.add_argument("--umbrales", type=Path)
    args = ap.parse_args()
    limites = PISOS
    if args.umbrales:
        limites = json.loads(args.umbrales.read_bytes().decode("utf-8-sig"))
        if limites.keys() != PISOS.keys() or not all(np.isfinite(x) and x > 0 for x in limites.values()):
            ap.error("Umbrales inválidos")
    avisos, medidas = analizar(args.carpeta, args.cortes, limites, args.rango)
    if args.calibrar:
        if any(a["fallo"] not in PISOS for a in avisos):
            ap.error("Revisa los cuadros antes de calibrar")
        print(json.dumps(calibrar(medidas)))
    else:
        for a in avisos:
            print(json.dumps(a, ensure_ascii=False))
        print(len(avisos), "avisos")


if __name__ == "__main__":
    main()
