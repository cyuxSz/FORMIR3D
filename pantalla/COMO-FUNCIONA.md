# Biblioteca `pantalla`: juegos y video

El motor hace piezas para imprimir: medidas exactas y caras con nombre. `pantalla/` toma esas mismas piezas y las prepara para
**verse**: en un juego, en un video o en una imagen. Ahí importa que pesen poco y se vean bien; una centésima de milímetro, no.

## Dónde queda

```
proyecto (.formir) ──▶ motor (malla exacta) ──▶ STL / 3MF        se imprime
                                └── copia ──▶ pantalla ──▶ .glb / cuadros   se ve
```

- **Toma del motor:** la malla ya construida, el nombre de cada cara y si es plana o curva. Con eso sabe dónde va una luz suave, dónde
  un filo y qué paso pinta cada color, sin adivinarlo por el ángulo.
- **Nunca toca:** los sólidos, `motor/` ni lo que se imprime. Trabaja sobre una copia y nadie del motor depende de ella: STL y 3MF dan
  los mismos bytes con la biblioteca o sin ella, y hay una prueba que lo revisa.
- **Sus datos** van en `modulos` del proyecto, como los de electrónica: quien no la usa los conserva sin abrirlos.

  ```json
  "modulos": [{ "nombre": "pantalla", "datos": {
    "colores": { "Placa": "#ffcb2e", "Placa/agujero": "#1b1b1d" },
    "acabados": { "Placa": { "metal": 1, "aspereza": 0.3 }, "Tapa": { "transparencia": 0.65 } },
    "texturas": { "Muro": { "imagen": "texturas/ladrillo.jpg", "relieve": "texturas/ladrillo-relieve.png", "mide": 32 } }
  } }]
  ```

  Un acabado lleva `metal`, `aspereza`, `transparencia`, de 0 a 1, y `luz`, de 0 a 100000; lo que no dice queda como plástico mate. El de un paso
  reemplaza completo al de su pieza.

Con `--revisar`, tanto `formir` como `formir-pantalla` comprueban cada pieza por destino. GLB y video admiten superficies
abiertas. STL y 3MF exigen que cierren. En una copia se unen puntos coincidentes y se quitan triángulos sin área. Si queda
una abertura, el aviso indica la pieza, cuántas orillas quedan y la primera en milímetros. En tallas y figuras la revisión
de impresión solo describe la malla. Siguen fuera de los archivos de impresión del proyecto.

## Qué hace

1. **`.glb` para juegos**. Un nodo por pieza, color por pieza o por paso, normales suaves y meta de triángulos. Lo
   leen Unity (con su paquete glTFast), Godot y Blender, entre otros.
2. **La vuelta en imágenes**. Un cuadro por archivo, siempre igual, y la orden de ffmpeg para el video. Sirve para enseñar una
   pieza sin abrir nada más.
3. **Versiones de lejos y cuerpos de choque**. `--lejos 2` guarda dos archivos más, cada uno con dos quintos de los triángulos
   del anterior. `--choque` agrega cajas y cilindros para la física del juego; salen de los pasos: un cilindro ya se sabe cilindro.
4. **Materiales**. Metal, aspereza, transparencia y luz propia por pieza o por paso, solo con lo que glTF 2.0 ya trae, para que
   se vean igual en todos lados. La transparencia es sencilla: se ve a través, sin doblar la luz como un vidrio de verdad. Las
   imágenes del giro llevan los mismos colores, metal, aspereza, luz propia, texturas y relieve, con tres luces de estudio fijas, y el
   suelo con su sombra. Ahí lo transparente se ve opaco. Una pieza hace sombra sobre otra solo con las luces de una toma. El ejemplo es `ejemplos/materiales.formir`.
   **Texturas**. Una imagen de color y otra de relieve, por pieza o por paso, dentro del `.glb`.

## Tomas

`formir-pantalla proyecto.formir --tomas` lista cada toma y cuántos segundos dura. Solo lleva el proyecto.

Una toma dice qué hacen la cámara, las piezas y las luces con el tiempo. Va en el módulo `escena`; `ejemplos/caja-abre.formir` trae una.

```json
{ "nombre": "escena", "datos": { "tomas": [{
  "nombre": "abrir", "segundos": 4,
  "camara": [{ "segundo": 0, "desde": [-130, -150, 90], "hacia": [0, 0, 20], "abertura": 35 }],
  "piezas": { "Tapa": [{ "segundo": 1 }, { "segundo": 3, "mueve": [0, 0, 40], "gira": 90, "eje": [0, 0, 1], "centro": [80, 0, 0] }] },
  "luces": [{ "tipo": "sol", "direccion": [-1, -1, 2], "color": "#ffffff", "fuerza": 1 }]
}] } }
```

- Los lugares van en milímetros y los ángulos en grados. `mueve` y `gira` parten de donde está la pieza en el proyecto: primero gira
  alrededor de `centro` y después se mueve. 720 grados son dos vueltas.
- El tiempo no depende de los cuadros: a 24, 30 o 60 por segundo la toma pasa por los mismos puntos.
- Todo arranca y frena suave en su primera y última clave, no se detiene en las de en medio y nunca se pasa de los valores escritos.
- El horizonte siempre queda nivelado. Si la cámara pasa justo por encima, la imagen sigue su giro y termina de cabeza, sin voltearse de golpe.
- Sin `camara`, una vista fija encuadra todo el movimiento. La orden avisa si una pieza sale de cuadro y qué tan rápido va la cámara.
- Sin `luces`, la toma usa la misma luz de estudio que el giro. Con ellas, solo alumbran las que escribas, hasta 10000. Con más de 32, cada punto elige
  una según cuánto le llega de ella: miles cuestan casi lo mismo que cien, con algo más de grano que probarlas todas.
- Un `sol` alumbra parejo desde `direccion`; un `punto`, desde `lugar`, y se apaga al alejarse. Con fuerza 1, un sol deja el suelo casi
  con su color de siempre, y un punto hace lo mismo a 100 mm: al doble de distancia llega la cuarta parte.
- `claves` cambia la fuerza con el tiempo: `"claves": [{ "segundo": 0, "fuerza": 0 }, { "segundo": 2, "fuerza": 1 }]`.
- Todas dan sombra, entre piezas y en el suelo, con el borde nítido. Una parte de la luz rebota, así que la sombra no queda negra. Lo
  transparente da sombra como si fuera opaco, salvo en una toma con imagen final, y una pieza con luz propia brilla pero no alumbra a las demás si no se enciende `luz_propia`.
- `tamano` es lo que mide la lámpara: radio en milímetros para un punto, grados para un sol. `cono` son los grados que abre un punto
  que solo alumbra hacia `direccion`. El tamaño solo suaviza sombras en una toma con imagen final.
- Un `panel` es un rectángulo que alumbra hacia un lado, como una caja de luz o una ventana: `"tipo": "panel", "lugar": [0, 0, 300], "direccion": [0, 0, -1], "panel": [400, 200, 0]`
  lleva su ancho, su alto y los grados que gira sobre su frente. De frente y de lejos alumbra lo mismo que un punto de su misma fuerza. Se ve en los reflejos y no a simple vista.
  Por orden, `luz TOMA panel lugar=0,0,300 direccion=0,0,-1 ancho=400 alto=200 fuerza=3`. Fuera de una imagen final se ve como un punto que abre 180°.

**Curva de cine y gradación.** Van al final de la imagen, después del resplandor y antes del grano. Apagadas, la imagen sale igual byte por byte.

- `efecto TOMA cine encender` cambia la película: lo oscuro y lo claro llegan despacio a su extremo y una luz muy fuerte se va a blanco. `fuerza` la mezcla con la de siempre;
  `negros` y `blancos` son los pasos de luz desde el gris medio, y `apaga`, cuánto color pierde lo fuerte. Usa el `contraste` de `tono`, pero no baja de lo que necesita para llegar al blanco y al negro.
- `efecto TOMA gradacion sombras.tono=210 sombras.cantidad=0.05 luces.nivel=-0.02 general=0,0;0.5,0.45;1,1 lut=cine.cube mezcla=0.6` da color. Hay ruedas para `sombras`, `medios` y
  `luces`, `desfase`, las curvas `general`, `roja`, `verde` y `azul`, y una LUT `.cube` de la carpeta del proyecto. Trabajan con el color como se ve en pantalla. `lut=no` o `general=no` los quita.
- La tarjeta traza y limpia la toma; este último paso lo hace el procesador, también con `FORMIR_REVELAR_TARJETA`. Las capas de `--capas` salen sin estos dos efectos.

**Cámara con peso, soportes, lente y pisadas.** `"viva": {"peso": 0.5, "vibracion": 0.1, "pieza": "Nave", "soporte": "mano", "fuerza": 1, "escala": 1, "lente": 35, "lleva": "Cuerpo", "pisada": 0.5}`
en la toma. Todos los campos son opcionales; sin ellos, el archivo y las cámaras no cambian.

