"""Comparar los 24 PNG consecutivos del vaso sin compensar movimiento."""
import sys
from pathlib import Path
import numpy as np
from PIL import Image

def leer(k):
    with Image.open(Path(sys.argv[1]) / f"cuadro-{k:04d}.png") as imagen:
        assert imagen.size == (960, 540)
        return np.asarray(imagen.convert("RGB"), dtype=np.float32)

anterior = leer(0)
medidas = []
# Control en la mesa y en el vidrio por encima del nivel, fuera del chorro.
for k in range(1,24):
    actual = leer(k)
    dif = np.abs(actual-anterior)
    mesa = dif[380:440,100:200]
    vidrio = dif[155:195,390:425]
    agua = dif[370:390,410:450]
    medidas.append([mesa.mean(), vidrio.mean(), agua.mean()])
    anterior = actual
print("MAE RGB en niveles de 8 bits (mesa, vidrio, parte baja del vaso)")
print("Media y máximo por pareja", np.mean(medidas,axis=0), np.max(medidas,axis=0))
print("Últimas seis parejas", np.mean(medidas[-6:],axis=0))
