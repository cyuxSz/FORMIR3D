![FORMIR: un modelo pasa de plano a arcilla, impresión, cine y juego](imagenes/portada.svg)

# FORMIR3D

Constructor 3D para piezas y dispositivos: carcasas, soportes y partes que se imprimen. Está escrito en
[Blood](https://github.com/anomalyco/blood) 0.0.20 y se encuentra en desarrollo. Por ahora se usa desde la terminal;
todavía no tiene ventana.

## Qué hace hoy

- **Formas:** cajas, cilindros, cajas redondeadas, torneado y perfiles 2D con líneas, arcos y huecos.
- **Cortes:** unir, restar e intersectar piezas.
- **Tornillos:** agujeros M2, M2.5, M3 y M4 con paso, avellanado, cabeza cilíndrica, tuerca o inserto.
- **Bordes:** bisel y redondeo de aristas rectas.
- **Referencias:** una cara o arista se puede volver a encontrar después de otros cortes; si ya no existe o hay duda, avisa.
- **Archivos:** STL y 3MF en milímetros.
- **Física:** caída, choques, roce y masa de las piezas con MuJoCo. Los resultados son estimados.

## Cómo funciona

```
perfil o forma ──▶ motor (malla cerrada) ──▶ cortes, tornillos y bordes ──▶ STL / 3MF
                            └──▶ simulacion ──▶ MuJoCo, abierto solo mientras se simula
```

- `motor/` no tiene interfaz. Cada operación entrega una malla cerrada o falla con su motivo; no devuelve piezas rotas.
- `simulacion/` traduce las piezas a escenas físicas. Limita la memoria de trabajo y suelta la biblioteca al terminar.

## Usarlo

Necesitas Blood 0.0.20 compilado o descargado junto a su código fuente, y LLVM en Windows.

```sh
export BLOOD_DIR=/ruta/a/blood
./construir.sh revisar    # revisa el código
./construir.sh probar     # pruebas del motor
./construir.sh compilar   # crea ./salida/motor
./salida/motor 13 placa.3mf   # guarda una pieza de ejemplo (1 a 17)
```

Las pruebas de `simulacion/` necesitan MuJoCo 4.2.0: copia `mujoco.dll` de su
[descarga oficial](https://github.com/google-deepmind/mujoco/releases) a `simulacion/terceros/` y usa
`./construir.sh fisica`.

## Límites

- El bisel y el redondeo no siguen curvas.
- Las medidas de insertos térmicos dependen del fabricante: compruébalas antes de imprimir.
- Falta probar las piezas en una impresión real.

## Licencia

Gratis y con el código a la vista. Lo que creas es tuyo y puedes venderlo; el código del motor no se puede copiar a otro
programa ni redistribuir. Cada parte está explicada en [LICENCIAS.md](LICENCIAS.md), y cómo ayudar en
[CONTRIBUIR.md](CONTRIBUIR.md).

El código de terceros y sus licencias están en [AVISOS.md](AVISOS.md).
