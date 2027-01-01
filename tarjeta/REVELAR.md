# Revelado de tarjeta en la unión

Se integró `6859a94` sobre `e7b0317`. La base común es `0965f3f`. Para probar el revelado de una foto sin limpieza, usar `--tarjeta`, `FORMIR_REVELAR_TARJETA=1` y `FORMIR_SOLAPE=0`. Cuando el solape toma la serie, su laboratorio procesa las sumas incluso si solo cabe una plaza.

## Decisión por etapa

| Función de la unión | Dónde se resuelve |
|---|---|
| Interruptor apagado o ausente | Se conserva el camino anterior, incluido el guardado. La tarjeta puede trazar y limpiar como antes. La conversión final sigue en el procesador. |
| Foto sin limpieza ni capas | Tarjeta. Lee los 13 campos de la suma, divide el RGB por las muestras y entrega RGBA de 8 bits. |
| Laboratorio, guías por filas, filtro espacial y corrección de orillas en foto | Procesador. El programa de revelado no reproduce el filtro. Se conservan el laboratorio y la reutilización de sus vectores en el solape. |
| Foto con capas o con ahorro por zonas | Procesador. Se necesita separar los canales o conocer la cuenta individual de cada punto. Se conserva el aviso de la escena. |
| Limpieza temporal, compensación, zonas adaptativas de vídeo y filtro espacial de vídeo | La tarjeta revela el RGB que entrega el limpiador de la unión. Si falla el limpiador, se repite el cuadro en el procesador. |
| Vídeo con capas | Guías y capas en procesador, limpieza y principal en tarjeta cuando caben. Solo se descarga además el primer nivel del halo si se pidió resplandor activo. Se mantienen aspereza, relieve lejano y brillos. |
| Derrame paralelo, umbral, reducción y subida de hasta siete niveles | Tarjeta. En vídeo directo la pirámide empieza en las medias ya consumidas. Los dos bloques de 25 campos permanecen disponibles para `FORMIR_VECINOS`. |
| Exposición, temperatura, viñeta, tintes, saturación, película con gris medio precalculado, grano, tramado y conversión sRGB | Tarjeta con el mismo orden de efectos y semilla. El procesador sigue usando su tabla, también con `--arranque-unico`. No se tocaron los valores de escena. |
| Gradación por ruedas, desfase, curvas y LUT | Procesador en `Gradacion.aplicar`. En esta unión es una API independiente. Ni `Imagen` ni `revelar_en` aplican esa gradación. No hay un ajuste de toma que desviar ni una aplicación adicional de color. |
| Mundos, atmósferas, estrellas, nebulosa, cosmos y objetos lejanos | La unión los evalúa antes de revelar. Se admite su luz en tarjeta. Siguen en procesador las escenas que excluye `falta_en_tarjeta`, por ejemplo polvo o relieve de planeta no admitidos. |
| Estelas, obturador, luces, muestreo, parejas, materiales, programa amplio y humo | Se mantienen los programas y restricciones de trazado de la unión. La conversión en tarjeta usa la luz resultante. Si la escena no admite trazado en tarjeta, rige el aviso de la unión. |
| `FORMIR_ZONAS` y `FORMIR_CRUDO` | Revelado en procesador con nota. Se mantiene la lectura de luz y la escritura de `.luz` en las tomas. |
| `FORMIR_CONTAR` en foto | Procesador con nota. La lectura conjunta de 84 bytes por punto conserva los ocho contadores. |
| `FORMIR_COPIA` y `FORMIR_CONTINUA` | Se conservan las colas y las vallas de la unión. La lectura de Direct3D pasa por `transferir`. |
| Programa ausente, reserva fallida, color fuera de precisión o error al bajar el halo | Se indica la causa y se recuperan las sumas o el RGB ya compensado. Si falla también esa lectura o la luz no es finita, se repite en procesador. Una parada impide repetir el cuadro. |

## Guardado y medidas

El solape tiene prioridad. El escritor de dos plazas solo se considera fuera de esa ruta y con el revelado habilitado. En tomas cede también ante `--png-paralelo`, `FORMIR_ETAPAS` y las lecturas de muestreo. `FORMIR_GUARDAR_HILO=0` desactiva el escritor. Se comprueba el presupuesto de `ft_plazas` con `FORMIR_SOLAPE_RAM_MIB`, descontando imágenes y margen de PNG. A 1080p, dos principales con las 15 capas ocupan 265 420 800 bytes de imágenes sin codificar. El pico real incluye otros datos.

Con el modo nuevo se publican las capas antes del principal. Cada archivo se escribe de forma atómica. El avance se actualiza al publicar y los cortos conservan las huellas y `--rehacer`. La huella de un corto distingue el revelado activado con tarjeta.

Las medidas 87, 88 y 89 indican microsegundos de revelado, bytes descargados y estado de los contadores. Las medidas 21 y 22 siguen midiendo huecos. El generador añade `revelar_imagen` con marca `GUIAS_25_revelar_imagen`. El programa usa t0, u6, u7 y b8 de la firma compartida. Las parejas y variantes distinguen sus marcas al generarse.

