# Estilos

Sustituye `va` y `Cubo` por los nombres de tu toma y pieza.

```text
formir-estilos controles
formir-estilos nuevo mio.json pixel.lado=5 foco.fuerza=9
formir-estilos ver mio.json
formir-estilos editar mio.json pixel.lado=6
formir-estilos revisar mio.json escena.formir --toma va
formir-estilos pintar escena.formir va mio.json foto.png --personaje Cubo
formir-estilos pintar escena.formir va mio.json cuadros --personaje Cubo --cuadro 0-23 --cps 24
formir-estilos proponer-camara escena.formir va mio.json --sujeto Cubo
formir-estilos aplicar-camara escena.formir va mio.json 1 --sujeto Cubo
formir-estilos aplicar escena.formir va mio.json --mezcla 0.5
formir-estilos aplicar escena.formir va quitar
formir-estilos aplicar-corto mi.corto cerca mio.json
formir-estilos corto mi.corto cerca mio.json carpeta
```

`revisar` lista las piezas si faltan personajes para los efectos activos. Usa `--personaje A,B` para marcarlos. `--piezas A,B` limita la mezcla a esas piezas. Prueba `--mezcla 0.5` o `--sin foco,grano`. La secuencia incluye ambos extremos. `aplicar` deja el estilo en la toma; `quitar` lo saca. `aplicar-camara` usa el encuadre 1, 2 o 3. `aplicar-corto` lo pone en un plano. `corto` filma un plano o `todos`. Consulta `formir-estilos ayuda` para el resto.

## Un estilo es solo datos

FORMIR no conoce estilos por su nombre. Un estilo son valores de controles generales, en nueve partes: forma, normales, superficie, color, luz, mundo, imagen, camara y movimiento. `controles` los lista con sus rangos. En `ejemplos/estilos` hay cuatro archivos para empezar.

```text
formir hacer escena.formir "estilo crear Niebla intencion='Todo se pierde a lo lejos' bruma.alcance=300 forma.rasgo=3"
formir hacer escena.formir "estilo guardar en=mios"
formir hacer escena.formir "estilo usar niebla"
formir hacer escena.formir "estilo mezclar luz=Tinta forma,normales=Bloques nombre=Mezcla"
formir ver escena.formir estilos
```

El estilo activo va dentro del proyecto. Su resumen llega con cada orden que modela o pone material, junto a lo que se sale de él. Los avisos no impiden nada; `licencias` los calla. `superficie.filtro` y `mundo.cielo` son guía y no se revisan. `estilo guardar` escribe en la carpeta `estilos` del proyecto, o en la tuya con `en=mios`.

Al crear, FORMIR dice qué partes quedaron sin decidir. Lo que ningún control cubre se anota en `sin_control`: señala una operación general que falta.

## Archivo

JSON UTF-8 de hasta 1 MiB. El mínimo es `{"nombre":"Propio","version":1}`. Los campos omitidos toman valores predeterminados. Ejemplo editable para un personaje:

```json
{
  "nombre": "Tinta",
  "version": 1,
  "paleta": {"acento": "#ff9040"},
  "escalones": {"cortes": [0.42, 0.09]},
  "movimiento": {"cada": 2},
  "camara": {"lente": 36},
  "intencion": "El naranja marca el impacto."
}
```

Los colores usan `#RRGGBB` y los cortes van de mayor a menor luz. `cada` indica cuántos cuadros dura un dibujo. La cámara propone encuadres. La intención es texto.

`editar` marca los cambios en `a_mano`. Con `--propuesta` rechaza toda la edición si cambia un campo fijado. Usa `formir-estilos liberar mio.json pixel.lado` para soltarlo, `formir-estilos versiones mio.json` para ver el historial y `formir-estilos volver mio.json 1` para recuperar la primera versión.