- Las claves dicen a dónde quiere ir la cámara; con `peso` llega tarde y se asienta, `vibracion` son milímetros de pulso y `pieza` la monta en algo que se mueve.
- `soporte` elige cómo se mueve: `mano` respira y deriva despacio (0.2 a 1.5 Hz) con más giro que desplazamiento; `riel` arranca y frena suave sin temblor vertical ni giro de lado; `grua` pesa más y se asienta con un balanceo que se apaga solo; `nave` va montada en `pieza` y solo vibra con ella.
- `fuerza` (0 a 1) gradúa el soporte. `escala` (0.01 a 10) ajusta el tamaño del mundo y solo multiplica los desplazamientos, nunca los grados.
- `lente` va en milímetros sobre un sensor de 36 mm de ancho (0 usa la `abertura` de las claves, que siempre se conserva).
- `lleva` liga la cámara a un cuerpo de `andares` y `pisada` (0 a 1) agrega un golpe corto hacia abajo y un cabeceo en cada apoyo real (o por distancia recorrida en el piso a pie con `mano`; parada no hay pasos).
- Cada segundo se puede pedir solo o en cualquier orden y siempre da lo mismo. `--sin peso`, `--sin vibracion`, `--sin soporte`, `--sin pisadas` y `--sin lente` los apagan al filmar.

**Caminar.** `andares` hace que un cuerpo camine con sus patas. La persona solo mueve el cuerpo; de ahí salen los apoyos, las rodillas y las
antenas, que llegan tarde. Cada pie queda fijo en su huella mientras sostiene el cuerpo.

```json
"andares": [{ "cuerpo": "Cuerpo", "paso": 15, "alto": 7, "lleva": ["Cabeza"],
  "patas": [{ "tramos": ["Muslo", "Canilla", "Pie"], "cadera": [5, 6, 20], "rodilla": [11, 22, 27], "pie": [22, 30, 1], "grupo": 0 }] }]
```

- Los puntos van con la pata en reposo. `paso` es lo que avanza entre un apoyo y el siguiente; debe caber en lo que miden las patas.
- `suave` (por defecto `false`) amortigua el despegue y la llegada. Cerca de estirar la rodilla cede el cuerpo, hasta el 15 % de la pata más corta.
- `suelo` nombra una pieza o terreno fijo. La planta sigue su altura e inclinación y evita los filos. Sin nombre se usa el piso plano de siempre.
- Pon `grupo` 0 o 1, o bien `fase` en **todas** las patas, desde 0 hasta antes de 1. La fase indica dónde empieza cada pata en el ciclo. `pisa` es la parte del ciclo en el piso, de 0.3 a 0.95. Si falta vale 0.6.
- `formir toma paseo.formir "proponer patas=4 velocidad=400 cadera=30"` sugiere fases y apoyo sin guardar cambios. Cuenta por pares de delante hacia atrás, izquierda y derecha. Usa mm/s y mm. Con Froude de 0.5 o más propone trote o trípode.
- En la orden `andar` usa `suave=si suelo=Piso pisa=0.65` y en cada `pata`, por ejemplo, `fase=0.25`.
- `--revisar` mide las piezas ya puestas: avisa si un pie resbala o se hunde más de 0.1 mm, o si una pata no alcanza. `--sin andar` lo apaga.
- `--toma paseo --recorrido va.png` dibuja sin filmar por dónde va la cámara, la pedida y la real, dónde pisa cada pie y cuándo.
- `--toma paseo --lamina hoja.png --instantes 0,1.5,3` junta esos momentos en una sola imagen, para revisarlos de un vistazo.

**Seguir a otra pieza.** Una regla de una línea calcula un campo con otros, en cada instante. Se escribe con `sigue` y queda en `reglas` de la toma:

```
sigue va Rueda.giro y = grados(camino(Moto) / 310)
sigue va Puerta.giro z = clamp(90 * (1 - dist(Puerta, Visita) / 2000), 0, 90)
```

- Lee los campos de `pista`, el lugar de cualquier pieza y `Pieza.gira`, lo que gira en la toma. Tiene `+ - * /`, paréntesis, `min`, `max`, `clamp`, `abs` y `grados`, que pasa de radianes a grados.
- `dist(Pieza, Otra)` mide entre los centros de sus cajas. `camino(Pieza)` son los milímetros recorridos desde que empieza la toma: nunca baja, así que una rueda no se regresa en una curva. Un salto de una clave `quieta` no cuenta.
- Una regla puede leer a otra, hasta 64 por toma. Un ciclo se rechaza y se dice completo. Un campo con claves no lleva regla.
- `--sin reglas` las apaga. Si una cuenta divide entre cero o no da un número finito, se avisa con el segundo.

**Unir con juntas.** `esqueletos` une piezas rígidas en un árbol de juntas con topes. Sirve para una grúa, un brazo, una lámpara o una cola.
Al girar una junta se lleva todo lo que cuelga de ella.

```json
"esqueletos": [{ "nombre": "brazo", "juntas": [
  { "id": 1, "pieza": "Base", "lugar": [0, 0, 0] },
  { "id": 2, "padre": 1, "pieza": "Brazo", "lugar": [0, 0, 14], "min": [-60, 0, 0], "max": [60, 0, 0], "claves": [{ "segundo": 1, "giro": [45, 0, 0] }] },
  { "id": 3, "padre": 2, "lugar": [0, 0, 54] }],
  "alcanza": [{ "junta": 3, "tramos": 1, "claves": [{ "segundo": 2, "lugar": [0, 20, 48] }] }] }]
```

- Los lugares van en el proyecto, con todo en reposo. Los giros y los topes van en grados alrededor de X, luego Y, luego Z. Sin topes gira libre.
- Entre claves va suave: arranca y termina despacio, y no frena en las de en medio.
- Una junta sin `pieza` marca un punto, como la punta de una cadena.
- `alcanza` dobla los `tramos` que hay antes de la junta para llevarla a cada lugar; sin `tramos` usa todos hasta la raíz. Manda sobre los giros de esas juntas.
- `onda` hace correr una onda de la base de una cadena hasta esa junta. La misma sirve para reptar, nadar, mover una cola o batir un ala: cambian el `eje`, cuántas crestas caben (`ciclos`), cuánto más se mueve la punta (`crece`) y si la ida es más lenta que el regreso (`asimetria`). Se suma a los giros, respeta los topes y la misma `semilla` da siempre lo mismo. En una cadena corta usa `ciclos` de 0.3 o menos: con una cresta entera en tres tramos, unos cancelan a los otros.
- `avanzar SEGUNDO x,y,z` lleva la primera junta sin padre, y con ella el cuerpo entero. Con `suelo=PIEZA` sube, baja y se inclina con esa pieza según lo que hay solo bajo esa junta; el resto del cuerpo queda alineado a ese plano, así que en relieve curvo (cóncavo, convexo) o escalón los tramos traseros pueden hundirse o flotar.
- Una pieza con junta no lleva claves propias ni es parte de un andar.
- `--revisar` avisa si una clave pide más de lo que deja su tope, que nunca se rompe, o si la cadena no llega a su meta. Una pieza que cuelga de otra por una junta no cuenta como suelta en el aire.
- La orden es `esqueleto`, igual en la terminal y para la IA: `formir funcion esqueleto`. `ejemplos/cadena-con-topes.formir` trae las dos formas.

**Piel.** Una pieza puede doblarse con el esqueleto en vez de ir rígida en una junta.

```text
formir hacer mi.formir "esqueleto sube brazo piel Brazo suave=0.3"
formir toma mi.formir "esqueleto sube brazo piel Brazo juntas=1,2 volumen=0.4 detalle=4"
formir hacer mi.formir "esqueleto sube brazo rigida Brazo"
```

```json
"piel": [{ "pieza": "Brazo", "juntas": [1, 2], "suave": 0.3, "volumen": 0.4, "detalle": 4 }]
```

- Sin campos usa todas las juntas, `suave` 0.5, `volumen` 1 y `detalle` 0. `suave` y `volumen` van de 0 a 1. `detalle` no puede ser negativo.
- Una piel nueva lleva `camina`: cada hueso llega a la piel que ve por dentro y de ahí sigue por la superficie, así un brazo pegado al
  cuerpo no jala la cadera. Con `camina=no`, o en un proyecto de antes, se mide en línea recta por el aire.
