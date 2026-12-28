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

## Muestras por zonas

En GitHub, `sh tarjeta/gpu/generar.sh zonas` produce `zonas-mano.inc`, `zonas-unidad.inc` y `zonas-elegir.inc`.
El modo `luz` regenera además la luz uniforme y el contraste. Sin los tres archivos nuevos, Windows avisa y vuelve
al procesador al pedir reparto. Linux usa el texto WGSL. La prueba de Windows admite `-DEXIGIR_ZONAS` para detectar
que faltan los programas. Con ellos cuenta caminos de una imagen de 107×79 usando la distancia acumulada. Exige que
una sola zona con un destello conserve las nueve vecinas contando el centro y que el resto se retire a las 64 muestras.

Con `ruido` positivo, cada mitad usa su propia permutación y recorre los mismos instantes del obturador. Se estima el error
como la mitad de la diferencia de brillo revelado. Se controla la raíz de la media de cuadrados y se exige que ningún
punto rebase seis veces el límite. Los máximos individuales y la luz potencial antes de la oclusión pueden prolongar la zona.
Se calcula sobre luminancia previa al limpiador, sin grano, viñeta, halo ni tintes. El revelado final conserva los efectos.
El primer control se redondea a pares por instante. Cada ronda duplica lo acumulado salvo el último resto.
Se conserva el máximo del error relativo al límite multiplicado por la raíz del número de muestras. Sube de inmediato
y al bajar conserva tres cuartas partes del anterior. En cada control se divide por la raíz de las muestras actuales
y se promedia con el error actual solo si lo eleva.
Solo se arrastra en la misma secuencia con tamaño constante y cuadros consecutivos. Repetir la secuencia reproduce el
reparto. Pedir aislado un cuadro intermedio inicia otra historia.

El programa de luz habitual sigue intacto. El adaptativo añade dos números por punto y cinco por zona. Cuatro grupos
8×8 cubren una zona 16×16. La lista queda en la tarjeta y se leen cinco enteros por control. El orden de los grupos
no interviene en la semilla ni en la reducción. `--capas calculo` muestra la fracción del tope en gris lineal.
`caminos` pondera el recorte de las zonas del borde. `elegir_us` incluye la espera, la compactación y la lectura del mapa.
`preparar_zonas_us` incluye la reserva y el borrado. `igualar_us` ya está dentro de `limpiar_y_revelar`.
`armar_us` se contabiliza aparte de `trazar`. Para medir el coste total también hay que comparar los dos tiempos de pared.

### Medida con ejecutables ya construidos

```sh
python tarjeta/probar-zonas.py
python tarjeta/medir-zonas.py --anterior salida/formir-pantalla-anterior.exe --exigir-ahorro
python tarjeta/medir-zonas.py --proyecto ruta/taller.formir --toma taller --cuadro 0-3 --cps 30 --muestras 176 512
```

El segundo guion crea copias y resultados en una carpeta nueva de `salida`. Por defecto usa `tarjeta/medir.formir`,
1920×1080, mínimo 32 y ruido 0.015. Compara los PNG con zonas apagadas si recibe el binario anterior, repite la secuencia
con la capa y exige igualdad de bytes. Falla si se usó el procesador. Usar el mismo recorrido, controlador, semilla y
calibración. Revisar grados y descanso. Para fijar un coste medido por decisión en microsegundos, exportar
`FORMIR_ELEGIR_US` con la mediana que informa el guion. Sin calibrar se presupone 500 µs más 1 ns por punto.
Las fluctuaciones del reloj durante el cuadro no deciden dónde se para.

Antes de empezar deben caber dos controles en el ahorro máximo. Después se proyecta el ahorro si todas las candidatas
confirman en la siguiente ronda, descontando otra vuelta de mallas cuando se movieron piezas. Si no paga, las activas
llegan al tope sin nuevos controles. Es una estimación basada en 17.94 s por 512 muestras a 1080p y hasta 0.54 s por
ocho reconstrucciones de 1.25 millones de triángulos. Comprobar contra el tiempo real, sobre todo con obturador.