## Verificación

Pasaron `python -B tarjeta/cuentas_revelar.py`, `python -B tarjeta/test_medir_revelar.py`, `sh -n tarjeta/gpu/generar.sh` y las comprobaciones de espacios de Git. La simulación aritmética dio 0/255 sobre sus entradas. Falta contrastar el máximo de 1/255 en hardware.

Quedan para GitHub la generación con `sh tarjeta/gpu/generar.sh luz`, la compilación y las pruebas nativas. Sin GPU las pruebas de revelado avisan y se omiten. Con `FORMIR_EXIGIR_GPU=1` se exige el dispositivo y el programa. Falta medir tiempo por escena, RAM, VRAM, descargas reales y la parada con Ctrl+C. El guion `tarjeta/medir_revelar.py` aísla el revelado desactivando el solape y exige que (0, 1) guarde igual que (0, 0).

## Comparación de nombres por archivo

Se compararon los conjuntos de nombres en cada archivo modificado, incluidos métodos y pruebas. Cada celda indica funciones / pruebas. Las definiciones alternativas de un mismo nombre cuentan una vez. Las funciones de prueba de C con prefijo `probar` figuran también como pruebas. No falta ninguna prueba de ambos padres ni ninguna función de la unión.

Cuatro nombres de `6859a94` ya habían cambiado en la unión.

- `peso_lampara` pasó a `Bombilla.peso_lampara` en `pantalla/trazador.blood`, con el cálculo de la lámpara, el material y el cruce.
- `g_envia` salió de `d3d12.inc` y vive en `vuelo.inc`, incluido por Direct3D.
- `grados` salió de `luz.inc` y vive en `sensor.inc`. La unión lo consulta mediante `mirar_grados`.
- `dormir_us` también pasó de `luz.inc` a `sensor.inc` y sigue atendiendo las pausas.

| Archivo | e7b0317 | 6859a94 | Resultado |
|---|---:|---:|---:|
| `pantalla/avance.blood` | 10/0 | 0/0 | 10/0 |
| `pantalla/capas.blood` | 15/0 | 10/0 | 15/0 |
| `pantalla/corto.blood` | 22/0 | 17/0 | 22/0 |
| `pantalla/corto_tests.blood` | 4/6 | 4/4 | 4/6 |
| `pantalla/guardar.blood` | 0/0 | 9/0 | 13/0 |
| `pantalla/guardar_tests.blood` | 0/0 | 0/2 | 0/2 |
| `pantalla/pantalla.blood` | 12/0 | 9/0 | 12/0 |
| `pantalla/revelado.blood` | 27/0 | 13/0 | 28/0 |
| `pantalla/revelar_tarjeta.blood` | 0/0 | 7/0 | 9/0 |
| `pantalla/revelar_tarjeta_tests.blood` | 0/0 | 2/6 | 2/9 |
| `pantalla/solape.blood` | 10/0 | 0/0 | 10/0 |
| `pantalla/tarjeta.blood` | 26/0 | 12/0 | 27/0 |
| `pantalla/temporal.blood` | 9/0 | 9/0 | 9/0 |
| `pantalla/toma.blood` | 10/0 | 10/0 | 10/0 |
| `pantalla/trazador.blood` | 43/0 | 31/0 | 43/0 |
| `pantalla/video_tarjeta.blood` | 22/0 | 11/0 | 23/0 |
| `pantalla/video_tarjeta_tests.blood` | 8/10 | 4/9 | 8/13 |
| `tarjeta/cuentas_revelar.py` | 0/0 | 18/0 | 18/0 |
| `tarjeta/gpu/d3d12.inc` | 35/0 | 27/0 | 36/0 |
| `tarjeta/gpu/generar.sh` | 4/0 | 1/0 | 4/0 |
| `tarjeta/gpu/interrupcion.inc` | 0/0 | 3/0 | 3/0 |
| `tarjeta/gpu/limpiar.inc` | 20/0 | 11/0 | 21/0 |
| `tarjeta/gpu/luz.inc` | 44/0 | 25/0 | 45/0 |
| `tarjeta/gpu/revelar.inc` | 0/0 | 12/0 | 14/0 |
| `tarjeta/gpu/revelar_gpu.inc` | 0/0 | 19/0 | 19/0 |
| `tarjeta/gpu/sin.inc` | 24/0 | 24/0 | 25/0 |
| `tarjeta/gpu/solape.inc` | 10/0 | 0/0 | 11/0 |
| `tarjeta/gpu/tarjeta.c` | 23/0 | 18/0 | 23/0 |
| `tarjeta/gpu/wgpu.inc` | 19/0 | 14/0 | 20/0 |
| `tarjeta/luz.blood` | 49/0 | 40/0 | 59/0 |
| `tarjeta/medir_revelar.py` | 0/0 | 6/0 | 6/0 |
| `tarjeta/probar-calor.c` | 32/3 | 0/0 | 36/3 |
| `tarjeta/probar-revelar.c` | 0/0 | 1/0 | 2/0 |
| `tarjeta/test_medir_revelar.py` | 0/0 | 1/1 | 1/2 |
