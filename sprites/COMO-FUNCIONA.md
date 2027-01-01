# Módulo `sprites`: de 3D a hoja de sprites

`sprites/` toma las piezas de un proyecto `.formir` y su movimiento de una toma de `escena`, y produce una hoja de cuadros lista para un juego: PNG con transparencia real, metadatos JSON y, si se pide, hoja de relieve (mapa de normales) alineada punto por punto.

Es un módulo independiente: `pantalla/` no depende de él y la exportación comprueba todos los destinos antes de escribir. Usa `--sobrescribir` para reemplazar archivos existentes. Si el proyecto ya tiene colores y acabados en el módulo `pantalla`, `sprites/` los lee sin tocarlos.

## Qué hace

1. **Hoja y direcciones.** Elige todas las piezas o un subconjunto (`--piezas`), 1, 4, 8 o 16 direcciones alrededor de Z, un tramo de la toma (`--tramo DESDE-HASTA`) y dibujos por segundo (`--cps`, de 1 a 60). Cuadros de 8 a 512 puntos por lado y fondo transparente real (alfa estrictamente 0 o 255).
2. **Sin temblor.** Cámara ortográfica (sin perspectiva), una sola escala en milímetros por punto para toda la hoja y un punto de apoyo fijo (`--apoyo` y `--apoyo-cuadro`) que cae siempre en el mismo punto entero en todos los cuadros y direcciones.
3. **Reducir sin promediar orillas.** Se traza más grande (`--sobre`, de 1 a 8) y cada punto toma el color más frecuente de su pieza ganadora, sin promediar entre piezas ni contra el fondo. Las piezas chicas marcadas con `--importantes` nunca se pierden aunque ocupen un solo subpunto.
4. **Paleta y tramado estable.** Sin paleta (`ninguna`), fija (`#rrggbb,...`) o extraída de toda la hoja por corte de mediana determinista (`auto:N`, de 2 a 256). La misma paleta se aplica a todos los cuadros. El tramado opcional (`--tramado`, de 0 a 1) usa Bayer 4×4 anclado al punto de apoyo para no bailar entre cuadros.
5. **Contorno de un punto.** Por fuera (`fuera`), por dentro entre piezas distintas (`dentro`), ambos (`ambos`) o apagado (`ninguno`), de un color fijo (`#rrggbb`) o de la versión oscura de la pieza (`oscuro` con `--contorno-oscurecer`). Siempre de 1 punto de ancho y 4-conectado, sin esquinas dobles y respetando la paleta activa.
6. **Salidas.** PNG con separación transparente entre cuadros (`--separacion`, de 0 a 64), JSON con `x`, `y`, `ancho`, `alto`, `direccion`, `angulo`, `cuadro`, `segundo`, `duracion_ms` y `apoyo` de cada cuadro, y opcionalmente `<salida>-relieve.png` alineado con las normales en espacio de cámara. `--columnas N` (de 0 a 256) arma la hoja; 0 pone una fila por dirección.
7. **Ajustes en el proyecto y MCP.** `--guardar NOMBRE` guarda la hoja en el módulo `sprites` del proyecto (con historial); `--hojas` las lista y `--hoja NOMBRE` las usa. `formir-sprites proyecto.formir --mcp` expone las mismas órdenes por MCP limitadas a la carpeta del proyecto: cada subcarpeta de la salida tiene que ser una carpeta real, no un enlace.
8. **`--revisar`.** Avisa si una pieza se corta por el borde del cuadro, si algún detalle mide menos de un punto (salvo las marcadas con `--importantes`), si la paleta junta dos piezas distintas en el mismo color o si la hoja supera 8192 puntos por lado. La exportación rechaza de antemano una hoja de más de 67 108 864 puntos (`TOPE_PUNTOS`).
9. **`--tarjeta`.** La tarjeta traza la luz con teleobjetivo y el procesador conserva la visibilidad ortográfica exacta. Ambos usan el par Sobol 0 para desplazar las muestras interiores. Si alguno de los ocho vecinos es fondo u otra pieza, el procesador calcula la luz en el centro para evitar mezclar colores. Nunca cambia de camino en silencio: si no hay tarjeta, hay más lámparas de las que caben (`escena.tarjeta.LAMPARAS`), el cuadro sobremuestreado pasa de 3840 por lado o el paso de f32 supera medio subpunto, lo informa en la salida.

## Órdenes rápidas

```sh
formir-sprites ejemplos/centinela-sprites.formir --hojas
formir-sprites ejemplos/centinela-sprites.formir --revisar --hoja vigilar
formir-sprites ejemplos/centinela-sprites.formir centinela.png --hoja vigilar
formir-sprites ejemplos/centinela-sprites.formir centinela.png --hoja vigilar --tarjeta
formir-sprites ejemplos/centinela-sprites.formir --mcp
```

## Datos en el proyecto

```json
{ "nombre": "sprites", "datos": { "hojas": [{
  "nombre": "vigilar",
  "importantes": ["Visor"],
  "toma": "vigilar", "desde": 0, "hasta": 1, "cps": 6,
  "direcciones": 4, "angulo": 0, "elevacion": 25,
  "ancho": 48, "alto": 48, "margen": 0.1, "separacion": 2,
  "sobre": 4, "muestras": 8, "rebotes": 1,
  "paleta": { "modo": "auto", "maximo": 16, "tramado": 0 },
  "contorno": { "modo": "fuera", "color": "#141820", "oscurecer": 0.45 },
  "relieve": true
}] } }
```