- La pieza no lleva junta propia, claves propias ni otra piel. Caben 64 pieles por esqueleto.
- En el `.glb` la piel va con su esqueleto, hasta cuatro pesos por punto y una animación por toma, para que el motor la doble en vivo. El motor mezcla en línea recta y aprieta un poco los dobleces: al guardar se dice cuántos milímetros se aparta. Con `grabar=si` va la forma exacta por puntos, sin esqueleto; ocupa más y ya no se dobla en vivo.
- `rigida` la quita. `--revisar` avisa si la piel se estira, se aplasta o se voltea. Un dibujo o material sobre una pieza que se dobla va al procesador.

## Imagen final

Una toma con su nombre en `imagen`, dentro del módulo `pantalla`, se calcula siguiendo la luz: sale de la cámara, rebota y llega a las
lámparas o al entorno. De ahí salen las sombras suaves, el color que rebota, lo oscuro de los contactos y los reflejos.

```json
"imagen": { "abrir": {
  "muestras": 64, "rebotes": 3, "limpiar": 1, "obturador": 0.02,
  "lente": { "apertura": 5, "distancia": 0 },
  "entorno": { "arriba": "#8fa6c8", "horizonte": "#8a8f98", "abajo": "#3a3532", "fuerza": 0.3, "ventanas": [{ "direccion": [0, -1, 1], "ancho": 40, "color": "#bcd2ff", "fuerza": 2 }] },
  "niebla": { "densidad": 0.5, "color": "#ffffff" }, "resplandor": { "fuerza": 0.1, "umbral": 2 },
  "tono": { "exposicion": 0, "contraste": 1.2, "saturacion": 1, "temperatura": 0, "sombras": "#808080", "luces": "#808080" },
  "vineta": 0.2, "grano": 0.05 } }
```

- `entorno.mapa` admite `{"archivo":"estudio.hdr","gira":0,"fuerza":1,"se_ve":true}`. La ruta es relativa al proyecto. La imagen equirrectangular tiene Z arriba y +X al centro. Con `gira` de 90° la luz de +X pasa a +Y. Con `se_ve` en `false` la cámara ve el degradado y el mapa sigue iluminando y reflejándose. Las ventanas se suman en ambos casos.
- Los mapas HDR distintos de la escena pueden ocupar hasta 256 MiB una vez abiertos. Cada punto ocupa cuatro bytes. En el ambiente `espacio` el mapa sigue visible si `se_ve` está activado, pero solo alumbra con la licencia `relleno`.
- Con `FORMIR_ENTORNO=1` se busca la luz del cielo y de las ventanas para reducir el grano. En `imagen`, el tope de brillo por camino vale 8 de fábrica. Con un entorno muy brillante, buscar la luz reparte el aporte entre más caminos y el tope puede recortar menos luz. Por eso la media puede cambiar al activar la búsqueda. Para comparar las medias sin recorte, usa `--sin tope` en ambas tomas.
- Todo se puede omitir y cada efecto se apaga en 0. `--sin lente,grano` los apaga al filmar sin tocar el proyecto, `--muestras` cambia
  la calidad y `--cuadro N` saca uno solo. `--cuadro 10-19` filma esa serie, con ambos extremos.
- `--tarjeta` traza el cuadro en la tarjeta gráfica: Direct3D 12 en Windows y wgpu en Linux. Da la misma imagen, salvo un nivel de
  color en pocos puntos. Si no hay tarjeta, o la escena lleva algo que todavía no sabe, lo hace el procesador y el mensaje final
  dice por qué. `--revisar` lo avisa antes de filmar, con todas las causas y sus piezas: «La toma espacio irá al procesador: polvo de planeta en
  Marte, volúmenes de humo». Es un aviso, no una falla. La lista está en `escena/tarjeta.blood`; un material, un ambiente o un efecto
  nuevo empieza fuera de ella y no se da por terminado hasta que entra. La tarjeta admite las mismas lámparas que una toma,
  las semillas largas y `--sin reparto`. Las estrellas y la nebulosa mantienen el reparto de rayos entre cuadros.
- En una toma o un corto, `--tarjeta` con `limpiar` positivo y al menos dos muestras activa la limpieza en la tarjeta.
  Con capas, el procesador traza las muestras y planifica las franjas. La tarjeta limpia con hasta dos cuadros a cada
  lado de la misma toma. Cada cuadro trazado se guarda en la tarjeta mientras otro lo use, así que en orden se traza una sola vez;
  la nota dice cuántos trazó y cuántos reutilizó. Si no cabe, se traza de nuevo y sale igual. Admite hasta 1920×1080 y 16384 piezas. En Windows hay que generar los programas antes de compilar
  con `sh tarjeta/gpu/generar.sh`. En Linux usa wgpu. Si falla, el mensaje final lo indica y el procesador repite el cuadro.
  Sin limpieza temporal, `--tarjeta` intenta trazar el cuadro en la tarjeta con las limitaciones del trazador de fotos.
- `"luz_propia": 1` deja que las piezas con `luz` en su acabado alumbren a las demás, también a lo mate. Viene en 0: así solo se ven y se
  reflejan en lo que tiene aspereza menor que 0.6. Necesita al menos un rebote. Si la pieza ya lleva una lámpara dentro, quítala o se suman
  las dos. `--sin luz_propia` lo apaga.
  Cualquier pieza, paso, zona o copia ligada alumbra según su área y su brillo. `luz` es el brillo en veces su color: con 1 se ve de su color
  y de ahí sube sin perderlo, hasta 100000. Un letrero chico pide de 5 a 50. Cada punto busca directo una de las caras que alumbran y elige más
  seguido la que más le aporta, así que una pieza chica ya casi no deja grano. El camino es `formir hacer p.formir "material Letrero luz=20"`.
- Con una pieza que alumbra, o con más de 32 luces, soles, lámparas, paneles, piezas, zonas y copias van a una sola lista. Cada punto prueba dos,
  y sale más seguido la que más le aporta. Si una luz titila sin moverse, el reparto conserva su forma. Con planetas o aire, los soles van aparte.
- `niebla.densidad` es cuánta luz se queda en cada metro: a `d` metros pasa `exp(-densidad × d)`. `niebla.alcance` dice hasta cuántos metros
  espesa. Viene en 3, y entonces lo que está más lejos se ve como si estuviera a 3 metros. Con 100, a 10 metros y densidad 0.3 pasa el 3 % de la
  luz. El cielo queda detrás de todo ese aire: con mucho alcance y mucha densidad se tapa. Una toma guardada sin `alcance` no cambia.
- `muestras` son los caminos de luz por punto. Más muestras, menos grano y más tiempo. `limpiar` quita el grano que queda.
- `ruido` reparte las muestras: cada punto empieza con `minimo` y solo siguen los que todavía se equivocan más que esa parte de su
  luz, hasta `muestras`. Por ejemplo, 0.05 acepta un 5 %. En 0 todos llevan las mismas. `--sin zonas` lo apaga y la capa `calculo`
  muestra en claro dónde se calculó más.
- Las muestras de cada punto se reparten: cada una cae donde las anteriores dejaron hueco, en la lámpara, el rebote, el borde y la
  lente. Rinden más si `muestras` es una potencia de 2, como 64 o 128. `--sin reparto` usa números sueltos, para comparar.
- El reflejo de una lámpara se busca desde la lámpara y desde la superficie, y cada camino pesa según qué tan bien la encuentra. Un
  foco dibujado justo detrás de su lámpara ya no se suma otra vez en los reflejos. `--sin reflejos` lo busca solo desde la lámpara y
  `--sin tope` deja pasar los rebotes con muchísima luz; los dos son para comparar.
- `"relieve_lejos": { "fuerza": 1, "puntos": 4 }` pasa a la aspereza el relieve que ya no cabe en un punto de la imagen: una pieza rayada
  brilla igual de lejos que de cerca. Viene apagado. `puntos` va de 2 a 32; con más, menos grano y más tiempo. Se compara con
  `--sin relieve_lejos`, se ve solo con la capa `relieve_lejos` y en la tarjeta sirve con todo menos los planetas.
- `apertura` es el diámetro de la lente en milímetros; `distancia` 0 enfoca a donde mira la cámara. `obturador` va en segundos.
- Con el obturador abierto, `"estelas": 1` reparte el tiempo por muestra. Se apaga con `--sin estelas` o guardando 0.
  [Cómo activarlo y medir las rayas, la memoria y los árboles](ESTELAS.md).
- El mismo proyecto da siempre los mismos cuadros.
- Las vetas, las manchas y el contorno de los ladrillos salen de números de 32 bits, que cuestan menos. Un proyecto hecho antes conserva
  sus vetas con `"dibujo": "antes"` en el módulo `pantalla`, para todas sus tomas: `formir hacer mi.formir "dibujo antes"`, igual por MCP.
  `"dibujo nuevo"` vuelve al de fábrica. `FORMIR_MATERIA_AZAR32=0` pide el de antes sin tocar el proyecto. Los planetas y los materiales
  con historia no cambian. Lo ya filmado de un corto se vuelve a filmar una vez.
