# Recorridos de luz

Las pruebas opcionales de envíos en vuelo, regulación por GPU, DXR sin árbol y cola de copia se describen en [Trazado continuo](CONTINUA.md).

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
- `FORMIR_TIBIA` permite ajustar el inicio del descanso entre 60 y 81 °C. Se lee una vez al entrar. Un valor inválido produce un aviso y se usa 80 °C. Por defecto, a 80, 81 y 82 °C se descansa un tercio, dos tercios y el total del tiempo del último envío, respectivamente.
- A partir de 83 °C se espera una lectura de 79 °C o menos antes de seguir con la misma suma. El envío en curso termina y el procesador puede seguir revelando y publicando el cuadro anterior. Ctrl+C interrumpe también la espera. La toma se detiene por calor a 85 °C o si en 30 s no se confirma el enfriamiento.
- La lectura requiere NVML y usa el dispositivo 0. Sin lectura se puede trabajar, pero no hay protección térmica por software. Si el sensor falla durante una pausa, el plazo sigue corriendo y la falta de lectura no permite reanudar.
- Tras una pausa, el siguiente cuadro se traza en serie. También se pasa a una plaza si, desde el punto tibio, el descanso del último cuadro solapado supera el ahorro estimado. Este se calcula sumando la duración de los envíos que coincidieron con el revelado o el PNG anterior, con un máximo igual al tiempo de ambas tareas juntas. Tras un cuadro en serie con máximo conocido de hasta 79 °C se vuelve a permitir el solape si hay memoria e hilos suficientes.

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

Sin tarjeta, `./construir.sh probar` comprueba la rampa y el cambio de plazas. En Linux también ejecuta `tarjeta/probar-calor.c` con reloj, controlador y sensor simulados. Para validar el margen hasta 84 °C en la tarjeta real, compara `grados`, `descanso_us` y `ciclo_us` con `FORMIR_TIBIA=70` y `80` a 512 muestras.

Desde la raíz con el ejecutable ya construido, `python tarjeta/solape.py probar` exige una tarjeta, dos hilos, memoria suficiente y una consola que permita enviar Ctrl+C o Ctrl+Break. Comprueba trabajo simultáneo, una plaza, orden, error de escritura, cancelación y continuación contra los PNG del recorrido apagado. `python tarjeta/solape.py medir` compara cuatro cuadros a 1080p y 176 muestras con arranque. Admite `--proyecto`, `--toma`, `--cps`, `--cuadros`, `--tamano`, `--muestras` y `--exe`. Cada ejecución guarda sus registros e imágenes en una carpeta nueva bajo `salida/`.

No se enciman los cuadros si se piden capas, `--png-paralelo` o `FORMIR_CONTINUA=1`, ni si la limpieza usa los cuadros vecinos (`limpiar` mayor que cero y al menos dos muestras), ni si se mide la luz con `FORMIR_ZONAS` o `FORMIR_CRUDO`. Entonces la toma va cuadro por cuadro. Con `FORMIR_SOLAPE=1`, una nota `solape:` dice la causa.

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

Con `FORMIR_PIEZAS=1`, cada instancia aporta el índice inicial de su pieza para recuperar `k`. El movimiento rígido actualiza las transformaciones del nivel superior.

En Windows, `sh tarjeta/gpu/generar.sh luz` prepara los programas de luz a mano y con DXR, el contraste, las variantes y la limpieza de vídeo. Cada recorrido tiene un programa sencillo, uno completo, uno rápido para la derivada de materiales y uno amplio que también admite la derivada.

## Lámparas y cielo

En el recorrido habitual de hasta ocho lámparas se mantienen las dos listas privadas de candidatas y cruces. Con más, el programa amplio suma los pesos y repite el recorrido en el mismo orden hasta encontrar la elegida. Para los reflejos calcula los cruces cuando ya sabe qué pieza tapa la luz. El espacio por rayo es constante.

El programa amplio también resuelve las semillas largas y los números sueltos. El cielo con estrellas o nebulosa fija la semilla de los rayos. El grano de revelado sigue el tiempo del cuadro. El cielo y los planetas conservan su azar de 64 bits aunque los materiales usen AZAR32.

