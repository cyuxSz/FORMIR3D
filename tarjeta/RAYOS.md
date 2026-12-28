# Recorridos de luz

Desde la raíz, en Git Bash, con `formir-pantalla.exe` recompilado para Windows mediante `sh construir.sh pantalla`, se pueden comparar los mismos cuatro cuadros.

```sh
FORMIR_RAYOS=mano ./salida/formir-pantalla.exe tarjeta/medir.formir --toma medir salida/mano --tarjeta --cps 10 --cuadro 0-3 --tamano 640x360 --muestras 8
FORMIR_RAYOS=tarjeta ./salida/formir-pantalla.exe tarjeta/medir.formir --toma medir salida/tarjeta --tarjeta --cps 10 --cuadro 0-3 --tamano 640x360 --muestras 8
```

El interruptor se lee al abrir. Sin él se usa la unidad de rayos si la tarjeta la tiene; `mano` la apaga. Comprueba `rayos` en las notas. Si falta soporte o memoria para la unidad, se mantiene el programa a mano hasta cerrar. En Linux el recorrido siempre es `mano`.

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

## Lámparas

Hasta ocho lámparas se mantienen las dos listas privadas del recorrido habitual. Con más, el programa amplio suma los pesos y repite el recorrido en el mismo orden hasta encontrar la elegida. Para los reflejos calcula los cruces cuando ya sabe qué pieza tapa la luz. El espacio por rayo es constante.

Cada lámpara activa ocupa 64 bytes en la lista compartida. El límite de subida es 128 MiB (2 097 152 lámparas) y la reserva crece según haga falta. El lector de tomas admite 32, es decir, hasta 2048 bytes. La prueba de nueve y de 32 usa discos coincidentes para que un solo rebote pueda cruzarlos todos.

Con Pillow y el ejecutable construido en GitHub, ejecutar desde la raíz `python tarjeta/probar-cielo.py salida/formir-pantalla.exe`. Repetir con `FORMIR_RAYOS=mano` y `FORMIR_RAYOS=tarjeta` en Windows. La prueba exige envíos a la tarjeta en cada cuadro y compara los canales RGB con el procesador.
