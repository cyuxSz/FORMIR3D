# Muestreo de luz

Las mejoras de muestreo de `pantalla/` y `tarjeta/gpu/` están apagadas por defecto para conservar la imagen idéntica byte por byte. Cada interruptor se lee una sola vez en `main()` (`pantalla/pantalla.blood`) y se pasa como dato hasta el trazador en procesador y en tarjeta (`Ajustes.sin_mezcla`, desde el bit 8; los bits 0 a 7 llevan otros interruptores).

| Variable | Valor | Bit en tarjeta (sobre el 8) | Efecto |
| --- | --- | --- | --- |
| `entorno.mapa` | archivo HDR | `16384` | Bit 22. Reemplaza el degradado para iluminar. Con `se_ve` apagado, la cámara conserva el degradado. Las ventanas se suman en ambos casos. |
| `FORMIR_ENTORNO` | `1` | `32768` | Bit 23. Busca luz del entorno con un rayo de sombra adicional por superficie, con o sin mapa. Viene apagado. |
| `FORMIR_REFLEJO` | `acotado` | `1` | Muestreo acotado de caras visibles (Eto y Tokuyoshi, SIGGRAPH Asia 2023) con densidad especular corregida en rebote y en mezcla con lámparas (MIS). |
| `FORMIR_PISO` | `0.02` | `2` | Baja el piso del reparto entre reflejo y mate de `0.12` a `0.02` (mantiene el techo `0.9`). |
| `FORMIR_SOMBRA_CARAS` | `correlada` | `4` | Sombra y ocultación correlacionadas en altura de Smith (Heitz, JCGT 2014, ec. 99). Es corrección física: sube el brillo rasante. |
| `FORMIR_AZUL` | `1` | `8` | Claves de ordenación de ruido azul entre píxeles (`64×64`, 8 pares primarios, 32 KB) sobre el Sobol+Owen actual. Cada bloque de 64×64 y cada cuadro corren la tabla distinto (`lugar_azul`), para que el ruido no se repita. |
| `FORMIR_AZUL` | `fijo` | `8` y `16` | Lo mismo, igual en todos los cuadros: una toma quieta no parpadea, pero con movimiento el ruido se queda pegado a la pantalla. |
| `FORMIR_ENERGIA` | `1` | `32` | Devuelve al metal áspero la luz que rebota varias veces entre sus caras. Aclara y satura el metal áspero; lo pulido no cambia. En el cepillado vale sin barniz; el raso y la tela se quedan como están. |
| `FORMIR_PAREJA_LUZ` | `1` | `64` | En los rebotes, prueba la lámpara dos veces con azar opuesto y promedia: menos ruido, un rayo de sombra más. Solo con una lámpara de área y metal sin barniz. El programa amplio no la lleva. |
| `FORMIR_PAREJA_MATERIAL` | `1` | `128` | Lo mismo con la dirección del reflejo, en los mismos casos. El programa amplio no la lleva. |
| `FORMIR_PESO` | `potencia` | `512` | Pondera por las densidades al cuadrado en toda mezcla con lámparas, incluso en metal y rebotes. |
| `FORMIR_MATE` | `1` | `2048` | El mate descuenta lo que ya devolvió el reflejo, al entrar y al salir (`brillos/vuelta.blood`). Sin él, lo liso visto de canto devuelve hasta 1.7 veces la luz que recibe. No cambia hacia dónde se tiran los rayos. |
| `FORMIR_BARNIZ` | `1` | `4096` | La capa mide su borde contra la cara media y deja pasar justo lo que no devuelve. Sin él, lo barnizado de canto se oscurece. |
| `FORMIR_REFERENCIA` | `1` | — | Cambia la semilla de la secuencia para generar una referencia independiente de 2048 muestras. |
| `FORMIR_REFERENCIA` | `2` | — | Otra referencia con otra semilla. Con las dos, `calidad_video.py --mitades A B` mide el error sin contar el ruido de la referencia. |
| `FORMIR_ORILLAS` | `1` | — | Con reparto por zonas, el procesador decide para ambos trazados. Si el brillo del color en 3×3 abarca más de 0.05, suma al punto la cota de varianza `(c-a)(b-c)(luz/c)²` dividida entre sus muestras. Se usan el mínimo, la media del punto y el máximo con el mismo 0.02 de protección. El piso descarta degradados de hasta 0.025 por píxel en un eje, donde suponer solo dos colores exageraría la variación. |
| `FORMIR_ZONAS` | `1` | — | Imprime las 16 medias lineales (`zona x y valor`, rejilla 4×4) antes de limpiar, revelar o añadir grano, sin alterar el PNG. |
| `FORMIR_CRUDO` | `limpia` | — | Lo mismo, pero con la luz ya limpia por la limpieza de vídeo, justo antes de revelar. |
| `FORMIR_ORILLA` | `1`, `2`, `3` | — | Cuánto regresa el limpiador de la tarjeta a la imagen con ruido. Sin él: según las dos mitades de ese punto. `1`: según el ruido de su vecindad. `2`: nunca. `3`: nunca, y con más de 128 muestras pesa lo medido, como en el procesador. |
| `FORMIR_CRUDO` | `1` | — | Guarda junto a cada cuadro su luz lineal sin limpiar ni revelar (`cuadro-0000.luz`: ancho y alto en `u32`, luego RGB en `f32`). |