- `FORMIR_MATERIA_DERIVADA=1` saca el relieve con una cuenta en vez de tres. Viene apagado: no ganó tiempo.
- En `acabados`, `"dibujo": true` conserva el material del vidrio. Pide `transparencia`. El dibujo tiñe la luz transmitida y la sombra, el relieve
  inclina el reflejo y la aspereza y el polvo varían por punto. Sigue siendo una placa delgada y la luz que pasa sigue recta.
  De fábrica el dibujo del material está apagado. Las imágenes de color y relieve se ven también con el dibujo apagado.
- Una pieza con `transparencia` es un vidrio delgado: se ve a través teñida de su color, refleja más de lado que de frente y su sombra deja
  pasar luz. La luz cruza hasta 15 vidrios seguidos. Con 1 es vidrio limpio. Con menos, el resto queda como una capa opaca. No dobla la luz, así que sirve para ventanas y tapas, no
  para una lupa. En ella no cuentan `metal`, los materiales ni los brillos. Cada placa va como una pieza cerrada y delgada. Sale igual con `--tarjeta`.
  `reflejo` (de 0 a 6, normal 1) sube o quita lo que refleja, `capa` tiñe el reflejo de azul de frente y ámbar de lado, y `suciedad` pone
  polvo, motas y marcas de limpieza que se notan donde pega la luz. Una ventana doble son dos placas separadas. Contra un cielo negro no hay
  casi nada que reflejar: ahí el vidrio se nota por su suciedad y su canto.
- Una pieza con luz propia se ve y se refleja. Con `"luz_propia": 1` y al menos un rebote ya alumbra a las demás; una lámpara de más se suma a esa luz. Sin eso, pon ahí una luz.

**Partículas.** `particulas`, en la imagen de la toma, lleva hasta 16 grupos. `tipo` da los valores de partida: `chispas`, `brasas`, `polvo`,
`viruta`, `nieve` o `lluvia`; lo que escribas en `datos` manda.

```json
"particulas": [{ "nombre": "Esmeril", "alumbra": 1, "datos": { "tipo": "chispas", "emisor": { "lugar": [60, 0, 15] },
  "direccion": [0, -0.4, 0.9], "velocidad": 1150, "por_segundo": 1500, "hasta": 2, "semilla": 5, "suelo": { "z": 0, "rebote": 0.35 } } }]
```

- Son triángulos como los demás: tapan, dan sombra, se reflejan y se enfocan. Salen igual en el procesador y en la tarjeta.
- Con `obturador`, cada una se estira por donde pasa mientras la cámara está abierta y se adelgaza para no dar más luz.
- Las que brillan alumbran con una lámpara por grupo, en el centro de su luz; `alumbra` la gradúa y 0 la quita. Las partículas añaden luces hasta completar ocho entre las suyas y las de la toma.
- `"pieza": "Tornillo"` reparte copias de esa pieza en vez de granos.
- Cada cuadro sale de la semilla y del segundo, no del cuadro anterior.
- `"activo": false` apaga un grupo, `--sin particulas` todos y `--solo particulas` los deja solos sobre negro.
- El polvo y las chispas de la física se dibujan solos: polvo del color de la pieza, chispas según su temperatura. Una lámpara junta las más fuertes y no pasa de ocho luces. `"restos": 0` o `--sin restos` los apaga y la imagen queda igual.
- `--revisar` avisa si no aparecen, si quedan fuera del cuadro, si miden menos que un punto o si son demasiadas.

**Humo, vapor y polvo.** `volumenes`, en la imagen de la toma, lleva hasta 16 formas llenas de aire que se ve: `caja`, `bola` o `cono`, de
`tipo` `humo`, `vapor`, `nube`, `gas` o `nebulosa`. La `niebla` sigue siendo pareja; esto tiene lugar y dibujo.

```json
"volumenes": [{ "nombre": "Hilo", "tipo": "vapor", "centro": [50, 0, 78], "tamano": [26, 22, 120], "densidad": 0.075,
  "dispersion": 0.93, "hacia": 0.3, "escala": 15, "borde": 0.8, "remolino": 1, "mueve": [0, 0, 26], "semilla": 8 }]
```

- La luz choca dentro del volumen, rebota y sigue: de ahí salen los haces, su sombra en las piezas y la sombra sobre sí mismo.
- `densidad` es cuánto tapa por milímetro: 0.01 en 100 mm deja pasar un tercio. `dispersion` 0 es hollín y 1, vapor blanco.
- `hacia` de 0 a 0.95 brilla más a contraluz. `escala` son los mm del dibujo y `mueve`, su velocidad.
- `"activo": false`, `--sin volumenes` y `--solo volumenes` lo apagan o lo dejan solo. `--revisar` avisa si no se ve o si es carísimo.
- De fábrica va en el procesador: con `--tarjeta`, una toma con volúmenes lo dice y usa el procesador. `FORMIR_HUMO_TARJETA=1` lo traza en la
  tarjeta con las mismas cuentas; el grano cambia y la imagen media no. No se junta con `FORMIR_MATERIA_DERIVADA`. `--revisar` lee el mismo
  interruptor; la ventana todavía dice que irá al procesador.
- Con eso encendido, `FORMIR_HUMO_RAZON=1` hace que sus sombras dejen pasar una parte de la luz en vez de todo o nada: quita algo de grano, tarda
  un poco más y no cambia la imagen media. Va apagado de fábrica.

**Fuego y humo simulados.** Para una fogata, una explosión o una columna de humo. Apagado no cambia nada:

```
formir hacer mi.formir "efecto abre fuego encendido=1 z=25 radio=10 combustible=4 semilla=2"
formir hacer mi.formir "efecto abre fuego estorbo centro=0,0,120 medidas=80,80,10"
```

- El aire se calcula en bloques que solo existen donde hay humo, calor o combustible. Sube por calor, gira, se enfría, respeta el `viento` de la
  toma y rodea los estorbos y el piso. Las piezas del proyecto no estorban solas: hay que poner su estorbo.
- `detalle` son las celdas por radio de la fuente: al doble, unas 16 veces más cuentas. `memoria` es el tope; al llegar avisa y sigue.
- Una explosión es una fuente corta, con `hasta` cerca de `desde`, mucho `combustible` y `expande`.
- La toma se simula una vez, a 24 cuadros por segundo, y queda en una carpeta junto al proyecto (`mi.fuego`). Cambiar `densidad` o `brillo` no la
  repite; una toma más larga sigue desde el último cuadro. La carpeta se puede borrar.
- El color de la llama sale de su temperatura. Por ahora solo va en el procesador.

**Aspectos del humo.** Pon `"aspecto": "velo"` en un volumen para una niebla clara, `"tormenta"` para jirones oscuros o `"neon"` para que
brille la parte densa. Las tres opciones conservan el dibujo y su movimiento. Con `--sin aspectos` se vuelve a los valores del volumen.

Puedes guardar tus propios `aspectos` junto a `volumenes` en la imagen de la toma. Los nombres deben ser únicos en esa lista.
Si usas un nombre de fábrica, gana el tuyo.

```json
"aspectos": [{ "nombre": "Ascua", "densidad": 1.5, "corte": 0.3, "suave": 0.4,
  "color": "#c5b9ae", "color_denso": "#473534", "mezcla": 2, "dispersion": 0.7, "hacia": 0.2,
  "brillo": 2, "color_brillo": "#c53010", "brillo_denso": "#ffbf50", "brilla_desde": 0.7, "brilla_hasta": 1 }],
"volumenes": [{ "nombre": "Hilo", "tamano": [26, 22, 120], "densidad": 0.05, "aspecto": "Ascua" }]
```

- La `densidad` del aspecto (de 0 a 1000) multiplica la del volumen. En el ejemplo el tope es 0.075 por mm. Los colores, `dispersion`,
  `hacia` y `brillo` se toman del aspecto.
- El campo, `corte` y `suave` van de 0 a 1. Hasta `corte` el humo es invisible. La densidad sube gradualmente al tope en `corte + suave`.
  Con `suave` en 0 sube de golpe.
- En cada choque, el campo elevado a `mezcla` (de 0.01 a 100) decide cuánto se acerca el `color` a `color_denso`.
- El brillo pasa de `color_brillo` a `brillo_denso` entre `brilla_desde` y `brilla_hasta`, dos valores crecientes del campo.
  Fuera de ese intervalo se apaga.

**Viento.** `"viento": { "va": [900, 0, 0], "rafagas": 0.4, "semilla": 2 }`, en la imagen de la toma, empuja con las mismas ráfagas las partículas
y el dibujo del humo. `va` son mm/s y la ráfaga llega después a lo que está más lejos. `--sin viento` lo apaga.

