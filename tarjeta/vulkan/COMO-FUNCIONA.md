# Luz con Vulkan 1.3 y VK_KHR_ray_query en Windows y Linux

## Foto desde la raíz del proyecto

`FORMIR_VULKAN=1` pide Vulkan para una foto con `--tarjeta`. Sin esa variable se mantiene Direct3D 12 en Windows y wgpu en Linux. El vídeo y su limpieza siguen en el camino habitual. Al volver de un vídeo a una foto se vuelve a consultar la variable.

En Windows se necesitan las herramientas habituales de Formir, Clang y las cabeceras de Vulkan 1.3 para incluir este camino. En PowerShell, con Git Bash disponible como `sh`, dar en `FORMIR_VULKAN_INCLUDE` la carpeta que contiene `vulkan/vulkan.h` (Blood no mira `CPATH`). Si se usa el SDK, también sirve `$env:VULKAN_SDK + '\Include'`.

```powershell
$env:FORMIR_VULKAN_INCLUDE = (Resolve-Path '..\vk-oidn\src\headers\include').Path
sh construir.sh pantalla
$env:FORMIR_VULKAN = '1'
$env:FORMIR_VULKAN_DIR = (Resolve-Path '.\tarjeta\vulkan').Path
$env:FORMIR_MEDIR = '1'
.\salida\formir-pantalla.exe tarjeta/medir.formir --toma medir salida/foto-vk --cuadro 0 --cps 10 --tamano 64x64 --muestras 64 --sin limpiar --tarjeta
Remove-Item Env:FORMIR_VULKAN, Env:FORMIR_VULKAN_DIR, Env:FORMIR_MEDIR
```

Windows carga `vulkan-1.dll` únicamente desde System32. Linux abre `libvulkan.so.1` y necesita además las cabeceras de wgpu-native v29 para compilar la luz.

```sh
sh construir.sh pantalla
FORMIR_VULKAN=1 FORMIR_MEDIR=1 ./salida/formir-pantalla tarjeta/medir.formir --toma medir /tmp/foto-vk \
    --cuadro 0 --cps 10 --tamano 64x64 --muestras 64 --sin limpiar --tarjeta
```

La línea `Vulkan: imagen trazada con ray_query` confirma la bajada. Los cuatro programas SPIR-V se leen de `tarjeta/vulkan` al preparar cada variante por primera vez. Para ejecutar desde otra carpeta, indicar la ruta absoluta en `FORMIR_VULKAN_DIR`. Se necesita una cola de cómputo, `shaderInt64`, `scalarBlockLayout`, `bufferDeviceAddress`, `VK_KHR_ray_query`, `VK_KHR_acceleration_structure`, `VK_KHR_deferred_host_operations` y `VK_EXT_memory_budget`.

## Respaldo y descarte del cuadro

- El humo y la variante de dibujo de madera y ladrillo pasan al respaldo. Los volúmenes se guardan en la lista de marcos. El programa completo ya incluye el dibujo.
- Vulkan desactiva `solo_final`. Para revelar la foto en el procesador se bajan los 13 números por punto, incluso si se pidió la salida RGBA o RGB lineal.
- Si faltan cabeceras compatibles, cargador, soporte, programa o presupuesto, se avisa y se intenta Direct3D 12 con DXR cuando esté disponible, o wgpu en Linux. Las variantes de diagnóstico y especialización, el muestreo por parejas y `FORMIR_RAYOS=mano` usan ese camino. En Windows también se apartan SER, piezas individuales y `FORMIR_DIRECTA`.
- Para cambiar a medio cuadro se conservan las listas y la suma en RAM, se cierra Vulkan y después se abre el otro dispositivo. Al empezar un cuadro se omite la suma anterior. Si falla la copia, se libera el destino parcial. El primer envío vuelve a 65 536 caminos y se ajusta de nuevo al objetivo habitual de 80 ms. Con `FORMIR_RAYOS=tarjeta`, la medida 13 informa el motivo si se acaba recorriendo a mano y la 18 indica si se conservaron muestras.
- Un fallo al enviar el trazado deja la suma en duda y se devuelve fallo al llamador. Si se pierde el dispositivo o fallan la valla y la espera del dispositivo, se descarta el cuadro sin recuperar la suma ni intentar el respaldo. Cuando la espera sigue fallando sin confirmar pérdida, el dispositivo queda apartado con todos sus recursos. El cierre se reintenta al cerrar la luz o antes de abrir Vulkan otra vez.