## Entorno en tarjeta

Los bits 0 a 20 conservan sus usos. El 21 queda sin tocar, el 24 es del agua viva y el 25 elige el programa `imagen`. Cualquiera de los bits 22 y 23 elige `amplio` o, si hay volúmenes, `humo`. Se mantiene el límite de 192 bytes de `Ajustes`.

El enlace 6 recibe una sola subida por banco, también entre cuadros mientras la misma toma conserve la lista. El directorio de dos `vec4u` abre el banco. El primero guarda inicio y cantidad de claros, inicio y longitud del entorno. Los inicios y la longitud se miden en `vec4u`. El segundo queda en cero. Cada claro ocupa dos vectores con los bits de dirección, límite lejano, tono y límite cercano. Sin mapa ni búsqueda se conserva la lista original desde el byte cero, incluso para el amplio.

Tras los claros, dos vectores guardan ancho, alto, giro en vueltas, fuerza, opciones del mapa y tres desplazamientos absolutos en palabras de 32 bits hacia los puntos RGBE, las filas y las columnas. Un desplazamiento cero indica ausencia. En las opciones, el bit 0 indica `se_ve` y el bit 1 apaga la iluminación del mapa en `espacio` sin licencia de `relleno`. Cada RGBE ocupa un entero, con el rojo en el byte bajo. Al leer el color se limita el exponente a 178. Al final se rellena a 32 bytes para las copias residentes. El mapa máximo ocupa 32 MiB y la tabla 1 MiB más 1 KiB. La lista entera tiene un tope de 128 MiB.

Se usa el par entero `2300 + b`. Las 256 filas y las 512 columnas de cada fila guardan el primer entero del intervalo, redondeado hacia arriba tras normalizar a 2³². El último extremo se sobreentiende. Así los intervalos pequeños cerca del polo siguen siendo distintos. La búsqueda tarda 8 y 9 vueltas. El resto se interpola en altura en `f32`. Detrás de las columnas van las densidades por estereorradián, calculadas antes del redondeo.

El peso de potencia se aplica a la búsqueda y al rebote que alcanza el fondo, independientemente de `FORMIR_PESO`. Con el bit 0 se cuenta solo la búsqueda donde se hizo. Se omiten el último choque, los planetas lejanos nítidos y las superficies con aire. Dispersar en humo borra la densidad anterior.

La búsqueda conserva la media antes del recorte. El tope de brillo por camino de `imagen` vale 8 de fábrica y se aplica a cada aporte de rebote antes de promediar. Con un entorno muy brillante, los aciertos escasos sin búsqueda pueden perder más luz por el recorte que los aportes más frecuentes al buscar. Por eso las medias con tope pueden diferir. Para comprobar la media sin recorte, se usa `--sin tope` con la búsqueda encendida y apagada.

- Funcionan el recorrido manual de wgpu y Direct3D 12, DXR con o sin piezas, la foto y el vídeo. Las telas y partículas actualizan su geometría por separado. El limpiador ajeno recibe la misma suma.
- Se apartan BREVE, SOMBRAS, CONTAR, ESCENA y SER con su causa. El amplio y el humo omiten las parejas como antes. Humo con derivada sigue fuera. Vulkan directo avisa y usa el respaldo habitual.
- En Windows se requieren `FORMIR_ENTORNO_GPU` y `FORMIR_ENTORNO_DXR`, que añade `generar.sh luz`. Si faltan, se indica la causa y se usa el procesador.

## Imágenes y capas

El bit 25 elige el programa `imagen`, que es el amplio más `gpu/imagen.inc`, `gpu/receta.inc` y `gpu/capas.inc`. Los demás programas no cambian. El banco del enlace 6 es el del entorno con sus listas detrás. Lo arma `pantalla/imagen_tarjeta.blood`. La cuarta palabra del directorio cuenta los mapas y el segundo vector dice dónde empieza cada lista.

| Lista | Cada elemento |
| --- | --- |
| Apoyo de cada triángulo | Una palabra. Cero es sin imagen. El inicio se cuenta en palabras y los demás en `vec4u`. |
| Apoyos | Dos vectores, los gradientes de U y V con su constante |
| Tintas | Cuatro vectores. Color, relieve, aspereza y metal. Inicio y cantidad de capas, y dos lugares en cero para el brillo propio y la opacidad. Romper, aspecto, ancho y alto. Semilla, girar y si el material tiene altura. |
| Mapas | Dos vectores. Niveles, tipo, inicio de los niveles y tabla de color. Color medio. |
| Capas | Nueve vectores. Tinta, cantidad, borde y hueco. Pendiente y alturas. Manchas, tamaño y fino. Semilla y alturas medias. Diecisiete promedios para verla de lejos. |