**Planeta de cine.** Un material `planeta` con `"cine": true` lleva costas, mar que refleja el sol, ciclones y la sombra de sus nubes, con el
detalle que cabe en la imagen: ni parpadea de lejos ni se queda corto de cerca. `--sin planeta` vuelve al de antes. Va solo en el procesador.

**Terreno.** `terrenos`, junto a `tallas`, esculpe un suelo con pasadas de pincel y lo agrega como una pieza más, con luz suave.

```json
"terrenos": [{ "nombre": "Duna", "desde": [-400, -300], "tamano": [800, 600], "celda": 4, "pasadas": [
  { "modo": "subir", "radio": 200, "fuerza": 60, "puntos": [[0, 0], [120, 40]] },
  { "modo": "ruido", "capa": "detalle", "radio": 600, "fuerza": 6, "escala": 40, "semilla": 3, "puntos": [[0, 0]] }] }]
```

- `modo` es `subir`, `bajar`, `alisar`, `aplanar`, `ruido` o `terrazas`, y se aplican en orden. `capa` es `base`, `forma` o `detalle`.
- `paso` es el cuadro de la malla; sin él usa `celda`. Caben 1 000 000 de cuadros. `grueso` lo cierra con paredes y base; sin él es una hoja y no se imprime.

**Ambientes.** `"ambiente": "espacio"` dice dónde pasa la toma, y el motor aplica sus reglas al filmar. Hay `espacio`, `interior` y
`exterior`; sin ambiente no hay reglas.

- En el espacio: el cielo es fondo y nada le hace luz ni sombra; hay un sol de rayos paralelos y sombras duras; nada más aclara el lado
  oscuro, salvo lo que rebota de un planeta o las luces que salen de una pieza; una pieza no le hace sombra a un planeta; las estrellas
  son tenues, y una toma con niebla no se filma. El aire solo se ve en el borde del planeta.
- En interior no hay estrellas y el entorno no pasa a las lámparas. En exterior hay un solo sol y el cielo también alumbra.
- `--toma abrir --ambiente espacio` pone los valores de ese ambiente. `--revisar` dice en una frase qué no cuadra y `--arreglar` lo corrige.
- Para romper una regla a propósito, `--toma abrir --licencia estrellas`, que queda en `licencias`. Las reglas son `fondo`, `sol`,
  `relleno`, `sombras`, `niebla` y `estrellas`.

**Movimiento poco natural.** `--revisar` avisa, y nunca detiene nada, de lo que arranca o frena de golpe (`salta`), una luz que tiembla (`parpadea`),
polvo que cambia de lugar al inclinar la pieza (`desliza`), una cámara que se mueve sin peso (`peso`), pies que patinan (`andar`), una cámara
que entra en una pieza o pasa a menos de 20 mm × `escala` (`atraviesa`), temblor rápido arriba de 3 Hz que mueve más de 1 % del ancho de la
imagen (`tiembla`) y cambios imposibles de lugar, giro o lente entre muestras de 1/120 s (`camara_salta`, sin avisar en cortes con `quieta`).
`--toma abrir --proposito salta,peso,atraviesa,tiembla,camara_salta` calla esas reglas en esa toma. Lo que solo se ve en la imagen lo busca
`formir revisar carpeta`.

**Piezas encimadas o en el aire.** `--revisar` compara solas todas las piezas en 13 momentos de la toma: primero sus cajas y luego sus caras.
Dice cuáles se enciman, cuántos milímetros, en qué segundo y cuánto moverlas; y cuáles no tocan nada que llegue a lo más bajo de la escena.
Un tornillo en su agujero no choca, porque el agujero es hueco. Dentro de una misma talla las partes encimadas se toman como soldadas.

- `--apoyo Nave=flota` la deja en el aire a propósito, `Clavo=unida:Placa` permite que se encimen esas dos y `automatico` lo quita. En una
  toma del espacio las piezas empiezan flotando. Flotar no perdona encimarse.
- `--asentar Libro` separa la pieza lo mínimo, o la acerca a lo más próximo si está en el aire. Nada se mueve sin pedirlo, y se deshace.
- `--callar A,B` esconde ese aviso y `--atender A,B` lo devuelve; con un solo nombre, el de la pieza en el aire.
- `--revision apagada` no revisa esa toma. Todo vive en `imagen.<toma>.revision`, con la `holgura` que se perdona (0.3 mm).

**Luz de escena.** `--luz taller --sujeto Hormiga` cambia las luces de la toma por una principal, un relleno enfrente, un borde detrás y una
para el fondo, según la cámara. Si la escena tiene una lámpara, ella es la principal. Hay `taller`, `estudio`, `noche` y `espacio`, que
deja un solo sol. Son luces normales: se cambian o se quitan. `--revisar` también dice si algo sale quemado, si hay negros sin detalle o si
el sujeto se confunde con el fondo; son consejos y no cuentan como falla.

**Por MCP.** `formir-pantalla proyecto.formir --mcp` da una herramienta, `toma`, con estas mismas órdenes para ese proyecto. No filma ni abre
otros archivos. También admite `--costo` (y `--json`) sin carpeta para medir un cuadro en memoria.

**Costo de un cuadro.** `--toma abrir --costo [--cuadro 0] [--tamano 1280x720] [--muestras N] [--tarjeta] [--json]` explica en qué se va el
tiempo de un cuadro: preparación, trazado, texturas y materiales, sombras, niebla, limpieza, revelado, guardado, esperas y descansos por calor,
más el reparto de pared entre espera a la tarjeta, descanso por calor y procesador, y un consejo por la parte más cara (nunca propone bajar
muestras, resolución ni efectos).

- Con `--costo` apagado el medidor no pide marcas de tiempo ni mide por píxel. Se conservan las opciones de diagnóstico independientes.
- En el procesador se separan trazado, texturas y materiales, sombras y niebla dentro del camino de luz.
- En la tarjeta se usan sus marcas de tiempo de hardware cuando el dispositivo las admite; lo que corre junto en el mismo programa de la tarjeta
  (texturas y materiales, sombras y niebla) se marca como no separable. Vulkan informa tiempo de pared y esperas sin marcas de hardware.
- Sin carpeta, codifica el PNG en memoria para medir `guardado` sin escribir en disco. Con carpeta guarda los cuadros en serie para medir la escritura e informa del último cuadro. `--cuadro 0-1` mide esa serie.
- `--revisar` señala como aviso (sin fallar) configuraciones especialmente caras como muchas muestras fijas sin `ruido`, muchos rebotes o muchos
  puntos de relieve lejano.

**Materiales.** `materiales` da a cada pieza una superficie calculada, sin imágenes: `lisa`, `madera`, `pintura`, `metal`, `pared`, `ladrillo`,
`planeta`, `roca`, `paneles` o `plano`.

**Mundos.** Un material `planeta` con `mundo` genera un planeta entero: la familia dice cómo es, la `semilla` elige uno distinto cada vez y lo
que escribas manda. `"cine": true` conserva el dibujo anterior cuando falta `mundo`. `--sin planeta` vuelve al planeta sencillo.

```json
"materiales": { "Lejano": { "tipo": "planeta", "relieve": 1, "mundo": { "familia": "anillado", "semilla": 7, "anillo": 0.8, "nube": "#f2e3c4" } } }
```

- Familias: `tierra`, `oceano`, `desierto`, `helado`, `volcanico`, `lunar`, `agrietado`, `azufre`, `exotico`, `gaseoso`, `anillado`,
  `gigante_helado`, `nublado`, `asteroide`, `estrella` y `gaseoso_vivo`.
- Perillas: `agua`, `montes`, `crateres`, `grietas`, `hielo`, `vida`, `nubes`, `tormentas`, `turbulencia`, `bandas`, `mancha`, `calina`,
  `lava`, `volcanes`, `ciudades`, `aurora`, `anillo`, `forma`, `largo` y `aire`. Sin escribirlas, o con -1, toca lo de la familia.
- Colores: `mar`, `costa`, `verde`, `seco`, `roca`, `nieve`, `nube`, `brasa` y `color_aire`.
- Las nubes y las tormentas avanzan solas; `ritmo` las acelera y 0 las detiene.
- En un `volcanico`, `lava` dice cuánta hay: ríos por lo bajo y cuencas con costra partida en placas; donde ya se enfrió, queda oscura.
- Un `gaseoso_vivo` es un gas rizado que se enciende: `vida` dice cuánto se riza, `lava` la luz que sube de adentro (color `brasa`) y
  `volcanes` sus relámpagos.
- Un `asteroide` deja de ser bola: su forma sale de la semilla.