## Comparar las imágenes

Con Python 3 y Pillow, desde PowerShell o desde Linux, respectivamente.

```powershell
python tarjeta/vulkan/comparar.py .\salida\formir-pantalla.exe salida/puntos.csv --casos
```

```sh
python3 tarjeta/vulkan/comparar.py ./salida/formir-pantalla /tmp/puntos.csv --casos
```

Para una sola foto se puede dar otro proyecto. En Windows se acepta el nombre del ejecutable sin `.exe`.

```powershell
python tarjeta/vulkan/comparar.py .\salida\formir-pantalla salida/puntos.csv --proyecto tarjeta/medir.formir --toma medir --tamano 320x224 --muestras 64
```

Se traza el cuadro 0 sin limpieza. La tarjeta habitual es Direct3D 12 o wgpu. El procesador traza otra vez con `FORMIR_REFERENCIA=1` para medir el ruido de cambiar la semilla. El guion exige el motor pedido y revisa los RGB lineales de `FORMIR_CRUDO=1` antes de comparar los PNG. Si hay NaN o infinitos, informa el número de puntos afectados y las primeras coordenadas y sale con error.

`--casos` prepara cuatro proyectos temporales a partir de `medir.formir` y añade el nombre del programa a cada CSV. Comprueba en el registro de Vulkan qué programa se usó.

| Programa | Cambio respecto a la toma medir |
| --- | --- |
| sencillo | Movimiento y obturador de 0,05 s. Si la imagen cabe en el primer envío se usa 320×224. Se exigen varias tandas y franjas. |
| completo | Estrellas en el entorno |
| amplio | Nueve luces puntuales |
| rapida | `FORMIR_MATERIA_DERIVADA=1` en los cuatro trazados |

Cada fila del CSV contiene x, y y la media de las diferencias absolutas de los tres canales de cada pareja, en niveles de 0 a 255. Por omisión se usan 64 muestras y 64×64. **Los topes son provisionales. Hay que calibrarlos midiendo escenas reales en cada sistema.**

| Opción | Valor inicial | Condición |
| --- | ---: | --- |
| `--tope-tarjeta-cpu`, `--tope-vulkan-cpu`, `--tope-vulkan-tarjeta` | 2 cada uno | Media máxima de cada pareja |
| `--tope-cpu-referencia` | 24 | Media máxima entre las dos semillas |
| `--holgura` | 0,1 | Margen que se suma a la mayor de las medias tarjeta–CPU y CPU–referencia para limitar Vulkan–CPU |
| `--umbral`, `--max-puntos` | 8 y 4 | Se admiten hasta cuatro puntos por encima de ocho niveles por pareja |
| `--max-error` | 64 | Máximo de la diferencia RGB media en un punto |

Se informa el máximo y el conteo en las cuatro parejas. Las dos semillas del procesador quedan fuera de las condiciones por punto.

## Prueba de la API C sin Blood

En PowerShell con los programas de Windows ya incluidos en el árbol.

```powershell
$vk = (Resolve-Path '..\vk-oidn\src\headers\include').Path
& 'C:\Program Files\LLVM\bin\clang.exe' -std=c17 -D_CRT_SECURE_NO_WARNINGS -Wall -Wextra -Werror -I $vk tarjeta/vulkan/probar-luz.c -o "$env:TEMP\probar-luz.exe" -ld3d12 -ldxgi -ldxguid
& "$env:TEMP\probar-luz.exe"
```

En Linux con las dos familias de cabeceras visibles.

```sh
cc -std=gnu17 -O2 -Wall -Wextra -Werror tarjeta/vulkan/probar-luz.c -ldl -lm -o /tmp/probar-luz
FORMIR_MEDIR=1 FORMIR_RESIDENTE=1 /tmp/probar-luz
```