Cada lámpara activa ocupa 64 bytes en la lista compartida. El límite de subida es 128 MiB (2 097 152 lámparas) y la reserva crece según haga falta. El lector de tomas admite 32, es decir, hasta 2048 bytes. La prueba de nueve y de 32 usa discos coincidentes para que un solo rebote pueda cruzarlos todos.

Con Pillow y el ejecutable construido en GitHub, ejecutar desde la raíz `python tarjeta/probar-cielo.py salida/formir-pantalla.exe`. Repetir con `FORMIR_RAYOS=mano` y `FORMIR_RAYOS=tarjeta` en Windows. La prueba exige envíos a la tarjeta en cada cuadro y compara los canales RGB con el procesador.

## Humo

El humo tiene su propio programa, `exponer_humo` (y `exponer_tarjeta_humo`): el amplio, sin parejas, con `gpu/humo.inc` y las partes `#ifdef HUMO` de
`gpu/camino.inc`. Los programas de siempre no cambian. Se elige con el bit 16 de `sin_mezcla`, que solo se enciende con
`FORMIR_HUMO_TARJETA=1` y una toma con `volumenes`. Cada volumen ocupa dos lugares al final de `marcos`. Si alguno lleva aspecto,
el bit 10 de `n0` del primero avisa que todos ocupan tres. El tercero guarda los colores densos, la curva y el intervalo de brillo.
Una `mezcla` de cero identifica a los que siguen sin aspecto. Los llena `pantalla/humo_tarjeta.blood` y los lee `medio_de`. Se suben otra vez en cada tanda, porque el dibujo corre aunque nada se mueva.

`FORMIR_HUMO_RAZON=1` enciende el bit 9 de `n0`. En las sombras, cada intento quita su parte de la luz y nada choca; debajo de 0.1 una ruleta
corta el camino sin cambiar la media. Lo que ve la cámara sigue chocando como antes.

Se probó una rejilla de 32 por lado con el tope de cada bloque, para saltar los vacíos (commit 25dfa16). La imagen media era la misma, pero a
1152x648 y 1024 muestras trazar tardó de 1.6 a 1.9 veces más en tres escenas. Se quitó.


## Experimentos de orden y trabajo

Se leen al abrir. Todos apagados conservan el programa de partida, los 80 ms, el número de muestras y el orden de acumulación. Para alternar, abrir un proceso por caso. No se cambia el árbol a mano, el reparto de luces ni el generador aleatorio.

| Variable | Efecto al poner 1 |
| --- | --- |
| `FORMIR_BREVE` | B. Guarda ocho pesos y la última candidata. Si gana otra, la evalúa una vez más. Procesa los cruces al saber dónde termina el siguiente segmento. |
| `FORMIR_ESCENA` | C. Escoge por cuadro y tanda. General con niebla, 1 sin niebla, 2 también sin relieve, 3 lisa. Si falla la preparación conserva el general. |
| `FORMIR_SER` | Pide reagrupación en Windows. Verificar que `envios_ser` coincida con `envios`. Cero indica que se usó la ruta anterior. |
| `FORMIR_SOMBRAS` | Activa B y la ruleta de sombras. Puede cambiar el PNG y la varianza. |
| `FORMIR_MEDIR` | Cuenta puntos, caminos y huecos observados en CPU. |
| `FORMIR_RELOJ` | Añade a la medición marcas de GPU de inicio y fin por envío, si el dispositivo las admite. |
| `FORMIR_CONTAR` | Variante de diagnóstico de la base o B. Desactiva C y SER, admite sombras. Añade ocho contadores por píxel. |

Para D, `FORMIR_ENVIO=100` o `400` indica el objetivo en ms. Crece como máximo al doble, con los mismos descansos térmicos. Reservar 400 para una tarjeta dedicada sin pantalla. El valor general conserva el límite de crecimiento anterior al triple.

### Qué admite D3D12

