"""Medir el hilo en las pieles de foto-miel, en mm, antes del contacto."""
from pathlib import Path
import numpy as np

def piel(k):
    archivo, = Path("ejemplos/foto-miel.formir.liquidos").glob(f"*-{k}.piel")
    datos = archivo.read_bytes()
    n = int.from_bytes(datos[128:132], "little")
    return np.frombuffer(datos, "<f4", 6*n, 136).reshape(2,n,3)

def corte(p, z):
    # Ajuste circular por mínimos cuadrados, independiente del mallado angular.
    x, y = p[abs(p[:,2]-z)<0.21,:2].T
    a,b,c = np.linalg.lstsq(np.stack([2*x,2*y,np.ones_like(x)],1), x*x+y*y, rcond=None)[0]
    r = np.hypot(x-a,y-b)
    return a+1j*b, r.mean(), r.std()

centros = []
for k in range(3,17):
    p,n = piel(k)
    centro,r,s = corte(p,14)
    centros.append(centro)
    print(k, np.round(centro,2), round(r,3), round(s,3))
    if k == 14:
        radio = [corte(p,z) for z in range(24,36)]
        print("RMS radial mm",np.linalg.norm([x[2] for x in radio])/len(radio)**0.5)
        print("sigma nz",n[(p[:,2]>24)&(p[:,2]<36),2].std())
print("fase rad", np.unwrap(np.angle(centros)).round(2))

# Tramo con órbita establecida, sin los primeros centros casi nulos.
tiempo = np.arange(7,17)/30
fase = np.unwrap(np.angle(centros[4:]))
omega = np.polyfit(tiempo, fase, 1)[0]
# Ribe, Symmetry 14 (2022) 772, ec. 2. Escala, no igualdad exacta.
# Entrada en z=41 mm, corte a 14 mm. Caudal nominal de la boca.
Q = np.pi*0.003**2*0.32
delta = (10/1420*Q/9.81)**0.25
radios = np.array([corte(piel(k)[0],14)[1] for k in range(7,17)])*0.001
velocidad = Q/(np.pi*radios**2)
escala = velocidad.mean()/delta/np.sqrt(np.log(0.027/delta))
print("Hz medidos y escala gravitatoria", omega/(2*np.pi), escala/(2*np.pi))