**Cielo lejano.** `entorno.cosmos` pone una `nebulosa`, un `velo`, la `via_lactea`, una `burbuja`, unas `alas`, una `mano`, una `bruma` que
llena todo de color, o solo `estrellas`. `entorno.objetos` lleva hasta seis entre `galaxia`, `galaxia_barrada`, `agujero_negro` y `cometa`. También salen de una semilla. `hacia` dice dónde queda su
centro en el cielo; sin él, lo elige la semilla. Se quitan con `--sin cosmos` y `--sin objetos`.
En un `agujero_negro`, `halo` (0 a 10) es el resplandor alrededor y `contraste` (0 a 1) cuánto más brilla el lado del disco que viene
hacia la cámara: 0 deja los dos lados parejos. `ladeo` cerca de 0 lo pone de canto.

Cada cielo elige sus estrellas: `chispas` (cuántas, de 0 a 1), `brillo`, `picos` (lo largo de las puntas) y `tinte` (un solo color).
El agujero negro dobla cada mirada con la gravedad de uno sin giro: el arco, el anillo de luz y el lado más brillante salen de esa cuenta.

```json
"entorno": { "estrellas": 1, "cosmos": { "tipo": "nebulosa", "semilla": 3 }, "objetos": [ { "tipo": "galaxia", "hacia": [0, 1, 0.2], "tamano": 0.3 } ] }
```

```json
"materiales": { "Mesa": { "tipo": "madera", "escala": 60, "otro": "#c79a6b", "desgaste": 0.6, "polvo": 0.2, "relieve": 1, "semilla": 3 } }
```

El color de la pieza es el principal y `otro`, el segundo. `escala` va en milímetros.

**Tela y madera.** Con `"limpio": true` la tela mezcla los lados en las curvas y suaviza los hilos finos según la distancia.
En madera centra una tabla en el origen y apaga la junta lateral donde la superficie casi coincide con ella.
De fábrica está apagado. `--revisar` avisa si el hilo sin filtrar mide menos de tres puntos a 1080 líneas.

**Ladrillo con piezas distintas.** Con `FORMIR_MATERIA_DIBUJO=1`, apagado de fábrica, cada ladrillo tiene su tamaño, tono, ladeo y esquinas,
y el mortero queda a ras en unas partes y hundido en otras. `variedad` va de 0, todos iguales, a 1. Con `esquinas` las hiladas dan vuelta en un muro recto; en una pieza redonda se deja apagado. Para verlo solo usa `--vara Muro`.

**Medios: vidrio lleno, agua y hielo.** De fábrica un vidrio es la placa fina de arriba. Se llena cuando pide algo suyo:

```json
"acabados": { "Lente": { "transparencia": 1, "indice": 1.6 }, "Agua": { "transparencia": 1, "indice": 1.333, "distancia": 40, "prioridad": 1 } }
```

- `indice` dobla la luz. `distancia` dice a cuántos mm se ve el color. `turbidez` y `hacia` la dispersan por dentro.
- Si dos piezas se pisan manda la de más `prioridad`: 2 el vidrio y 1 el agua. En empate, la última. Mete el agua un poco en la pared para que no quede aire.
- Un vidrio de fábrica solo se llena si toca un líquido en algún momento de la toma. Líquido es el simulado, si el vidrio está en `choca`, o una pieza con
  `prioridad` menor que 2. Los demás siguen finos aunque otra pieza de la escena pida volumen.
- Una malla abierta no se llena. Las pistas pueden cambiar todos esos campos.
- La espuma dentro del líquido es aire. Fuera de él se ve blanca.
- Desde el aire, el reflejo lleva la `aspereza` de la pieza; por dentro es liso. Un vidrio apoyado justo sobre algo opaco no deja aire en medio.
- La cámara y las lámparas pueden estar dentro. Con la lente abierta junto a una cara, cada rayo sabe de qué lado nace.
- Caben cuatro medios encimados en un punto; el de menos prioridad se pierde hasta salir. Entre dos rebotes se cruzan hasta 32 caras.

**Recetas.** El material `receta` es un texto de pasos con nombre; el programa no sabe si es un muro o una tela. De fábrica trae `liso` y `ladrillo`.
En `pasos` va solo lo que cambia sobre la de fábrica. `formir hacer muro.formir "receta Muro"` la enseña completa.

```json
"materiales": { "Muro": { "tipo": "receta", "receta": "ladrillo", "escala": 60, "pasos": ["bulto mide=9", "moho = ruido en=cara mide=30 capas=3", "salida alto=alto+0.1*moho"] } }
```

| Operador | Qué da |
| --- | --- |
| `ruido` | Manchas; con tres tamaños en `mide`, vetas. Con `en=celdas.numero`, cuatro suertes por celda: `.a .b .c .d`. |
| `escala` | Una capa de azar con su tamaño, fuerza y semilla. Suma sola a color, aspereza y altura. |
| `celdas` | Hiladas, piedras sueltas o bolas. Da `.borde` en milímetros, `.u .v` y `.numero`. |
| `trama` | Ondas, tejido o líneas. |
| `rampa` | De un valor a otro, suave o recta. |
| `mezcla` | Junta dos: entre, suma, por, menor, mayor, residuo o distancia. |
| `deformar` | Otro lugar donde mirar: movido, girado o agrandado. |

- Un paso también puede ser una cuenta: `cuerpo = 0.2*grano-max(borde,0)`. Van sin espacios. Caben perillas del material (`escala`, `desgaste`, `variedad`…) y `min` `max` `abs` `mod` `distancia`.
- Anillos de un tronco: `radio = distancia(lugar.y,lugar.z)` y `anillo = mod(radio,7)/7`. Sarga: `hilo = cara.x-mod(cara.x,1)`, `hilera = cara.y-mod(cara.y,1)` y `pasa = mod(hilo-hilera,4)`.
- `salida color= aspereza= metal= alto=` cierra la receta. `alto` va en milímetros. Con `mueve=1` las juntas quedan hundidas en la malla, no solo en la luz.
- `pierde` dice cuántos milímetros levanta un paso. Cuando de lejos ya no se ve, eso pasa a la aspereza.
- Al borrarse de lejos, un ruido u onda deja lo que variaba. Las rampas y mezclas lo usan para dar su tono medio, así unas manchas no desaparecen al alejarse. Supone que dos
  pasos distintos no van de la mano: si `t` y `b` salen del mismo ruido por caminos distintos, el promedio falla. `promedia=0` en la salida lo apaga; `ladrillo` lo lleva apagado para dar lo mismo que el material de siempre.
- La pendiente del relieve sale en la misma pasada que la altura. En un salto recto (`mod`, el número de una celda) es 0: para que un filo se vea, usa una rampa. `FORMIR_RECETA_JUNTA=0` la mide entre tres puntos.
- Antes de trazar se calcula lo constante, se junta lo repetido y se quita lo que no llega a la salida. Caben 64 pasos ya simplificados.
- La luz que rebota lejos usa el promedio de la receta. Procesador y tarjeta hacen las mismas cuentas.
- **Tres escalas.** Con una sola medida se nota el repetido. Pon mancha, dibujo y grano, y usa su nombre en otros pasos si quieres mezclar colores:
  `"mancha = escala mide=45 semilla=11 color=0.02 alto=0.2"`, `"dibujo = escala mide=8 …"`, `"grano = escala mide=0.85 …"`. `color`, `aspereza` y `alto` (mm) dicen cuánto cambia cada uno; `fuerza=0` la quita.
  El grano que ya no cabe en un punto se apaga poco a poco y pasa a la aspereza. Cada pieza lleva otro azar según su nombre; `pieza=0` lo quita. Desde 256 piezas se reparten 256 variantes.
  `--revisar` avisa si una escala mide menos de dos puntos o más que la pieza. Ejemplo con hierro, concreto, pintura y madera: `pantalla/tres-escalas.formir`.
- `campos receta` dice qué lleva cada paso. Todavía no va en vidrio ni, en la tarjeta, con humo, líquidos o vidrio lleno: esa toma se hace en el procesador y `--revisar` lo dice.

**Pintura que salta en los filos planos.** Con el mismo interruptor, `pintura_descascarada` reconoce las caras angostas entre dos aristas vivas:
si las aristas salen, es un filo y se pela antes; si entran, es un rincón y junta polvo. Cuenta entero hasta 0.04 de `escala` de ancho y nada desde el doble.
`etapas.usar` dice cuánto. Una arista viva sin bisel no se pela.

**Concreto y tierra.** Ambos traen color y acabado propios. Con `escala` 50 se ven a tamaño natural. Los controles siguientes admiten de 0 a 1.

| Control | Valor inicial | Efecto |
| --- | --- | --- |
| `humedad` | 0.35 | Oscurece las manchas y reduce su aspereza en ambos materiales. |
| `poros` | 0.65 | Densidad de burbujas en el concreto. |
| `cimbra` | 0 | Marca juntas de molde en el concreto. En 0 no hay juntas. |
| `piedras` | 0.5 | Densidad de piedras en la tierra. |
| `desgaste` | 0 | Desportilla los filos del concreto o aplana los terrones. |

