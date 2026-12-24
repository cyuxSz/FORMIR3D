# FORMIR3D

Constructor 3D para piezas y dispositivos: carcasas, soportes y partes que se imprimen. Está escrito en
[Blood](https://github.com/anomalyco/blood) 0.0.21 y se encuentra en desarrollo. Tiene una ventana para ver las piezas de
ejemplo y guardarlas; crear piezas propias todavía se hace en código.

## Qué hace hoy

- **Formas:** cajas, cilindros, cajas redondeadas, torneado y perfiles 2D con líneas, arcos y huecos.
- **Cortes:** unir, restar e intersectar piezas.
- **Tornillos:** agujeros M2, M2.5, M3 y M4 con paso, avellanado, cabeza cilíndrica, tuerca o inserto.
- **Bordes:** bisel y redondeo de aristas rectas.
- **Referencias:** una cara o arista se puede volver a encontrar después de otros cortes; si ya no existe o hay duda, avisa.
- **Ventana:** gira con el botón izquierdo, mueve con el derecho o Mayús y acerca con la rueda. Doble clic encuadra. En Windows, Blood 0.0.21 sin modificar no avisa del botón derecho: ahí usa Mayús.
- **Archivos:** STL y 3MF en milímetros.
- **Física:** caída, choques, roce y masa de las piezas con MuJoCo. Los resultados son estimados.

## Cómo funciona

```
perfil o forma ──▶ motor (malla cerrada) ──▶ cortes, tornillos y bordes ──▶ STL / 3MF
                            └──▶ simulacion ──▶ MuJoCo, abierto solo mientras se simula
```

- `motor/` no tiene interfaz. Cada operación entrega una malla cerrada o falla con su motivo; no devuelve piezas rotas.
- `visor/` dibuja la malla con el procesador y manda la imagen a la ventana solo cuando algo cambia.
- `simulacion/` traduce las piezas a escenas físicas. Limita la memoria de trabajo y suelta la biblioteca al terminar.

## Usarlo

Necesitas Blood 0.0.21 compilado o descargado junto a su código fuente. En Windows también LLVM y Python, con el comando `python` disponible.

```sh
export BLOOD_DIR=/ruta/a/blood
./construir.sh revisar    # revisa el código
./construir.sh probar     # pruebas del motor
./construir.sh ventana    # crea ./salida/formir3d
./construir.sh compilar   # crea ./salida/motor, para la terminal
./salida/motor 13 placa.3mf   # guarda una pieza de ejemplo (1 a 17)
```

Las pruebas de `simulacion/` necesitan MuJoCo 4.2.0: copia `mujoco.dll` de su
[descarga oficial](https://github.com/google-deepmind/mujoco/releases) a `simulacion/terceros/` y usa
`./construir.sh fisica`.

## Límites

- El bisel y el redondeo no siguen curvas.
- Las medidas de insertos térmicos dependen del fabricante: compruébalas antes de imprimir.
- Falta probar las piezas en una impresión real.

El código de terceros y sus licencias están en [AVISOS.md](AVISOS.md).