Los puntos van al final, cuatro bytes cada uno, y suben desde cada mapa en trozos de 16 MiB sin otra copia en la RAM. Antes de reservar se pregunta a Windows cuánta memoria de vídeo queda y se dejan 512 MiB. En Direct3D 12 hace falta `programas-imagen.inc`, que se genera solo con `generar.sh imagen` o junto a los demás con `generar.sh luz`.

## Con las demás funciones

- `FORMIR_ZONAS` y `FORMIR_CRUDO` leen un cuadro solo. Con la limpieza de vídeo, ese cuadro se traza aparte después del final: la imagen no cambia, pero tarda más: ese trazado aparte suelta también las copias de `FORMIR_VECINOS`, así que el cuadro siguiente vuelve a trazar sus vecinos. No se enciman cuadros mientras se mide y, con `FORMIR_SOLAPE=1`, una nota `solape:` lo dice.
- En un `.corto` valen todos menos `FORMIR_CRUDO`, que se aparta con un aviso. Los que cambian la imagen cuentan como cambio y vuelven a filmar los cuadros guardados. `FORMIR_ZONAS` solo mide los cuadros que se filman: para medir los que ya estaban hace falta `--rehacer`.
- Los brillos propios (tela, barniz, metal cepillado) conservan su muestreo y su sombra; `FORMIR_REFLEJO` y `FORMIR_SOMBRA_CARAS` valen en la parte de abajo.
- Se pueden pedir a la vez que `FORMIR_MATERIA_*`, `FORMIR_PIEZAS`, `FORMIR_CONTINUA`, `FORMIR_VECINOS` y las variantes del programa.

No se usan reservorios entre píxeles ni entre cuadros (ReSTIR): las escenas de FORMIR tienen pocas lámparas (hasta 8 en tarjeta), donde el coste de gestión temporal no compensa y el método está cubierto por patentes.

## Qué regenerar con `generar.sh`

En Linux (`wgpu`) los programas WGSL se compilan al abrir y no requieren regeneración. En Windows (`d3d12`), tras compilar con `dxc` 1.9 (SDK de Windows 26100), hay que ejecutar desde la raíz:

```sh
sh tarjeta/gpu/generar.sh
```

Esto regenera los cuatro encabezados binarios porque la firma de `tarjeta/gpu/a_hlsl.py` añade `SRV(t9)` (slot 13) para la tabla de ruido azul:

- `tarjeta/gpu/programas.inc` (emite además `#define FORMIR_MUESTREO_GPU 1`)
- `tarjeta/gpu/unidad.inc`
- `tarjeta/gpu/contraste.inc`
- `materiales/programas-materia.inc` (comparte la misma `RootSignature` al abrir `materiales/gpu.c`)

Si solo se va a correr `formir-pantalla` y `probar-rayos`, basta `sh tarjeta/gpu/generar.sh luz` (regenera los tres primeros). Antes de regenerar, con los interruptores apagados Windows sigue funcionando igual; si se enciende alguno, `ft_luz_trazar` avisa que falta regenerar.

## Generación, verificación y medida

- Regenerar la tabla propia de ruido azul (`pantalla/azul.blood` y `tarjeta/gpu/azul.inc`, 32 KB): `python tarjeta/generar-azul.py`.
- Paridad del entorno contra `f64`, lectura del banco y texto de las variantes de `camino.inc` frente a `4667ee95` con Python y NumPy 2 mediante `python -B tarjeta/probar-entorno.py`.
- Verificación matemática, paridad `f64`/`f32`, horno blanco (`< 0.5 %`) y prueba contra referencia de 2048 muestras sin compilar: `python tarjeta/probar-muestreo.py`.
- Medida real con `formir-pantalla` compilado. Traza cada modo con varias cantidades de muestras y compara el error en el mismo tiempo, en luz lineal sin limpiar, contra una referencia de 4096 muestras. Se conserva lo que gana 3 % o más sin que ninguna escena empeore más de 1 %; `--anterior` comprueba que apagado salga idéntico:

```sh
python tarjeta/medir-muestreo.py --anterior ruta/a/formir-pantalla-de-antes
python tarjeta/medir-muestreo.py --con-g2 --parpadeo
```

## Referencias oficiales

- K. Eto y Y. Tokuyoshi, *Bounded VNDF Sampling for Smith-GGX Reflections*, SIGGRAPH Asia 2023 Technical Communications (ec. 5, ec. 8, listado 1).
- J. Dupuy y A. Benyoub, *Sampling Visible GGX Normals with Spherical Caps*, HPG 2023.
- E. Heitz, *Understanding the Masking-Shadowing Function in Microfacet-Based BRDFs*, JCGT 3(2), 2014 (ec. 99).
- E. Heitz, L. Belcour, V. Ostromoukhov, D. Coeurjolly y J.-C. Iehl, *A Low-Discrepancy Sampler that Distributes Monte Carlo Errors as a Blue Noise in Screen Space*, SIGGRAPH 2019 Talks.
- L. Belcour y E. Heitz, *Lessons Learned and Improvements when Building Screen-Space Samplers with Blue-Noise Error Distribution*, SIGGRAPH 2021 Talks.