```json
"materiales": { "Muro": { "tipo": "concreto", "cimbra": 0.6 }, "Suelo": { "tipo": "tierra", "humedad": 0.7 } }
```

Para medir cada superficie a 0.07 mm por punto usa `--vara Muro --lado 128 --mide 8.96` o `--vara Suelo --lado 128 --mide 8.96`.
Con `FORMIR_MATERIA_LADOS=1` se suaviza el cambio de cara en pared, tierra y concreto sin juntas.
Con `FORMIR_MATERIA_PUNTO=1` los materiales con historia promedian los detalles más finos que un punto. Ambos interruptores vienen apagados.

**Materiales con historia.** `acero_torneado`, `aluminio_fresado`, `pintura_descascarada`, `hierro_fundido`, `madera_de_banco` y `goma` se
calculan paso por paso: la pieza se fabrica, se pinta, se usa y envejece. La raya cruza la pintura, asoma el metal y solo ahí se oxida.

```json
"materiales": { "Caja": { "tipo": "pintura_descascarada", "tinta": "#1f6f8b", "etapas": { "fabricar": 1, "pintar": 1, "usar": 0.5, "envejecer": 1 } } }
```

- Cada etapa va de 0 a 1. Deja una sola encendida para ver qué pone; con las cuatro en 0 queda el material de fábrica, igual que con
  `--sin procesos`.
- Traen su propio color y acabado: el color de la pieza no los cambia. `tinta` es el color de la pintura o del anodizado. `escala` 50 es el
  tamaño real, `eje` es el del torno o de la veta, y `polvo` agrega más.
- `--revisar` dice si se pidió algo que ese material no usa. Por ahora los calcula el procesador.

**Brillos propios.** `brillos` cambia cómo refleja una pieza: `cepillado`, `raso`, `tela` o `cera`. Va aparte de su material y se suman.

```json
"brillos": {
  "Perilla": { "tipo": "cepillado", "hilo": 0.8, "eje": [0, 0, 1], "vuelta": true },
  "Vela": { "tipo": "cera", "alcance": [3, 1.5, 0.8] },
  "Forro": { "tipo": "raso", "tono": "#ffe9d0", "parte": 0.6 },
  "Funda": { "tipo": "tela", "parte": 0.4, "barniz": 0.2 } }
```

- `fuerza` va de 0, apagado, a 1. `--sin brillos` los apaga todos y la capa `brillos` deja ver solo la luz de esas piezas.
- `cepillado` estira el reflejo a lo ancho del `hilo`, que corre hacia `eje` o, con `vuelta`, lo rodea. Solo cuenta donde hay metal.
- En `raso`, `tono` es el color del reflejo y `parte`, cuánta luz se lleva; en `tela`, `parte` es la pelusa que brilla de canto.
- En `cera` la luz entra por un punto y sale por otro de la misma pieza. `alcance` son los milímetros que caminan el rojo, el verde y el azul.
- En el brillo `tela`, `tinte` va de 0 (solo `tono`, de fábrica) a 1 (lo tiñe el color local sin oscurecerlo por su intensidad).
- La cera no lleva barniz. En los demás brillos, `barniz` pone encima una capa transparente de esa aspereza. En negativo no lleva.
- Por ahora los calcula el procesador.

**Fibras.** `fibras` siembra pelo, melena, pasto o felpa en una pieza. Cada una lleva hasta 16 grupos con nombre.

```json
"fibras": {
  "Bicho": [{ "nombre": "melena", "en": "Cuello", "cantidad": 40000, "largo": 60, "raiz": 0.09, "punta": 0.03,
    "peina": ["nuca"], "acostado": 0.7, "caida": 0.4, "mechones": 200, "color": "#5a3a22" }] }
```

- `en` es un paso, una parte o una zona; `Cuello.arriba` deja solo lo que mira hacia allá. Vacío es toda la pieza.
- Se acuestan hacia `direccion` o siguen las líneas de `peina`. Sin nada, salen derechas. Rodean la pieza en vez de atravesarla.
- El proyecto guarda solo estos datos. Al dibujar se arman unas mil guías y cada fibra se calcula de ellas; la misma `semilla` da las mismas.
- El reflejo sigue a Marschner (2003), d'Eon (2011) y Chiang (2016): la luz rebota, atraviesa o da vuelta adentro. `aspereza` baja brilla más.
- `--sin fibras` las quita. `formir campos fibras` da los rangos.
- Por ahora solo salen en el render del procesador, no en la ventana, el juego ni al exportar. No siguen a la piel ni a la tela. El pelo muy claro
  necesita más `rebotes` para verse igual de claro.

**Medir un material.** `--vara Caja` da una tabla de su material: si se repite y cada cuánto, si su color y su brillo son creíbles, si el
color acompaña al relieve y cuánto detalle tiene a cada tamaño. `--vara Caja,Tapa` compara dos; `--lado` son los puntos del cuadro, `--mide`
sus milímetros y `--json` lo da para otro programa. Un tejido o un torneado se repiten porque así son: el número solo dice cuánto.
`--revisar` avisa si uno que no debería se repite; `revision.materiales` en `false` lo calla.

**Tallas.** Cada parte de `tallas` lleva `puntos` para envolver un bloque o `perfil` para estirar un `contorno` de pares x, y con
`huecos` opcionales. El `grueso` se reparte a ambos lados de `centro`, la cara mira hacia `eje` y `gira` va en grados.
El `bisel` de la parte recorre las dos caras y los huecos. En lugar de las orillas puedes dar `engrane` con `dientes` (3 a 200),
`radio` exterior, radios de `raiz` y `agujero`, y `rayos` (0 para disco). La raíz y los anchos `ancho_rayo`, `ancho_aro` y
`ancho_cubo` se calculan si faltan. `formir-pantalla proyecto.formir perfiles.3mf` o `perfiles.stl` guarda solo las partes con perfil.

## Piezas que se mueven

Para saber qué toca un rayo, las piezas quietas comparten un árbol de cajas y cada una que se mueve lleva el suyo. Entre un cuadro y
otro solo se ajustan los de las piezas que se movieron. La imagen es la misma, byte por byte, que con un solo árbol rehecho cada vez;
`--sin arboles` vuelve a ese modo para comparar.

## Capas

Si la toma tiene imagen final, `--capas` guarda también las partes del cuadro en la misma carpeta.

```
formir-pantalla proyecto.formir --toma abrir salida --cuadro 12 --capas directa,rebotes
formir-pantalla proyecto.formir --toma abrir salida --capas todas
```

La primera orden escribe `cuadro-0012.png`, `cuadro-0012-directa.png` y `cuadro-0012-rebotes.png`.
La segunda guarda todas las capas de cada cuadro.

- `directa` es la luz de las lámparas en la primera superficie. `rebotes` recoge lo que llega después, incluidos los reflejos.
- `niebla` incluye el aire de los planetas. `emision` es la luz propia que ve la cámara y `fondo`, el entorno que ve directamente.
- Esas cinco capas suman la luz lineal del cuadro antes de limpiar y revelar. Cada PNG lleva la curva de tono de la toma,
  así que sumar los PNG ya revelados da otro resultado.
- `sombras` muestra la luz directa que taparon las piezas. `resplandor` muestra el halo que se añade después de limpiar.
- `color` es el color del material sin iluminación.
- `profundidad` va del blanco en la superficie más cercana del cuadro al negro en la más lejana. `normales` guarda
  las direcciones X, Y y Z en rojo, verde y azul, con cada componente en `0.5 + 0.5 n`.
- `aspereza` va del negro, un espejo, al blanco, mate. `relieve_lejos` es lo que le sumó el relieve que ya no se distingue.
- `brillos` es la luz de las piezas con un brillo propio; lo demás queda negro.
- `objeto` da un color fijo a cada pieza. `profundidad`, `normales` y `objeto` usan la primera muestra de cada punto y dejan el fondo negro.

**EXR.** `--toma cae salida --exr` guarda también `cuadro-0012.exr` junto al PNG. Lleva la luz lineal antes del revelado, en canales `R`, `G` y `B` de 32 bits. Con `--capas`, cada capa pedida suma `nombre.R`, `nombre.G` y `nombre.B`. El PNG no cambia.

```sh
formir-pantalla ejemplos/roca-cae.formir --toma cae salida --cuadro 12 --exr
formir-pantalla ejemplos/roca-cae.formir --toma cae salida --cuadro 12 --exr --capas directa
```

- Pide una toma con imagen final y una carpeta. No va con `--giro`, `--recorrido` ni `--lamina`. `--costo` con `--exr` también pide carpeta.
- Si esa ruta de la tarjeta no tiene la luz lineal, falla y lo dice.

