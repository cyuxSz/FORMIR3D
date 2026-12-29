"""Cuentas compartidas por la prueba sin tarjeta y la comparación en Windows."""
from fractions import Fraction
from statistics import median


def caminos(ancho, alto, muestras, tandas):
    if tandas not in {1, min(8, muestras)}:
        raise ValueError("Número de tandas inesperado")
    return ancho * alto * tandas * ((muestras + tandas - 1) // tandas)


def evaluar(pares):
    # Una razón por escena, tamaño y número de muestras. Igual peso por caso.
    razones = [Fraction(median(variante)) / Fraction(median(base)) for base, variante in pares]
    media = sum(razones) / len(razones)
    peor = max(razones)
    return dict(ahorro_pct=float(100 * (1 - media)), peor_cambio_pct=float(100 * (peor - 1)),
                conservar=media <= Fraction(97, 100) and peor <= Fraction(101, 100))
