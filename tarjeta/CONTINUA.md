# Trazado continuo en Windows

Cuatro experimentos apagados por defecto. Se leen al abrir la luz en `ft_luz_abrir`. Usar un proceso nuevo por combinación y poner a 1 sólo los deseados. El controlador recibe estos datos al abrir. Pantalla consulta el modo efectivo antes de colocar las piezas. Linux conserva su ruta.

| Variable | Qué cambia | Qué comprobar |
| --- | --- | --- |
| `FORMIR_CONTINUA` | Hasta tres envíos de trazado pendientes. Activa las marcas de GPU incluso con el objetivo anterior de 80 ms. | `en_vuelo`, `cierres`, `reciclados` |
| `FORMIR_RITMO` | Objetivo de 140 ms, también en modo síncrono. Tiene prioridad sobre `FORMIR_ENVIO`. | `medidos_gpu == envios`, `en_rango` de 120 a 160 ms, `maximo_gpu_us` |
| `FORMIR_DIRECTA` | Con DXR prepara las caras en orden del sólido, sin construir ni subir el bosque. | `rayos=tarjeta directa=1 ramas_bytes=0` |
| `FORMIR_COPIA` | Sube las listas y baja la suma por COPY. | `subidas_copy > 0`, `bajadas_copy=1` |

## Sincronización y límites

Cada envío tiene su propia ejecución para mantener el orden de la suma, también con SER. Una lista se puede [reiniciar en vuelo](https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12graphicscommandlist-reset). Sus tres [memorias de órdenes](https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12commandallocator-reset) se reciclan sólo tras la valla correspondiente. El anillo mapeado ocupa 3 × 256 B para ajustes de 192 B. Los desplazamientos de lectura de las marcas también están separados 256 B. Al llenarse, si el turno más antiguo sigue ocupado, la CPU puede esperar su valla mientras quedan otros dos enviados. Sólo se espera el conjunto al cerrar la tanda, enfriar, cancelar o recuperar un fallo. Ver el [orden de ejecuciones](https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12commandqueue-executecommandlists) de Microsoft.

