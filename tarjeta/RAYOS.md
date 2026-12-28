# Recorridos de luz

Desde la raíz, en Git Bash, con `formir-pantalla.exe` recompilado para Windows mediante `sh construir.sh pantalla`, se pueden comparar los mismos cuatro cuadros.

```sh
FORMIR_RAYOS=mano ./salida/formir-pantalla.exe tarjeta/medir.formir --toma medir salida/mano --tarjeta --cps 10 --cuadro 0-3 --tamano 640x360 --muestras 8
FORMIR_RAYOS=tarjeta ./salida/formir-pantalla.exe tarjeta/medir.formir --toma medir salida/tarjeta --tarjeta --cps 10 --cuadro 0-3 --tamano 640x360 --muestras 8
```

El interruptor se lee al abrir. Sin él se usa la unidad de rayos si la tarjeta la tiene; `mano` la apaga. Comprueba `rayos` en las notas. Si falta soporte para la unidad, se mantiene el programa a mano hasta cerrar. Ante falta de memoria durante la serie con solape se detiene la toma. En Linux el recorrido siempre es `mano`.

## Solape entre cuadros

Con `--tarjeta`, las tomas compatibles sin capas aprovechan dos hilos o más para trazar el cuadro siguiente durante el revelado y guardado del anterior. El resultado siguiente permanece en la tarjeta hasta que el escritor termina. Hay una sola descarga en RAM. La pose preparada se consume incluso si cambia el número de plazas.

- `FORMIR_SOLAPE=0` elige el recorrido anterior. Sin la variable se decide en cada cuadro. `FORMIR_SOLAPE=1` también respeta los límites.
- `FORMIR_SOLAPE_RAM_MIB` permite bajar el presupuesto de imagen para admitir dos cuadros. Su máximo es 1024 MiB. Con 0 se prueba una plaza con los mismos controles de parada y tiempos.
- `FORMIR_TIBIA` permite ajustar el inicio del descanso entre 60 y 77 °C. Se lee una vez al entrar. Un valor inválido produce un aviso y se usa 76 °C. Por defecto, a 76, 77 y 78 °C se descansa un tercio, dos tercios y el total del tiempo del último envío, respectivamente.
- A partir de 79 °C se espera una lectura de 75 °C o menos antes de seguir con la misma suma. El envío en curso termina y el procesador puede seguir revelando y publicando el cuadro anterior. Ctrl+C interrumpe también la espera. La toma se detiene por calor a 85 °C o si en 30 s no se confirma el enfriamiento.
- La lectura requiere NVML y usa el dispositivo 0. Sin lectura se puede trabajar, pero no hay protección térmica por software. Si el sensor falla durante una pausa, el plazo sigue corriendo y la falta de lectura no permite reanudar.
- Tras una pausa, el siguiente cuadro se traza en serie. También se pasa a una plaza si, desde el punto tibio, el descanso del último cuadro solapado supera el ahorro estimado. Este se calcula sumando la duración de los envíos que coincidieron con el revelado o el PNG anterior, con un máximo igual al tiempo de ambas tareas juntas. Tras un cuadro en serie con máximo conocido de hasta 75 °C se vuelve a permitir el solape si hay memoria e hilos suficientes.

Los PNG se publican en orden mediante escritura atómica. Tras una parada, usa el primer número que falta, por ejemplo `--cuadro 3-9`.

Para dos plazas se presupuestan 212 bytes por píxel en RAM más 32 MiB. Se cuentan 52 de descarga, 52 de lectura del controlador, 76 de guía, pasadas y RGBA, y 32 para temporales. En video se permiten hasta 512 MiB para suma y lectura a 104 bytes por píxel. Son presupuestos de imagen. La escena, las estructuras de rayos y el controlador también consumen memoria.

Para solapar se dejan libres 1280 MiB más 128 MiB de margen para cambios de escena, además de las reservas pendientes. Una plaza suelta las pasadas antes del siguiente trazado cuando falta espacio. Si tampoco se pueden mantener 256 MiB de margen con una plaza, la toma se detiene. Windows consulta la RAM física y el límite de compromiso. Linux usa `MemAvailable` cuando está disponible. En Windows también se comprueba el presupuesto local de DXGI durante los envíos.

Cada línea `solape: cuadro=` de las notas incluye tiempos en microsegundos.

