# Estelas de movimiento

En la imagen de la toma, usa `"obturador": 0.05, "estelas": 1`. El interruptor viene apagado.
En la ventana se llama **Estelas continuas**. El obturador conserva su duración al apagarlo.

```sh
formir hacer mi.formir "efecto va obturador obturador=0.05" "efecto va estelas encender"
formir hacer mi.formir "efecto va estelas apagar"
```

En MCP, la herramienta `hacer` recibe `{"ordenes":["efecto va obturador obturador=0.05","efecto va estelas encender"]}`.
Para comparar sin editar el proyecto, añade `--sin estelas` al filmar. Con `--sin obturador` se cierra también la cámara.
`--revisar` avisa si se enciende con el obturador cerrado o si estima más de un píxel entre poses a 1920×1080.
Prueba nueve aperturas de la toma. Puede pasar por alto movimientos breves entre ellas.

## Reparto y coste por exposición

Con obturador abierto se mantienen las mismas cuentas que antes. Para M muestras, T = min(M, 8),
C = techo(M / T) y N = T × C. Por ejemplo, 9 siguen dando 16 caminos y 128 dan 128.
El procesador toma el centro de cada uno de los N intervalos iguales. Cada índice de muestra comparte
su tiempo en toda la imagen. La cámara, las piezas, las luces y la simulación se evalúan en ese instante.
Los granos alargados cubren su intervalo centrado. Con zonas, cada ronda visita las T tandas y alterna
mitades dentro de cada una para distribuir también los primeros caminos.

La tarjeta usa la estructura de rayos existente con una pose por envío. En cada tanda mide en píxeles
el desplazamiento de las esquinas de las cajas y de los rayos del fondo, en dos mitades. Por encima
de medio píxel usa los C tiempos. En el resto comparte la pose central. Telas, partículas y motas usan
todos los tiempos. Con F tandas rápidas hay F × C + (T − F) poses. Con zonas, cada ronda vuelve a
visitar los tramos lentos. El número de envíos puede ser mayor por las franjas. Las cajas son una
aproximación y pueden sobreestimar el movimiento fuera de campo u omitir reflejos y oscilaciones rápidas.
No se necesita regenerar ningún shader.

- El plan usa cinco números de 64 bits y dos indicadores. Cada paso ocupa cuatro números de 64 bits.
  En vídeo se retienen hasta cinco planes. Los contadores ocupan 48 bytes por plato. No hay buffers nuevos
  por píxel ni copias de mallas por muestra. La suma de foto sigue ocupando 52 bytes por píxel más 12 por capa.
  Las guías de vídeo del procesador añaden 48 bytes por píxel de la franja con sus márgenes.
- `--medir-arranque` imprime `poses` y las operaciones de `Plato.poner`. En el procesador, con caché fría,
  el arranque de la terminal construye el bosque inicial. Cuando una pieza se mueve por primera vez,
  se separa su árbol y se reconstruye el de las fijas. Luego se ajusta el suyo y se rehace la cima
  en cada cambio. En la toma `fina` con 128 muestras se esperan 1 bosque inicial, 1 separación,
  1 reconstrucción de fijas, 127 ajustes y 129 cimas contando la inicial. El giro de cámara solo
  necesita el bosque inicial. Los grupos de partículas tienen su propio mantenimiento fuera de esa cuenta.
- En DXR con `FORMIR_PIEZAS=1`, cada pieza rígida conserva su estructura local (BLAS). La estructura
  de instancias (TLAS) se construye una vez y se ajusta por cambio. Para `fina` se esperan 1 BLAS,
  1 TLAS inicial y 127 ajustes de TLAS, con 64 bytes de descriptor por instancia y pose subida.
  Con malla única puede haber hasta 128 construcciones. Consulta `estructura_bytes`, `temporal_bytes`,
  `construcciones`, `blas`, `ajustes_blas` y `ajustes_tlas` en los registros. El vídeo puede repetir el trabajo
  para las vecinas y las franjas. Los reintentos también cuentan.

## Medida

Desde la raíz, con Python y Pillow, ejecuta el guion con el binario compilado. En Windows añade `.exe`.

```sh
python pantalla/medir_estelas.py salida/formir-pantalla
python pantalla/medir_estelas.py salida/formir-pantalla --tarjeta
```

Añade `--antes ruta/al/binario-anterior` para comparar con el punto de partida de esta rama (`611898c`).
Si se omite, la referencia
es el mismo binario con el campo ausente. El guion usa [tres tomas](../ejemplos/estelas.formir) de una
lámina blanca de 2 mm sobre fondo negro. Conserva 192×96, 128 muestras y 50 ms de obturación en las cuatro
pasadas por toma. Mide columnas cubiertas al desplazar la lámina y al girar la cámara, y píxeles cubiertos
en un anillo al girar la lámina 180°. Guarda PNG y registros en una carpeta nueva en `salida`. Falla si
se pierde cobertura, si cambian los píxeles en las dos comparaciones de identidad o si se pide tarjeta y
el cuadro termina en el procesador. El tiempo incluye arranque, trazado y escritura.