La prueba sale con 77 si no puede iniciar Vulkan. Comprueba los cuatro programas, franjas y tandas, cambios parciales de material y geometría, crecimiento, lectura con invalidación y recuperación de la suma. Inyecta pérdida y fallos de espera. En Linux simula reservas y escrituras de wgpu para provocar fallos y comprobar el cierre y el reinicio del envío. Si falta `libwgpu_native.so`, la última comprobación verifica la suma con esa simulación. Con la biblioteca o en Windows se traza otra muestra en el respaldo real. En llvmpipe la preparación puede tardar varios minutos.

## Recorrido y coste de memoria

- `vulkan.inc` consulta cada montón antes de reservar. Descuenta el mayor entre el uso declarado y las reservas propias, incluido el redondeo del controlador, y deja 500 000 000 bytes libres. Con `FORMIR_MEDIR=1` se imprimen las reservas vivas al bajar la foto. Subida y bajada ya están incluidas en los totales. La medida 4 cuenta los montones locales una sola vez.
- El enlace 0 es la TLAS. Las listas 1 a 6 contienen triángulos, normales, pintadas, marcos, lámparas y claros. El 7 es la suma de 13 valores por punto, el 8 los ajustes de 192 bytes y el 9 la tabla azul de 32 768 bytes. Las ramas del recorrido manual se conservan en RAM.
- En una tarjeta aparte las listas, la tabla azul y la suma residen en memoria local. La subida visible y coherente se reutiliza. La bajada visible con caché se invalida antes de leer si hace falta. En memoria unificada se usa directamente el mapa local cuando es visible, coherente y tiene caché.
- `vk_rayos.inc` lee los triángulos desde RAM o un mapa con caché. Forma los vértices `p, p+u, p+v`. La copia de entrada, la BLAS y la TLAS se graban en un envío. Una barrera permite compartir el temporal mayor, alineado según el dispositivo o a 256 bytes si declara cero. Un cambio solo de material conserva ambas estructuras.

Para una tarjeta aparte, antes de redondeos y de las reservas internas del controlador, sean P los puntos, N los triángulos, B los bytes de ramas y S la capacidad conjunta de las seis listas. Cada elemento ocupa respectivamente 48, 48, 112, 80, 64 y 32 bytes, con al menos un elemento por lista. U es la mayor subida reservada hasta ahora.

| Dónde | Bytes |
| --- | --- |
| Tarjeta entre envíos | S + 52P + 32 768 + BLAS + TLAS |
| Tarjeta durante la construcción, adicionales | 36N + 64 de entrada y un temporal común con margen de alineación |
| RAM de la vía Vulkan | B + S + U + 52P de bajada + 192 |
| RAM temporal al pasar al respaldo | Hasta 52P para conservar la suma, más las listas que dependían de mapas directos |

El destino del llamador añade otros 52P en RAM. A 1920×1080 son 107 827 200 bytes por suma. En memoria unificada cada mapa directo evita su copia de RAM o su búfer de paso. El respaldo libera Vulkan antes de reservar en el nuevo dispositivo.

## Regenerar los programas y probar rayos aislados

Para actualizar los programas, ejecuta `sh tarjeta/vulkan/compilar.sh` en Linux. Copia los cuatro archivos de luz y `huellas.inc` juntos antes de reconstruir. Con `python tarjeta/test_vulkan.py` puedes verificar el juego sin usar la tarjeta.

El guion guarda el SHA-256 de las fuentes y de cada programa. La prueba de tarjeta falla si faltan huellas o cambian las entradas. Al generar DXIL se avisa y se continúa. Al construir se excluyen las huellas caducadas. Sin huellas válidas se usa el respaldo. El ejecutable comprueba el CRC32 de cada programa al cargarlo, incluso desde `FORMIR_VULKAN_DIR`.

