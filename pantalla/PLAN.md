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

  Un acabado lleva `metal`, `aspereza`, `transparencia` y `luz`, de 0 a 1; lo que no dice queda como plástico mate. El de un paso
  reemplaza completo al de su pieza.

## Las primeras cinco partes

1. **`.glb` para juegos** (hecha). Un nodo por pieza, color por pieza o por paso, normales suaves y meta de triángulos. Va primero
   porque alimenta a todo lo demás: Unity (con su paquete glTFast), Godot, Blender, Bitey, Systole y Retina leen este formato.
2. **La vuelta en imágenes** (hecha). Un cuadro por archivo, siempre igual, y la orden de ffmpeg para el video. Sirve para enseñar una
   pieza sin abrir nada más.
3. **Versiones de lejos y cuerpos de choque** (hecha). `--lejos 2` guarda dos archivos más, cada uno con dos quintos de los triángulos
   del anterior. `--choque` agrega cajas y cilindros para la física del juego; salen de los pasos: un cilindro ya se sabe cilindro.
4. **Materiales** (hecha). Metal, aspereza, transparencia y luz propia por pieza o por paso, solo con lo que glTF 2.0 ya trae, para que
   se vean igual en todos lados. La transparencia es sencilla: se ve a través, sin doblar la luz como un vidrio de verdad. Las
   imágenes del giro llevan solo los colores.
   **Texturas** (hecha). Una imagen de color y otra de relieve, por pieza o por paso, dentro del `.glb`.
5. **Movimiento.** Bisagras, ruedas y tapas que giran o corren, guardadas como animación en el `.glb` y en los cuadros. Va después de
   F5, que dice cómo se unen las piezas.

## Cómo se apoya una textura

- `mide` dice cuántos milímetros cubre la imagen de lado a lado; de ahí se repite. Un ladrillo mide lo mismo en una pieza chica, en
  una grande, en una pared plana y en una torre redonda. El alto sigue la proporción de la imagen.
- En una cara plana la imagen queda derecha, con lo alto hacia Z. En un cilindro o un agujero se enrolla, y la unión queda atrás. Para
  que ahí no se note, usa un `mide` que quepa un número entero de veces en la vuelta.
- En una barra sigue el recorrido: lo ancho da la vuelta y lo alto va a lo largo, sin cortarse en las curvas. Por fuera de una curva se
  estira y por dentro se junta, como una manguera que se dobla. La unión queda atrás si la barra empieza parada, y abajo si empieza
  acostada.
- Las demás curvas, como un redondeo, siguen a la cara plana a la que más se parecen: la imagen se estira hasta 1.7 veces y puede
  cortarse donde cambia de cara.
- El color multiplica a la imagen, y solo cuenta el que se pide con el mismo nombre que ella; sin él, se ve tal cual. Un paso con
  `{}` no lleva la textura de su pieza.
- Las imágenes son PNG o JPEG, están en la carpeta del proyecto y tienen topes: 4096 puntos por lado, 16 MB cada una y 64 MB juntas.
  Un proyecto puede venir de otra persona, así que la imagen no puede estar fuera de su carpeta ni ser un enlace a otra.
- El relieve es un mapa de normales como los de glTF, con lo alto en verde. Los hechos para DirectX lo traen al revés.

## Cómo leen los juegos los cuerpos de choque

glTF 2.0 no trae física. Se usan `OMI_physics_shape` y `OMI_physics_body`, de Open Metaverse, porque Godot las lee sin instalar nada.
La propuesta de Khronos, `KHR_physics_rigid_bodies`, sigue en borrador. Quien no las conoce abre el archivo igual y ve nodos vacíos
llamados «Placa choque 1»; en Unity hay que ponerles su `BoxCollider` a mano o con un script.

- Los cortes con caja y el vaciado de una caja se respetan. Los agujeros redondos, los acabados y el texto se ignoran, y la orden avisa
  si así se tapa un hueco grande.
- Las versiones de lejos van en archivos aparte: la extensión que las junta en uno, `MSFT_lod`, casi nadie la lee. No llevan choques.

Más adelante, formas orgánicas (uniones suaves y subdivisión) como piezas solo de `pantalla`, que nunca se ofrecen para imprimir.

## Qué se escribe y qué se usa de otros

| Necesidad | Quien mejor lo resuelve hoy | Aquí | Por qué |
|---|---|---|---|
| Llevar piezas a un juego | FORMIR3D | **Se escribe** | Solo FORMIR3D sabe qué paso hizo cada cara |
| Menos triángulos, niveles de lejos | Bitey, `simplify` (MIT) | **Se escribe** | El suyo adivina los filos por las normales; aquí se conocen, y la pieza queda cerrada |
| Cuerpos de choque | Systole, Box2D y su `bbox3d` (MIT) | Se exportan | La física la corre el motor del juego. Para piezas reales ya está MuJoCo |
| Uniones suaves (SDF) | bloodshot (MIT); Bob, `smooth_add` (MIT) | Después | Sirve para figuras, no para piezas; pierde caras y nombres |
| Subdivisión | bloodshot, Bob (MIT) | Después | Igual: solo en piezas de `pantalla` |
| Materiales y texturas | Bob y bloodshot (MIT) | Se escribe lo básico | glTF ya define metal y aspereza; pintar texturas es de otra herramienta |
| Esqueletos y personajes | Bob, `rig` (MIT); Blender | Se deja fuera | Una bisagra es un giro; un personaje necesita otro editor |
| Imagen realista | Retina (MIT, pide NVIDIA con trazado de rayos); Bob (MIT, procesador) | Se usa al lado | Los dos leen el `.glb`. Escribir otro trazador no ayuda a diseñar |
| Video 2D, letras y montaje | bloodshot (MIT; en Windows es experimental) | Se deja fuera | Es un programa de edición completo; de aquí salen sus cuadros |
| Correr el juego | Bitey o Systole (MIT), Unity, Godot | Se deja fuera | Ya cargan `.glb`, tienen ventana, sonido y controles |
| Suite tipo Blender | blender-blood (sin licencia, solo macOS) | Se deja fuera | Sin licencia no se copia nada |
| Mundos hechos con código | blood-world (sin licencia) | Se deja fuera | Es un juego, no una biblioteca. Idea general: una pieza repetida, con pocos triángulos |

**Conclusión:** FORMIR3D no necesita otro motor de juegos ni otro trazador. Le conviene hacer bien el puente, y lo que solo ella sabe.

**LYRK**, el lienzo de diseño de juegos, se puede encontrar aquí en dos puntos: mostrar un `.glb` en una tarjeta, y que su paquete de
Unity lo copie al proyecto. Bastaría el archivo: ninguna de las dos necesita conocer a la otra.

El código de `pantalla/` es propio. De los demás se leyeron las ideas; si algún día se porta algo, va a `AVISOS.md` con su licencia,
archivo y commit.
