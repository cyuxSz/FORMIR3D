# Llenar un vaso

Desde la carpeta del proyecto se puede revisar la toma y sacar una foto con el procesador.

```sh
formir-pantalla ejemplos/vaso.formir --revisar
formir-pantalla ejemplos/vaso.formir --toma llenar fotos --cuadro 10 --tamano 64x48 --muestras 2
```

Para crear una toma pequeña por línea usa estas mismas órdenes en `hacer` o en la lista `ordenes` de MCP.

```sh
formir hacer prueba.formir \
  "pieza Vaso" "poner Vaso cilindro diametro=54 alto=56" \
  "poner Vaso cilindro diametro=48 alto=58 z=4 modo=quitar" \
  "material Vaso color=#f7fcff transparencia=0.96 aspereza=0.06" \
  "pieza Boca" "poner Boca cilindro diametro=16 alto=8 z=76" \
  "material Boca color=#6ec9f0 transparencia=0.86 aspereza=0.04" \
  "nueva llenar 0.6" "camara llenar 0 desde=120,-180,105 hacia=0,0,40 abertura=32" \
  "liquido llenar agregar Agua pieza=Boca velocidad=0,0,-0.8 hasta=0.48 choca=Vaso detalle=4 semilla=42"
formir campos prueba.formir liquido --json
formir hacer prueba.formir "liquido llenar campos Agua"
formir hacer prueba.formir "liquido llenar medir Agua viscosidad=0.1 densidad=910 indice=1.47"
formir hacer prueba.formir "liquido llenar quitar Agua"
formir hacer prueba.formir deshacer
```

La fuente define el material y el volumen inicial. Con `hasta` positivo se usa su corte central como boca fija y el tiempo va en segundos. La velocidad va en m/s y el detalle en mm por celda. Con `choca=Vaso,Mesa` se siguen ambas piezas. Cada líquido se simula por separado. El color de la pieza corresponde al trayecto `distancia` en mm. Un valor de viscosidad de 0.001 Pa·s sirve para agua, 0.1 para aceite y 10 para miel.

La simulación corre a 30 cuadros/s. Al repetir la orden se aprovechan los cuadros válidos de `prueba.formir.liquidos`. La carpeta admite 8 GiB. La piel de cada cuadro se guarda junto a su estado (`.piel`) y admite un millón de caras por líquido; donde toca una pieza transparente no queda aire entre las dos. Para comparar usa `--sin liquidos`. La boca del ejemplo es pequeña para terminar rápido y por eso la revisión aconseja bajar el tamaño de celda.

## Tres tomas de estudio en CPU

Desde la raíz, con el ejecutable de pantalla ya compilado, se pueden repetir las fotos a 30 cuadros por segundo.

```sh
salida/formir-pantalla ejemplos/foto-vaso.formir --toma llenar fotos-vaso --cuadro 14 --cps 30 --tamano 960x540 --muestras 48
salida/formir-pantalla ejemplos/foto-miel.formir --toma llenar fotos-miel --cuadro 14 --cps 30 --tamano 960x540 --muestras 40
salida/formir-pantalla ejemplos/foto-ola.formir --toma llenar fotos-ola --cuadro 1 --cps 30 --tamano 960x540 --muestras 24
```

La miel usa 10 Pa·s y celdas de 0,9 mm. La ola parte de una columna en movimiento y golpea una barrera baja. El escalón desvía parte de la lámina y el multiplicador de espuma resalta las gotas del choque. No representa una concentración medida.

Al activar líquidos se supone vidrio macizo de índice 1,5. La cámara sigue la refracción y la reflexión total. En el primer impacto difuso se mezcla al 50 % la sombra recta con un mapa de flujo refractado de las lámparas. La rejilla de 64 por lado cubre el entorno del líquido. Es una aproximación, puede desenfocar focos pequeños y mezclar receptores cercanos.

## Una ola que rompe en la playa

Un líquido es mar cuando su pieza tiene activo el acabado `agua` (viento, alcance, olas). La pieza da la caja y su cara de arriba es el nivel en calma. Las olas entran por las orillas y salen sin regresar. La orilla que tapa una pieza de `choca` cuenta como playa. El mar llena la pieza desde el inicio, así que no admite `hasta`, `responde` ni `fluidos`. Se ve con el mismo acabado: `turbia` y `orilla` cambian el aspecto sin volver a simular, y los rizos que no caben en la celda van en la luz. Por ahora se dibuja en el procesador.

```sh
salida/formir-pantalla ejemplos/foto-playa.formir --toma playa fotos-playa --cuadro 45 --cps 30 --tamano 640x360 --muestras 10
```

## Medidas en CPU

Desde la raíz del proyecto, después de las fotos y con NumPy y Pillow disponibles en la máquina de cálculo, se pueden reproducir las medidas.

```sh
python3 ejemplos/medir-miel.py
salida/formir-pantalla ejemplos/foto-vaso.formir --toma llenar serie --cps 30 --tamano 960x540 --muestras 4
python3 ejemplos/medir-vaso.py serie
```

En la miel se ajusta un círculo por sección y se sigue la fase de su centro a 14 mm de la mesa entre los cuadros 7 y 16. Se compara con la [escala gravitatoria de Ribe, ecuación 2](https://www.mdpi.com/2073-8994/14/4/772). El régimen estacionario supone un hilo delgado y una altura fija. Aquí la pila crece, el corte horizontal atraviesa el hilo oblicuo y el caudal se estima en la boca. La frecuencia es orientativa.

Para el vaso se comparan los niveles RGB de cuadros consecutivos. Hay dos controles quietos, mesa y vidrio. La zona inferior del vaso incluye el avance del agua y sus reflejos. Su diferencia combina cambio físico y ruido. El muestreo de cámara y el de flujo comparten sus semillas entre cuadros.