Se usa la [frecuencia de la cola de cómputo](https://learn.microsoft.com/en-us/windows/win32/direct3d12/timing) y el trabajo real de cada par de marcas. Se limita el crecimiento al doble del presupuesto que originó la medida y del actual. Se prefieren muestras completas cuando caben, con franjas de ocho filas y resto exacto para cargas grandes. El arranque, los restos y los cambios de escena pueden quedar fuera del objetivo. Sin reloj, se recupera el control síncrono anterior. Si falla el anillo queda disponible el ritmo síncrono si se pidió. El descanso empieza en `FORMIR_TIBIA` (80 °C por defecto) y la espera de enfriamiento en 83 °C. Con este modo no se enciman los cuadros de la toma: si también se pide `FORMIR_SOLAPE=1`, una nota lo avisa.

Ctrl+C y Ctrl+Pausa durante el trabajo de la tarjeta detienen nuevos envíos. Una parada solicitada evita rehacer la foto en CPU. La [pérdida del dispositivo](https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12device5-removedevice) invalida las vallas. Se descarta la foto parcial y se permite la ruta de CPU ante error del dispositivo. Los [dos segundos de WDDM](https://learn.microsoft.com/en-us/windows-hardware/drivers/display/timeout-detection-and-recovery) son el plazo predeterminado para completar o interrumpir una tarea. La fluidez hay que comprobarla en la pantalla conectada.

En DXR el índice de primitiva localiza la ficha y su id ubica las normales. Las piezas movidas conservan sus intervalos. Si se pierde DXR, se arma el bosque en la posición actual y se reponen las listas en orden manual. Un fallo recuperable de cierre reanuda la muestra y fila aún sin enviar. Las caras coincidentes pueden cambiar el desempate al cambiar el orden. El guion rechaza cualquier PNG diferente. Se mantiene la reserva de BLAS, TLAS y temporales de la base.

COPY usa su propia lista y valla, con una sola subida pendiente para mantener el presupuesto de memoria. El destino se retiene hasta completar la copia. COMPUTE espera la valla si necesita los datos antes de que la CPU recicle la subida. Los [buffers vuelven a COMMON entre ejecuciones](https://learn.microsoft.com/en-us/windows/win32/direct3d12/using-resource-barriers-to-synchronize-resource-states-in-direct3d-12). Las siete listas ya tienen pasos múltiplos de 16 B. Se redondea la capacidad física de la suma y su descarga a 16 B y se devuelven sólo los bytes lógicos. El fallo antes de enviar permite volver a COMPUTE. Si ya se envió y se pierde la señal, se trata como pérdida del dispositivo. No se duplica trabajo incierto.

## Con las demás opciones

| Opción | Qué pasa |
| --- | --- |
| `FORMIR_PIEZAS` | Tiene prioridad sobre `FORMIR_DIRECTA` en cada foto y en el vídeo. Con telas y partículas también vale: solo se manda la forma que cambió. Encendido, la imagen es equivalente y no idéntica: cambian algunos puntos. Apagado, no cambia nada. Ante un fallo de la unidad de rayos, las dos suben el árbol y siguen a mano. |
| `FORMIR_RESIDENTE` | Convive. Los pedazos cambiados van por la cola de cómputo, después de recoger la copia pendiente. |
| Vídeo | Usa los envíos continuos, el ritmo, la copia y la malla directa. |
| `FORMIR_VECINOS` | Convive con todas. Es lo normal en vídeo: cada cuadro trazado se guarda en la tarjeta para los que lo usan de vecino. Con 0 se traza cada vez, para comparar. |
| `FORMIR_PROGRAMADA` | Con 1 deja trazar en el adaptador por software de Windows. Solo para probar sin tarjeta. |
| `FORMIR_BREVE`, `SOMBRAS`, `CONTAR`, `ESCENA`, `SER` | Salen del programa sencillo de 13 números por punto. Con el completo o en vídeo se apartan y una nota lo dice. |

## Comprobaciones de la propuesta

- Los 122 y 270 envíos son observaciones de referencia. `envios` cuenta despachos de luz. También había esperas por borrado, copias y construcción. La base ya incluía marcas de diagnóstico, ajuste por CPU, copia de piezas movidas y comparación de vértices antes de reconstruir.
- Tomando 6,20 s activas para 176 muestras, cuatro costarían 140,91 ms a coste uniforme. Con obturador hay hasta ocho tandas. En grupos fijos de cuatro, 8 × ceil(22/4) da 48 envíos para 176 muestras y 8 × ceil(64/4) da 128 para 512. Los 44 de la propuesta sirven con una tanda. El regulador usa el coste observado.
- Cada rama ocupa 64 B. Los 38 MB dependen del número de ramas, del máximo reservado y de los cambios. `ramas_bytes` cuenta capacidad. Para 1 250 000 caras, 36 B de vértices por cara dan 42,915 MiB, o 343,323 MiB si se suben ocho veces. Sólo se construye si hay cambios. El tamaño de la estructura lo determina el controlador.
- A 1080p la suma son 107 827 200 B, frente a 8 294 400 B de una hipotética salida RGBA8. Revelado y limpieza siguen en CPU. El cambio de cola por sí solo no reduce esos bytes ni garantiza solape. Las ganancias de la propuesta están pendientes de medición.

## Reproducción

El flujo **Programas de trazado** de GitHub prepara pantalla y `probar-rayos.exe`. En árbol limpio se siguen generando las variantes opcionales con `sh tarjeta/gpu/generar.sh variantes` y `sh tarjeta/gpu/generar.sh ser`. Antes hay que regenerar los de siempre con `sh tarjeta/gpu/generar.sh luz`, como explica `gpu/REGENERAR.md`. Conservar el ejecutable de 2fd7883 en otra carpeta. Ejecutar la prueba de Windows en un equipo con D3D12. Compara cada píxel contra una suma conocida, fuerza un fallo de DXR si está disponible y comprueba interrupción y caída de COPY.

```sh
python -B tarjeta/probar-continua.py
./salida/probar-rayos.exe
python -B tarjeta/medir-continua.py salida/comparacion --base salida/orden/formir-pantalla.exe
```

Sin argumentos de escena se usa `tarjeta/medir.formir`. Para decidir, repetir `--escena ARCHIVO TOMA ANCHOxALTO CUADRO` en la misma orden para todas las escenas reales, con sus dimensiones originales. Por defecto hace 176 y 512 muestras, seis repeticiones en orden alterno. Hacer otra serie con `--rayos mano` en una carpeta nueva. Ésta omite DIRECTA.

Cada caso exige el recorrido pedido, la misma huella del PNG que 2fd7883 y el número de caminos del reparto original. Se guardan registro y datos por ejecución. `resumen.json` compara cada opción y el conjunto con el binario nuevo apagado. Se usa la mediana de `total` por caso, incluidos los descansos y sin sumar tiempos solapados. Se exige una reducción media de al menos 3 % con igual peso por caso y ninguna regresión mayor del 1 %. El conjunto se evalúa por separado. Con anillo, el hueco de CPU incluye el reciclaje. Usar `hueco_gpu_us` para examinar inactividad entre despachos de una tanda.