- `compilar.sh`: traduce con `tarjeta/gpu/a_hlsl.py` los programas de luz con rayos de Windows (`unidad.inc` normal y parejas, variantes `1..9`, y `contraste`), compila cada uno con `dxc` a SPIR-V (`-spirv -fspv-target-env=vulkan1.3 -fspv-extension=SPV_KHR_ray_query -fvk-use-scalar-layout`), los valida con `spirv-val --target-env vulkan1.3 --scalar-block-layout`, y compila también `probar.hlsl` a `probar.spv`. Guarda los cuatro programas de luz junto al guion si pasan las 18 validaciones. Imprime una tabla con el resultado y el error exacto de los que fallen.
- `probar.hlsl`: sombreador mínimo propio con `RayQuery` que recibe la TLAS en `(0, 0)`, los rayos en `(1, 0)` y escribe las distancias en `(2, 0)`.
- `probar.c`: carga `libvulkan.so.1` con `dlopen`, elige una tarjeta con Vulkan 1.3 y `VK_KHR_ray_query`, construye una caja `[-1,1]×[-1,1]×[0,2]` sobre un piso `z=0` en BLAS/TLAS, lanza 64×64 rayos y compara cada distancia contra la cuenta analítica exacta (error máximo `1e-4`). Si falta `libvulkan.so.1`, Vulkan 1.3 o alguna extensión/capacidad, dice cuál falta y sale con código `77`.

### Ajustes en el HLSL compartido (`#ifdef __spirv__`)

`a_hlsl.py --spirv` conserva las directivas de Vulkan también en el texto de `consulta.hlsl`. Para Windows se quitan esas directivas y sus líneas antes de preprocesar, para conservar el texto DXIL byte por byte.

1. `[RootSignature(...)]` excluido con `#ifndef __spirv__` (es exclusivo de Direct3D 12).
2. `Cuantos` (`register(b7)`) pasado a `[[vk::push_constant]]` en SPIR-V para no chocar con `suma` / `pares` en `register(u7)`.
3. En `--rayquery`, `ramas` (sin uso porque `elegir`/`tapa` pasan a `elegir_tarjeta`/`tapa_tarjeta`) movida a `[[vk::binding(15, 0)]]` en SPIR-V para no chocar con `mundo` en el enlace `0` antes de que `dxc` pode lo no usado.
4. Inicialización de arreglos locales (`va[13]`, `pesos[8]`): lista explícita `{float(0), ...}` en SPIR-V en lugar de `(float[N])0`.

5. En SPIR-V se omite el descarte de primitivas procedurales para no exigir la capacidad adicional `RayTraversalPrimitiveCullingKHR`. Toda la malla está hecha de triángulos.

El devanado de triángulos coincide sin `VK_GEOMETRY_INSTANCE_TRIANGLE_FLIP_FACING_BIT_KHR`: con vértices `p, p+u, p+v`, el criterio frontal por defecto de Vulkan (`a < 0`) equivale a `det = dot(u, cross(d, v)) > 0` de `rayos.inc` y DXR.

## Cómo correrlo en Linux

Requisitos en la máquina Linux: `dxc` con backend SPIR-V y `spirv-val` (Vulkan SDK o paquetes de la distribución), `python3`, compilador C (`cc`), cabeceras Vulkan (`libvulkan-dev`) y `libvulkan.so.1` con un controlador compatible.

1. Compilar y validar el HLSL a SPIR-V (también genera `tarjeta/vulkan/probar.spv`):

```sh
sh tarjeta/vulkan/compilar.sh
```

Si `dxc` o `spirv-val` no están en `PATH`, se pueden pasar con `DXC=/ruta/dxc SPIRV_VAL=/ruta/spirv-val sh tarjeta/vulkan/compilar.sh`. Con `GUARDA=1` se conservan los `.hlsl` y `.spv` intermedios.

2. Compilar y ejecutar la prueba de rayos en la GPU:

```sh
cc -std=gnu17 -O2 -Wall -Wextra -Werror tarjeta/vulkan/probar.c -ldl -lm -o /tmp/probar-vulkan
/tmp/probar-vulkan tarjeta/vulkan/probar.spv
```

Códigos de salida de `probar-vulkan`:
- `0`: los 4096 rayos coinciden dentro de `1e-4`.
- `77`: la máquina no tiene `libvulkan.so.1`, Vulkan 1.3 o alguna extensión/capacidad requerida (se imprime cuál falta).
- Otro valor distinto de `0`: error de compilación/ejecución o discrepancia en las distancias.