## Cómo se apoya una textura

- `mide` dice cuántos milímetros cubre la imagen de lado a lado; de ahí se repite. Un ladrillo mide lo mismo en una pieza chica, en
  una grande, en una pared plana y en una torre redonda. El alto sigue la proporción de la imagen.
- En una cara plana la imagen queda derecha, con lo alto hacia Z. En un cilindro o un agujero se enrolla, y la unión queda atrás. Para
  que ahí no se note, usa un `mide` que quepa un número entero de veces en la vuelta.
- En una barra sigue el recorrido: lo ancho da la vuelta y lo alto va a lo largo, sin cortarse en las curvas. Por fuera de una curva se
  estira y por dentro se junta, como una manguera que se dobla. La unión queda atrás si la barra empieza parada, y abajo si empieza
  acostada. En una barra rectangular la imagen dobla en las aristas, y la unión queda en una de las de atrás o de abajo.
- Las demás curvas, como un redondeo, siguen a la cara plana a la que más se parecen: la imagen se estira hasta 1.7 veces y puede
  cortarse donde cambia de cara.
- El color multiplica a la imagen, y solo cuenta el que se pide con el mismo nombre que ella; sin él, se ve tal cual. Un paso con
  `{}` no lleva la textura de su pieza.
- Las imágenes son PNG o JPEG, están en la carpeta del proyecto y tienen topes: 4096 puntos por lado, 64 MB cada una y 256 MB juntas.
  Un proyecto puede venir de otra persona, así que la imagen no puede estar fuera de su carpeta ni llegar por un enlace.
- El relieve es un mapa de normales como los de glTF, con lo alto en verde. Los hechos para DirectX lo traen al revés.

- En la imagen final del procesador se leen color y relieve con el mismo apoyo del giro. Cada triángulo guarda dos gradientes
  y dos constantes en los ejes de su pieza. Sus hijos heredan el apoyo. Al doblarse una tela o un cuerpo blando, se vuelven
  a ajustar los gradientes a las esquinas nuevas con las coordenadas en reposo.
- El color se multiplica en luz lineal después del material y de la pintura del terreno, igual en la vista y en los rebotes.
  Un relieve sin imagen de color no cambia el color. El relieve se combina con el del material mediante normales reorientadas (RNM).
  La longitud perdida al promediar normales se convierte en aspereza. Tras esa mezcla la normal no queda bajo la cara.
- El ancho del cono suma en cada tramo la distancia por la apertura. Nace con el ángulo de un punto de la cámara.
  Al reflejarse añade en cuadratura el doble de la aspereza al cuadrado, hasta una pendiente de 1. El nivel es el logaritmo
  en base dos del ancho en puntos de textura y se mezclan los dos vecinos. De canto las muestras ya recorren la dirección larga.
- Cada toma admite `memoria_texturas` dentro de su entrada de `imagen`, de 16 a 4096 MB. De fábrica son 512 MB.
  Se cuentan cuatro bytes por punto con todos los niveles, una vez por archivo y uso; la altura, la aspereza y el metal del
  mismo archivo comparten copia. Los archivos no tienen tope de peso: se respeta la RAM libre menos 512 MB. `--sin relieve` no cuenta el relieve.
  Si faltan megas, la toma se detiene antes de abrir los píxeles. Al exportar o preparar el juego no se abren los niveles.
  `--revisar` estima la escala y la resolución a 1080 líneas en trece instantes por toma. La vista de luz reutiliza los mapas
  y deja solo los niveles que caben en 256 puntos.
- `--capas textura,nivel` muestra el color sin teñir y el nivel en gris, de negro para 0 a blanco para 12. Con dos mapas se
  muestra el nivel del color. `--sin texturas` apaga ambas imágenes.
- Con `--tarjeta`, el color, el relieve, la aspereza, el metal, la imagen sin repetición y las capas de material salen igual que en el procesador.
  Todavía van al procesador, y el aviso lo dice, el relieve con fondo, las imágenes o capas sobre vidrio o agua, las imágenes en una pieza que se dobla
  y las tomas que además llevan humo o líquidos. Las imágenes ocupan lo mismo en la tarjeta que en la RAM: si no caben dejando 512 MB libres, sigue el procesador.

## Figuras

Una figura son bolas, cajas y barras que se funden unas con otras como si fueran de barro: un personaje, una planta, una piedra. Va en
`figuras`, en los datos de `pantalla`, y **nunca se imprime**: no pasa por el motor y el STL y el 3MF salen igual con ella o sin ella.
El ejemplo es `ejemplos/pato.formir`.

```json
"figuras": [{ "nombre": "Pato", "z": 4, "suave": 10, "partes": [
  { "nombre": "cuerpo", "tipo": "bola", "medidas": { "ancho": 56, "fondo": 40, "alto": 34 }, "z": 15 },
  { "nombre": "cola", "tipo": "barra", "medidas": { "diametro": 16, "punta": 4 }, "puntos": [[-18, 0, 20], [-32, 0, 31]] },
  { "nombre": "panza", "tipo": "caja", "modo": "quitar", "medidas": { "ancho": 90, "fondo": 90, "alto": 20 }, "z": -20, "suave": 0 }
] }]
```

| Parte | Medidas | Dónde va |
|---|---|---|
| `bola` | `diametro`, o `ancho`, `fondo` y `alto` si va estirada | `x`, `y`, `z` es su centro |
| `caja` | `ancho`, `fondo`, `alto` y, si se quiere, `radio` para redondearla | se apoya en `z`, como en las piezas |
| `barra` | `diametro` y, si se quiere, `punta`: el diámetro al final | por sus `puntos`, con las puntas redondas |

- `suave` es de qué tamaño es la zona donde se funden, en milímetros. Con 0 se juntan con un quiebre. Cada parte puede llevar el suyo.
- Las partes se aplican en orden. `quitar` también se funde: deja la orilla del hueco redondeada.
- `detalle` es cada cuántos milímetros se mira la forma; sin él, una parte de 80 de su lado mayor. Un filo se ve redondeado a ese tamaño y
  algo más delgado que eso puede no salir.
- El color, el acabado y la textura se piden igual que en una pieza: `Pato` o `Pato/pico`. El cambio de color sigue la forma.
- Con `--choque`, cada parte que une lleva su caja o sus cilindros. Lo que se quita se ignora.

## Cómo leen los juegos los cuerpos de choque

glTF 2.0 no trae física. Se usan `OMI_physics_shape` y `OMI_physics_body`, de Open Metaverse, porque Godot las lee sin instalar nada.
La propuesta de Khronos, `KHR_physics_rigid_bodies`, sigue en borrador. Quien no las conoce abre el archivo igual y ve nodos vacíos
llamados «Placa choque 1»; en Unity hay que ponerles su `BoxCollider` a mano o con un script.

- Los cortes con caja y el vaciado de una caja se respetan. En un cilindro, solo si la caja lo atraviesa de lado a lado. Los agujeros redondos, los acabados y el texto se ignoran, y la orden avisa
  si así se tapa un hueco grande.
- Las versiones de lejos van en archivos aparte: la extensión que las junta en uno, `MSFT_lod`, casi nadie la lee. No llevan choques.

## De otros

El código de `pantalla/` es propio. Lo que se tome de otro proyecto va en `AVISOS.md` con su licencia, archivo y commit.

### Lente y desglose

En una toma con imagen final, por línea, en hacer o por MCP, prueba

```
efecto mesa lente apertura=8 distancia=140 aspas=6 anamorfico=0.8 respiracion=0.08 distorsion=0.04 aberracion=0.01 halo=0.3 destello=0.7 exposicion=-0.5 sol=0.4 sombra=-0.2
biblioteca guardar tipo=lente de=mesa nombre=nocturno
biblioteca usar nocturno en=otra
```

Las medidas son milímetros. Con cero aspas la pupila es redonda, con 3 a 16 es poligonal.
El valor anamórfico estrecha la pupila horizontalmente. Un paso de exposición duplica la luz.
Sol y sombra ajustan la temperatura de la luz directa de las lámparas y del resto, respectivamente.
El halo y las rayas necesitan luces intensas. El revelado óptico es común a los dos trazadores.

```
formir-pantalla sala.formir --toma mesa salida --cuadro 12 --capas desglose --exr
```

El desglose traza en el procesador. Suma en el EXR los canales de sol, puntos, cielo, propias,
niebla, humo e indirecta para recuperar RGB lineal. El limpiador reparte el resultado según
la proporción de cada origen por canal. En un punto sin señal asigna el relleno a indirecta.
Gris es una vista del relieve con iluminación neutra y materiales muestra el color de superficie.
Gradada, brillo y lente son vistas del revelado. No se suman. En MCP, agrega
`"--capas", "desglose"` al pedido de un PNG para guardar las vistas a su lado.