| Campo | Qué mide |
| --- | --- |
| `plazas` | 2 si se adelanta el siguiente cuadro durante el revelado de este. En el último siempre vale 1. |
| `trazar_us` | Suma de los envíos de trazado hasta la valla, sin armado ni enfriamiento. Es tiempo observado desde el procesador. |
| `espera_tarjeta_us` | Desde la descarga anterior hasta empezar la exposición y desde el final de esta hasta poder descargar. El primer cuadro empieza con espera cero. |
| `espera_procesador_us` | Desde terminar el PNG anterior hasta recibir la descarga actual. En el primero incluye la exposición inicial. |
| `ciclo_us` | Entre dos descargas completas. El primero se cuenta desde el inicio de la exposición. |
| `procesador_us`, `png_us` | Limpieza y revelado del cuadro, luego codificación y publicación. |
| `grados` | Máximo observado durante el cuadro, incluidas las pausas. Vale 0 si no hubo lectura. |
| `descanso_us` | Tiempo de descanso y pausa del cuadro. |
| `simultaneos` | Envíos de este cuadro que coincidieron con el trabajo del procesador sobre el anterior. |

Los tiempos se superponen. Para medir la espera de tarjeta entre cuadros, divide la suma de `espera_tarjeta_us` entre la de `ciclo_us` excluyendo el primer cuadro. Las notas se imprimen al terminar la toma.

Sin tarjeta, `./construir.sh probar` comprueba la rampa y el cambio de plazas. En Linux también ejecuta `tarjeta/probar-calor.c` con reloj, controlador y sensor simulados. Para validar el margen hasta 80 °C en la tarjeta real, compara `grados`, `descanso_us` y `ciclo_us` con `FORMIR_TIBIA=70` y `76` a 512 muestras.

Desde la raíz con el ejecutable ya construido, `python tarjeta/solape.py probar` exige una tarjeta, dos hilos, memoria suficiente y una consola que permita enviar Ctrl+C o Ctrl+Break. Comprueba trabajo simultáneo, una plaza, orden, error de escritura, cancelación y continuación contra los PNG del recorrido apagado. `python tarjeta/solape.py medir` compara cuatro cuadros a 1080p y 176 muestras con arranque. Admite `--proyecto`, `--toma`, `--cps`, `--cuadros`, `--tamano`, `--muestras` y `--exe`. Cada ejecución guarda sus registros e imágenes en una carpeta nueva bajo `salida/`.

## Construcciones

`construcciones` cuenta desde que se abrió la tarjeta e incluye la primera malla. Los cambios de varios trozos se juntan antes de trazar. En esta toma la pieza empieza a moverse después del segundo 0,2. Con la unidad activa se esperan 1, 1, 1 y 2 construcciones. La conversión a vértices y la comparación con la copia anterior entran en `armar_y_subir`. `armar_us` mide por cuadro las reservas, la copia y la construcción de ambas estructuras hasta la valla. Se excluye de `trazar`.

## Memoria

Para cada resultado, el controlador da `ResultDataMaxSizeInBytes`. Sea A el redondeo hacia arriba a múltiplos de 256 bytes.

- `estructura_bytes = malla_bytes + instancia_bytes = A(BLAS) + A(TLAS)`. Se incluye en `bytes`. Son tamaños de buffers, sin contar el redondeo del controlador a páginas.
- Durante la construcción se suman `temporal_bytes = A(max(temporal_BLAS, temporal_TLAS))` y una subida de `64 + 36 × triangulos` bytes. La instancia ocupa 64 bytes y cada triángulo lleva tres puntos de tres componentes de cuatro bytes. Ambos buffers se sueltan al terminar.
- La copia de vértices en RAM ocupa otros `36 × triangulos` bytes mientras esté activo el recorrido.

## Prueba de Windows

Con Clang y el SDK de Windows, desde Git Bash con la carpeta `salida` creada, la prueba se compila y se ejecuta aparte.

```sh
"/c/Program Files/LLVM/bin/clang.exe" -std=c17 -D_CRT_SECURE_NO_WARNINGS tarjeta/probar-rayos.c -o salida/probar-rayos.exe -ld3d12 -ldxgi -ldxguid
./salida/probar-rayos.exe
```

El paso `contrastar` recibe los rayos de `comparar` y usa las mismas listas que la luz. Se cuentan por separado los fallos de ambos, los aciertos de uno solo, las distancias distintas con la máxima diferencia absoluta y, a igual distancia, el mismo índice o un empate. Las sombras se comparan en todos los casos.

La lista incluye los límites del segmento, donde a mano se admite la igualdad y RayQuery usa el intervalo abierto, dos caras coincidentes, donde solo a mano se garantiza el menor id, y un vértice que pierde una unidad al formar `p+u` en 32 bits. El mismo redondeo afecta a `p+v`. La prueba informa las diferencias sin exigir que el controlador escoja una cara concreta en el empate.

Para pasar a una malla por pieza habría que guardar vértices locales y una instancia por pieza, asociar a cada instancia su índice inicial para recuperar `k` y actualizar las transformaciones del nivel superior en cada movimiento rígido. Solo una deformación o un cambio de geometría exigiría rehacer la malla de esa pieza.

Para regenerar solo los programas de luz y contraste se usa `sh tarjeta/gpu/generar.sh luz`.