[Microsoft, publicación de SM 6.9](https://devblogs.microsoft.com/directx/shader-model-6-9-retail-and-more/) sitúa la versión comercial en Agility 1.619 y DXC 1.9.2602.16. Indica controlador NVIDIA 595 o posterior. [NVIDIA, SER y estado vivo](https://developer.nvidia.com/blog/path-tracing-optimization-in-indiana-jones-shader-execution-reordering-and-live-state-reductions/) describe aceleración desde GeForce RTX 40 y explica por qué importa lo que sigue vivo en la reordenación. La T4 sirve para B, C y D. No inferir SER por nombre de tarjeta.

[Microsoft, detección de SER](https://devblogs.microsoft.com/directx/shader-execution-reordering/) distingue aceptar la instrucción de reordenar en hardware. Basta SM 6.9 y el nivel DXR necesario para el recorrido, 1.1 aquí por RayQuery. Exigir todo DXR 1.2 pediría también micromapas. Se consulta además `ShaderExecutionReorderingActuallyReorders` de [OPTIONS22](https://github.com/microsoft/DirectX-Headers/blob/main/include/directx/d3d12.h). Si falla esa consulta, la preparación del estado o la reserva de la tabla, se conserva el paso de cómputo DXR. Si falta DXR queda la ruta a mano.

La [especificación de DXR](https://microsoft.github.io/DirectX-Specs/d3d/Raytracing.html#maybereorderthread) limita `dx::MaybeReorderThread` a generación de rayos. La biblioteca `lib_6_9` usa `DispatchRays` con una entrada, la misma firma global y consultas en línea. Desde el segundo segmento, entre intersección y sombreado, da una pista de 12 bits. El superior señala fallo o último rebote permitido, los ocho siguientes son los bits bajos del índice de material y los tres inferiores son el octante. Una colisión sólo afecta a la agrupación. La ruleta posterior aún se desconoce. La ejecución puede ignorar bits bajos.

### Estado y tráfico

Cuentas del programa fuente, por hilo, sin atribuir registros ni tráfico físico. Para eso hacen falta el código del controlador y el perfil de GPU.

| Elemento | Base | B |
| --- | ---: | ---: |
| Candidatas con índice variable | 8 × 32 B | 8 × 4 B |
| Cruces pendientes con índice variable | 8 × 32 B | 0 B |
| Acumuladores indexados | 13 × 4 B | 0 B |
| Total indexado en camino y acumulación | 564 B | 32 B |
| Datos alternativos sin índice, valores útiles | 0 B | 32 B candidata, 20 B factor, densidad y compensación, 52 B acumuladores |

En este subconjunto son 564 frente a 136 B de valores declarados, sin contar índices, temporales ni alineación. No todos viven a la vez. Entre rebotes los cruces pasan de 256 B más contador a cinco números de 4 B. La pila de búsqueda a mano sigue aparte. Con ocho candidatas válidas después del primer punto se escribían 8 × (4 + 32) = 288 B en la lista y ahora 32 B. Por cruce guardado se evita una escritura y lectura de 32 B y la actualización de su tono. Al cortar un camino se evitan hasta ocho pruebas de cruce. La variante lisa sólo pide los 32 B finales de la ficha de 112 B. El compilador ya podía eliminar parte de las cargas.

Se conserva la selección por restas en el orden original. Una elección incremental con otra distribución de intervalos rompería la igualdad por muestra. El coste de repetir la evaluación de una candidata se ve en `evaluadas`. Cada punto de cada envío lee y escribe 52 B de suma una vez, independientemente de las muestras agrupadas. A 1080p son 215 654 400 B por pasada completa y 37,96 / 110,42 / 220,83 GB para 176 / 512 / 1024 pasadas. Usar `104 × puntos` para saber cuánto se pidió realmente.

### Sombras y cortes

El recorrido manual ya termina con el primer triángulo válido. RayQuery ya lleva opacidad forzada y `ACCEPT_FIRST_HIT_AND_END_SEARCH`, sin programa de sombreado. Se conservan los descartes por orientación y los límites existentes, la niebla y la ruleta de continuación. La opción nueva sólo actúa sobre la contribución directa de superficie ya ponderada y limitada. Si es cero se omite. Si su máximo absoluto M es menor que 1/1024, se usa p = ceil(256 × 1024 × M) / 256, con mínimo 1/256. En los demás casos p = 1. Los supervivientes aportan el valor limitado dividido entre p, de modo que la esperanza condicional sigue siendo el mismo valor visible. Volver a limitarlo después de dividir sesgaría el resultado. Se aprovecha la segunda coordenada libre del par de continuación y para la principal la primera, libre en el primer punto. El umbral es experimental. Comparar error contra referencia antes de adoptarlo.

### Alternativa por etapas, sólo diseño

Una muestra en vuelo por píxel. Lanzar desde una lista de índices compacta, generar registros de choque y sombrear sólo los aciertos. Los fallos suman fondo y cierran su camino. Emitir hasta dos segmentos de sombra de superficie, resolverlos en orden fijo por píxel antes de reutilizar el estado y compactar supervivientes en la segunda lista. La sombra de niebla necesita una pasada previa que reutilice los mismos huecos. Mantener el orden de las sumas y la compensación de los cruces.

Por píxel, 144 B de estado (nueve grupos de 16 B para origen, dirección, paso, luz, reflejo, factor de cruce, color, normal y control, usando los cuartos componentes para escalares), dos índices de 4 B, choque de 16 B, dos sombras de 48 B (rayo y aporte con índice) y suma de 52 B. A 1920 × 1080, 316 × 2 073 600 + 4096 B de contadores = **655 261 696 B**. Cabe en 1 GB decimal para estas listas y suma. Quedan fuera escena, estructuras, páginas, copias y temporales del controlador. Se mantiene el camino entero en un programa.

### Cómo reproducir

En GitHub, el flujo **Programas de trazado** prepara el artefacto Windows `pantalla-orden`. Extraerlo en `salida` manteniendo `D3D12/D3D12Core.dll` junto al ejecutable en esa subcarpeta. Con SER pedido se intenta crear el dispositivo con Agility 619. Si no está disponible se prueba el sistema. El flujo usa DXC de NuGet 1.9.2602.24 y ejecuta lo siguiente antes de construir pantalla.

```sh
sh tarjeta/gpu/generar.sh variantes
sh tarjeta/gpu/generar.sh ser
```

Generan `variantes.inc` y `ordenar.inc`. Para incluir el programa amplio hay que regenerar también con `luz`. Linux usa el WGSL de los fuentes con wgpu-native 29.

Desde la raíz, con carpetas de salida nuevas y ajustando el archivo y nombre de toma a los reales, usar por ejemplo

```sh
python -B tarjeta/probar-orden.py
python -B tarjeta/medir-orden.py salida/regresion --prueba --rayos mano
python -B tarjeta/medir-orden.py salida/rtx176 --archivo taller.formir --toma taller --rayos tarjeta --muestras 176
python -B tarjeta/medir-orden.py salida/rtx512 --archivo taller.formir --toma taller --rayos tarjeta --muestras 512
python -B tarjeta/medir-orden.py salida/t4simple --archivo simple.formir --toma simple --rayos mano --muestras 1024 --envio 400
```

Repetir con piezas e interior y sus tamaños originales mediante `--tamano`. No comparar recorridos distintos. El guion alterna el orden, comprueba PNG y número de caminos y guarda notas y JSON por caso. La ruleta de sombras se compara en tiempo contra B y SER contra BC. Con `--prueba` crea una escena de luz tenue en la carpeta de resultados y exige que se omitan sombras sin perder caminos.

Los huecos se miden dentro de cada tanda, sin contar el armado entre tandas. `hueco_us - pausa_us` mide la parte de CPU desde el regreso de la valla hasta el siguiente envío sin descanso térmico. La pasada aparte con `FORMIR_RELOJ` mide inicio y fin en la cola, hasta 4096 envíos por tanda. Si `medidos_gpu == envios`, `hueco_gpu_us` incluye esperas, pausas y resolución de consultas. Comparar también `activo_gpu_us`. Los contadores de trabajo usan otra pasada de 84 B por píxel. `segmentos - caminos` da rayos secundarios, `choques` da sombreados, `cortados` cuenta salidas por ruleta, `cruces` cuenta pruebas, `sombras` las consultas efectivas y `tapadas` el subconjunto bloqueado. Los diagnósticos no sirven como tiempos principales.

## Descanso por calor y filtro espacial

Los tres interruptores son independientes y vienen apagados. Para medir el comportamiento original, poner solo `FORMIR_LINEA=1`. En la salida de error aparece una línea por siesta y un resumen por cuadro, numerado desde 1 en el proceso. `lote_us` indica el trabajo previo, `pedido_us` y `real_us` la pausa antes y después del redondeo y la espera del sistema. `tramos` cuenta las llamadas al sistema. `antes` y `despues` son lecturas crudas en °C, con 0 si se perdió el sensor. En las fases 6 y 7 buscar lotes de 32 filas. Sumar las líneas consecutivas con `limite=1` para medir una espera de seguridad completa. La escritura del registro también lleva tiempo. Para comparar tiempos finales, repetir sin registro.

- `FORMIR_CALOR_CONTINUO=1` comparte el saldo entre rayos y limpieza, incluso al pasar de cuadro. La media se actualiza por tiempo de trabajo con una constante de 200 ms. La fracción de descanso crece linealmente desde medio grado por debajo de `FORMIR_TIBIA` hasta un descanso igual al trabajo a 82 °C. A partir de 16 ms de deuda se paga la pausa. Se descuentan los huecos sin trabajo y el descanso efectivo, con un máximo de 1 s de deuda y 25 ms de crédito por exceso.
- A 83 °C se espera hasta leer como máximo 79 °C. A 85 °C se detiene la toma. Estas decisiones usan el sensor sin suavizar. En modo continuo también se espera ante una lectura ausente, incluso al arrancar. Sin recuperación en 30 s se detiene la toma. El margen hasta 84 °C debe verificarse en el equipo, ya que la temperatura puede variar durante un envío.
- `FORMIR_ESPACIAL=1` guarda el filtrado de cada guía directa reutilizable en los campos 18 a 20, con la marca de pico en el 11. Las fases 14 y 15 lo calculan una vez tras preparar cada guía nueva, incluidos los puntos que otra cámara puede consultar. Cambiar la fuerza o el interruptor invalida las copias. No se amplían las cajas ni el uniforme. Con `FORMIR_VECINOS=0`, guías del procesador o programas antiguos de Windows se conserva el cálculo por consulta. Conviene medirlo aparte, ya que con pocas proyecciones válidas podría costar más.

Para comparar en la misma toma, conservar resolución, muestras, recorrido y demás opciones, usar carpetas nuevas y comparar los PNG byte por byte y el pico de bytes. El flujo de ejecutable de Windows regenera el programa de vídeo.

### Pruebas pequeñas

En Linux, desde la raíz, compilar y ejecutar la prueba sin tarjeta.

```sh
cc -std=gnu17 -Wall -Wextra -Werror -pthread tarjeta/probar-calor.c -o prueba-calor
./prueba-calor
```

El simulador ejecuta 225 cuadros de 100 envíos de 80 ms (30 minutos de trazado útil), con 30 ms libres por cuadro. En vídeo añade cinco pasadas de 1080 filas a 125 µs por fila. El modelo tiene una constante de 18 s, 50 °C en reposo y un salto de 3 °C bajo carga. Se redondea cada llamada de sueño al siguiente múltiplo del tic. La tabla compara la misma carga sin atribuir ningún ahorro al filtro espacial. Los máximos son anteriores al redondeo del sensor.

| Carga simulada | Tic (ms) | Original (s) | Continuo (s) | Máximo original / continuo (°C) |
| --- | ---: | ---: | ---: | ---: |
| Trazado | 15,625 | 2393,578 | 2293,953 | 75,53 / 76,52 |
| Vídeo | 15,625 | 2596,156 | 2487,953 | 75,53 / 76,52 |
| Vídeo | 1 | 2594,615 | 2486,547 | 75,53 / 76,53 |
| Vídeo con calentamiento intenso | 1 | 4577,999 | 4577,937 | 78,65 / 78,65 |

Con `wgpu` para Python (probado con 0.33.0), `python -B tarjeta/probar-espacial.py` compara los bytes RGB de dos cuadros pequeños que intercambian papeles, con y sin reutilización espacial. Se puede añadir la ruta de un `video.inc` anterior para comparar las tres salidas.
