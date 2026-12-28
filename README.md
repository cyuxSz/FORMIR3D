<img src="visor/recursos/icono.svg" alt="Logo de FORMIR3D: una hormiga inclinada" width="96">

# FORMIR3D

Constructor 3D para piezas y dispositivos: carcasas, soportes y partes que se imprimen. Está escrito en
[Blood](https://github.com/anomalyco/blood) 0.0.24 y se encuentra en desarrollo. Tiene una ventana para ver las piezas de
ejemplo, abrir proyectos y cambiar sus medidas. Se pueden agregar piezas y pasos en la ventana o con `formir --editar`.

## Qué hace hoy

- **Formas:** cajas, cilindros, cajas redondeadas, torneado y perfiles 2D con líneas, arcos y huecos.
- **Barras:** redondas o rectangulares, por los puntos que digas y con esquinas en curva: asas, ganchos, conductos y canaletas.
- **Torneados:** perillas, tapones y rodillos desde un perfil de radios y alturas.
- **Cortes:** unir, restar e intersectar piezas.
- **Tornillos:** agujeros M2, M2.5, M3 y M4 con paso, avellanado, cabeza cilíndrica, tuerca o inserto.
- **Bordes:** bisel y redondeo de aristas rectas, de la boca de un agujero o avellanado, del pie de una torre, de un arco
  suelto o de todo el contorno de una cara.
- **Vaciado:** pared pareja en piezas sin entrantes, con las caras que quieras abiertas.
- **Armar:** las piezas encajan por sus puntos de unión y se dice dónde chocan, cuánto, y qué holgura tienen.
- **Bloques para imprimir:** caja con tapa y broche, torre de tornillo, hueco de USB y rejilla. Se agregan como pasos normales.
- **Texto:** en relieve o grabado, con ñ, acentos, letras con rabillo (Ą, Į) o que se tocan (Ąj) y el espacio entre letras que pide la fuente.
- **Referencias:** una cara o arista se puede volver a encontrar después de otros cortes; si ya no existe o hay duda, avisa.
- **Ventana:** lista de piezas, vista 3D con rejilla en milímetros, medidas, vistas fijas y exportación. Abre, cambia y guarda proyectos.
- **Archivos:** STL y 3MF en milímetros, y GLB en metros. En un proyecto, el 3MF lleva cada pieza aparte con su nombre.
- **Física:** caída, choques, roce y masa de las piezas con MuJoCo. Se simula una vez y queda como movimiento en el proyecto. Los resultados son estimados.
- **Juegos y video:** un `.glb` con color, material y textura por pieza, superficies lisas, versiones ligeras para lejos y cuerpos de choque,
  o la vuelta completa en imágenes. También figuras que se funden como barro, que solo se ven y no se imprimen.

## La ventana

```
┌───────────────────────────────────────────────┐
│ FORMIR3D   pieza abierta              paneles │
├──────────┬───────────────────────┬────────────┤
│ Piezas   │ Vista 3D              │ Propiedades│
│          │                       │  Medidas   │
│          │                       │  Vista     │
│          │ ejes             nota │  Exportar  │
└──────────┴───────────────────────┴────────────┘
```

| Ratón, dentro de la vista | Qué hace |
|---|---|
| Arrastrar una flecha X, Y o Z | Mueve el paso elegido o la pieza si no se eligió paso |
| Arrastrar un punto de barra | Mueve ese punto en el plano de los dos ejes más visibles |
| Izquierdo o central fuera de esos controles | Gira |
| Derecho, Mayús + izquierdo o Mayús + central | Mueve |
| Rueda o Ctrl + central | Acerca y aleja |
| Doble clic | Encuadra la pieza |

| Tecla | Qué hace |
|---|---|
| `1` `3` `7` | Frente, derecha y arriba; con `Ctrl`, la vista opuesta |
| `2` `4` `6` `8` | Gira 15° |
| `Inicio`, `.` o `Ctrl+0` | Encuadra la pieza |
| `C` | Pone o quita el corte |
| `T` `N` | Oculta o muestra Piezas y Propiedades |
| `Ctrl+N` | Crea un proyecto con una caja; pide dónde guardarlo |
| `Ctrl+O` | Abre un proyecto |
| `Ctrl+S` | Guarda el proyecto abierto; sin proyecto, la pieza en STL, 3MF o GLB |
| `Ctrl+E` | Con un proyecto abierto, exporta en STL, 3MF o GLB |
| `Ctrl+Z` `Ctrl+Y` | Deshace y rehace un cambio del proyecto |
| `Esc` | Cancela el arrastre o suelta la selección |
| `Supr` | Borra el paso o la pieza elegidos; dentro de un campo, texto |

Con un proyecto abierto, la lista muestra sus piezas y sus pasos, y las medidas de lo elegido se pueden escribir.
Debajo de la lista se agregan piezas, cajas, cajas redondeadas, cilindros, barras redondas o rectangulares y torneados.
Elige **Unir** o **Quitar** antes de agregar el cuerpo. En Propiedades, pulsa el número del punto o pasa con **<** y **>**.
**+ Punto** inserta después del elegido y **− Punto** lo borra. Los campos del perfil son radio y altura.

Al arrastrar, la marca y las medidas anticipan el cambio en milímetros. El salto es de 1 mm o de 0.1 mm con Mayús.
Soltar aplica el cambio y se deshace de una vez. Perder el ratón cancela el cambio. Los acabados se quedan en su sitio.

Un clic junto a una arista muestra las dos caras que separa. **Bisel** y **Redondeo** trabajan esa arista.
Para cambiar la lista, elige el acabado, pulsa otra arista y usa **Agregar o quitar arista**. También puedes quitar una
desde la lista del acabado. Lejos del borde se elige la cara. Dos clics en caras o esquinas permiten medir.

Un agujero para tornillo, un texto,
un redondeo, un bisel o un vaciado van en la cara elegida con un clic; sin cara, el agujero y el texto van arriba. Un paso del que depende otro no
se borra hasta quitar ese otro. Si hay cambios sin guardar, la ventana pregunta antes de cerrar o de abrir otro.

La tira **Opacidad** deja ver a través de la pieza elegida o, sin nada elegido, de todas. Se elige igual que siempre: la cara
más cercana, aunque sea transparente.

La tira **Corte**, sobre la vista, parte la pieza con un plano en X, Y o Z para ver por dentro: el deslizador lo mueve y el
último botón quita el otro lado. La sección se ve rayada. Lo cortado no se puede elegir, y cortar no cambia lo que se guarda.

Para abrir en una pieza (1 a 17), una vista (`frente`, `derecha` o `arriba`), un corte (`x`, `y` o `z`), hasta
2,000 copias y una opacidad (10 a 100):

```sh
./salida/formir3d --pieza 9 --vista arriba --corte x --copias 6 --opacidad 50
./salida/formir3d --proyecto ejemplos/caja.formir
./salida/formir3d --proyecto ejemplos/etiqueta.formir --paso 3
```

Para ver un borde o un movimiento sin soltar el ratón, agrega `--arista "base.arriba|base.derecha"` o
`--arrastre 5,0,0` al abrir un proyecto. `--paso` cuenta desde 1 en la primera pieza.

## Editar sin ventana

```sh
./salida/formir --editar soporte.formir "pieza Soporte" "poner caja nombre=base ancho=60 fondo=30 alto=8"
./salida/formir soporte.formir --aristas
./salida/formir --editar soporte.formir "poner bisel largo=1 aristas=base.arriba|base.derecha"
```

Cada llamada guarda todos sus cambios juntos y conserva la versión anterior. Consulta las
[órdenes y medidas](proyecto/FORMATO.md#editar-sin-ventana) o usa `formir --ayuda`.

## Cómo funciona

```
perfil o forma ──▶ motor (malla cerrada) ──▶ cortes, tornillos y bordes ──▶ STL / 3MF
                            └──▶ simulacion ──▶ MuJoCo, abierto solo mientras se simula
```

- `motor/` no tiene interfaz. Cada operación entrega una malla cerrada o falla con su motivo; no devuelve piezas rotas.
- `trazo/` comparte el dibujo entre la ventana, `orden` y `pantalla`. Solo depende de `motor` y de la biblioteca estándar.
  `trazo/arbol.blood` busca qué triángulo toca un rayo. Los colores y las luces están en `trazo/tema.blood`.
- `visor/` muestra la malla y la dibuja solo cuando algo cambia. Las letras de la ventana están en `visor/tinta.blood`.
- `visor/gpu/` dibuja la vista en Windows con Direct3D 12, sin copiar la imagen por la RAM. Los shaders van ya compilados;
  si cambias `vista.hlsl`, corre `sh visor/gpu/generar.sh`.
- `trazo/dibujo.blood` dibuja la misma vista con el procesador. Se usa en Linux, cuando la tarjeta gráfica falla o con
  `--procesador`. Con `--medir`, la app escribe quién dibujó cada imagen y cuánto tardó.
- `visor/elegir.blood` encuentra la cara bajo el ratón y mide con la malla exacta: un clic da su área o su diámetro; otro,
  la distancia, el ángulo o la separación entre ejes. Cerca de una esquina se toma la esquina. Esc suelta lo elegido.
- El corte se resuelve por píxel, sin tocar la malla: si lo primero que se ve tras el plano es una cara por dentro, el plano
  pasa ahí por el material y se pinta la tapa. Moverlo no vuelve a subir la pieza a la tarjeta.
- Una pieza repetida se guarda una sola vez: cada copia solo lleva su lugar y su giro, y la tarjeta las dibuja todas en un
  envío. Elegir y medir también distinguen de qué copia es cada cara.
- Lo transparente se junta por píxel, se ordena de cerca a lejos y se mezcla sobre lo opaco: el orden de las piezas no cambia la
  imagen. Cuentan las 32 capas más cercanas de cada píxel. Esa memoria solo existe mientras hay algo transparente.
- `proyecto/` lee y guarda proyectos: piezas hechas de pasos con medidas, en texto, sin mallas. Guarda versiones, vuelve a una
  anterior sin perder la actual, abre variantes que no se mezclan y dice qué pasos y medidas cambiaron. La ventana y la
  terminal permiten agregar o quitar pasos y piezas y cambiar sus medidas. Al borrar se quitan también sus colores,
  acabados y texturas. Los datos de módulos como la electrónica se conservan sin interpretarlos. El formato está en
  [proyecto/FORMATO.md](proyecto/FORMATO.md). `versiones/` es el historial en disco y no sabe qué guarda.
- `biblioteca/` tiene piezas y materiales listos para poner en un proyecto. [Cómo funciona](biblioteca/COMO-FUNCIONA.md).
- `modulos/` instala, enciende y quita lo que no trae la base, como `pantalla`. [Cómo funciona](modulos/COMO-FUNCIONA.md).
- `puente/` y `puentes/` ponen las piezas y arman escenas en un Godot abierto. Es un módulo aparte. [Cómo funciona](puentes/COMO-FUNCIONA.md).
- `orden/` construye un proyecto sin abrir la ventana: saca STL, 3MF, GLB o una imagen y puede cambiar medidas al llamarla.
- `revisor/` busca destellos, saltos y ruido en los cuadros de un video. [Cómo funciona](revisor/COMO-FUNCIONA.md).
- `pantalla/` prepara una copia de las piezas para verse en un juego o un video. Lo que se imprime no pasa por ahí. Los
  detalles están en [pantalla/COMO-FUNCIONA.md](pantalla/COMO-FUNCIONA.md).
- `escena/` guarda las tomas: qué hacen la cámara, las piezas y las luces en cada segundo. No depende de la ventana ni del dibujo.
- `corto/` guarda los planos, las capas, las transiciones y los sonidos de un video. [Cómo funciona](corto/COMO-FUNCIONA.md).
- `fisica/` guarda en el proyecto qué piezas se mueven, su movimiento cuadro a cuadro y lo que se tocó. No necesita ningún motor para
  verse. [Cómo funciona](fisica/COMO-FUNCIONA.md).
- `simulacion/` traduce las piezas a escenas físicas. Limita la memoria de trabajo y suelta la biblioteca al terminar.

## Usarlo

Necesitas Git, `curl` y Clang (LLVM). En Windows usa Git Bash y ten también las herramientas de C++ de Visual Studio y
Python, con el comando `python` disponible.

```sh
./construir.sh revisar    # revisa el código y las dependencias de la ventana
./construir.sh probar     # pruebas del motor, el dibujo, la ventana, los proyectos y la terminal
./construir.sh ventana    # crea ./salida/formir3d y ./salida/letras
./construir.sh orden      # crea ./salida/formir, que construye proyectos desde la terminal
./salida/formir ejemplos/placa.formir placa.stl placa.png --medida base.ancho=80
./salida/formir ejemplos/placa.formir --espera ancho=60 --espera cuerpos=1   # comprueba cuánto mide
./construir.sh pantalla   # crea ./salida/formir-pantalla, para juegos y video
./salida/formir biblioteca poner perilla mi.formir --con diametro=30   # una pieza lista, a la medida
./salida/formir-pantalla ejemplos/etiqueta.formir etiqueta.glb --triangulos 2000
./salida/formir-pantalla ejemplos/soporte.formir soporte.glb --lejos 2 --choque   # además, soporte-lejos1.glb y soporte-lejos2.glb
./salida/formir-pantalla ejemplos/torre.formir torre.glb   # con textura de ladrillo
./salida/formir-pantalla ejemplos/etiqueta.formir --giro vuelta --cuadros 120 --tamano 1280x720   # al final da la orden de ffmpeg
./salida/formir-pantalla ejemplos/caja-abre.formir --tomas   # qué tomas trae el proyecto
./salida/formir-pantalla ejemplos/caja-abre.formir --toma abrir toma --cps 30   # la cámara y las piezas se mueven
./salida/formir revisar vuelta --cps 30 --cuadros 120
./salida/formir funciones
./salida/formir funcion revisar
./construir.sh fisica     # crea ./salida/formir-fisica, con MuJoCo a su lado
./salida/formir-fisica ejemplos/tornillos-caen.formir --simular --revisar
./construir.sh paquetes   # arma ./salida/paquetes con los módulos ya compilados
./salida/formir modulos instalar pantalla
./salida/formir pantalla ejemplos/etiqueta.formir --giro vuelta
./construir.sh compilar   # crea ./salida/motor, para la terminal
./salida/motor 13 placa.3mf   # guarda una pieza de ejemplo (1 a 17)
./salida/motor 13 placa.glb   # exporta glTF 2.0 binario en metros, con Y hacia arriba
```

La primera vez, `preparar.sh` descarga Blood 0.0.24 a `blood/`, comprueba que sea exactamente la versión esperada y le
aplica los parches. Pesa unos 120 MB. Para usar otro Blood 0.0.24 ya preparado, indica su carpeta en `BLOOD_DIR`.

Las pruebas de `simulacion/` necesitan MuJoCo 4.2.0: copia `mujoco.dll` de su
[descarga oficial](https://github.com/google-deepmind/mujoco/releases) a `simulacion/terceros/` y usa
`./construir.sh fisica`.

## Límites

- El bisel y el redondeo siguen curvas alrededor de una cara plana, no entre dos superficies curvas. Todas las paredes de ese borde
  deben tener la misma inclinación.
- Las holguras de los bloques y el hueco de USB son supuestos: haz una prueba impresa antes.
- Las medidas de insertos térmicos dependen del fabricante: compruébalas antes de imprimir.
- Falta probar las piezas en una impresión real.

El código de terceros y sus licencias están en [AVISOS.md](AVISOS.md).
