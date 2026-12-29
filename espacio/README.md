# Espacio

Para renderizar desde otro paquete, declara dependencias de `espacio`, `sonido` y `motor` como en `package.blood`, con `allow_ffi: true` para espacio y motor. En una función con `fails { espacio.Falla }` y una pista local a 48 kHz, usa estos cinco renglones.

```blood
let e = espacio.Escena { salida: espacio.Salida.Audifonos }
e.oyente = espacio.Oyente { posicion: motor.v3(0.0, 0.0, 1500.0) }
let sitio = motor.v3(-1000.0, 2000.0, 500.0)
e.fuentes.push(espacio.Fuente { pista, posicion: sitio })
let mezcla = espacio.oir(e, 4.0)?
```

La duración pedida incluye el retardo y la cola. La pista de salida conserva el nivel físico relativo y puede pasar de 1. Para escribir un WAV conviene ajustar antes con `sonido.ganancia`. La muestra ajusta cada archivo a −20 LUFS del momento más fuerte, sujeto al pico.

- Las posiciones y los radios van en milímetros. Se mira hacia +Y con +Z arriba. La derecha es +X. Un recorrido no vacío reemplaza la posición fija. Usa `Punto` con segundos crecientes y `Giro` en grados relativos a la orientación inicial. Los tramos admiten hasta la mitad de la velocidad del sonido.
- Una pista mono lleva `der` vacío. Una fuente estéreo puntual emite la media de sus canales. Para separar físicamente los canales usa dos fuentes mono.
- En `Modo.Real` el aire debe estar presente tanto en la escena como en la fuente. `Modo.Cine` ignora esos dos indicadores. `perdida_aire = 0.0` desactiva solo la atenuación de agudos. `contacto = .Some(material)` transmite directamente a los dos oídos sin viajar por el aire.
- Añade triángulos a `caras` o usa `panel`. Cada cruce cuenta el grueso completo del material. Para una pared con dos caras reparte el grueso. La absorción por banda es una fracción de energía. La transmisión decae exponencialmente según la pérdida y los centímetros.
- `vueltas` va de 0 a 3, por defecto 1. Se retienen hasta ocho planos para las imágenes especulares. Todas las caras intervienen en el trazado. La cola estima superficie y volumen visibles con 192 rayos desde el oyente. Si el 28 % o más escapa, la cola se apaga. Es una aproximación para salas con aberturas y espacios comunicados.
- El directo y los rebotes leen 16 muestras con seno cardinal y ventana de Blackman. La tabla tiene 2048 fases. Para retardos constantes se elige una sola fila por bloque y se comparte la lectura si ambos oídos tienen el mismo retardo.
- Cada fuente aérea alimenta la cola con su emisión retardada. El nivel depende del volumen y la absorción. Para estimar lo que entra por puertas y paredes, se promedia su transmisión en tres bandas hacia hasta 48 puntos del interior visible. Es una aproximación local, sin simular por separado la reverberación de cuartos vecinos.
- Cuatro filtros de paso total dispersan la entrada. La red mezcla 16 líneas por una matriz de Hadamard. Sus largos son primos distintos en torno al recorrido medio entre paredes (4 veces el volumen dividido por la superficie), limitado a 180–1100 muestras. Un cambio superior al 15 % cruza las lecturas vieja y nueva durante un bloque. Los tiempos de caída de 60 dB se estiman por banda según Sabine, entre 0.06 y 8 s.
- La mezcla recorre las fuentes y las rutas en orden fijo. Interpola los parámetros cada 64 muestras para el directo, 256 para reflejos y 960 para la sala. Solo conserva filtros y retardos cortos además de las pistas, la geometría y el destino.

Con el ejecutable construido, `salida/formir-espacio.exe muestra espacio/escucha --semilla 7` escribe `seco.wav`, `bocinas.wav` y `audifonos.wav` de 7.2 segundos.
