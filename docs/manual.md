<img src="../visor/recursos/icono.svg" alt="Logo de FORMIR3D: una hormiga inclinada" width="96">

# FORMIR3D

Constructor 3D para piezas y dispositivos: carcasas, soportes y partes que se imprimen. Está escrito en
[Blood](https://github.com/anomalyco/blood) 0.0.28 y se encuentra en desarrollo. Tiene una ventana para ver las piezas de
ejemplo, abrir proyectos y cambiar sus medidas. Se pueden agregar piezas y pasos en la ventana o con `formir --editar`.

## Qué hace hoy

- **Formas:** cajas, cilindros, cajas redondeadas, torneado y perfiles 2D con líneas, arcos y huecos.
- **Barras:** redondas o rectangulares, por los puntos que digas y con esquinas en curva: asas, ganchos, conductos y canaletas.
- [Bocetos con reglas](../proyecto/FORMATO.md#bocetos) por archivo y órdenes, para estirar o girar un contorno.
- **Torneados:** perillas, tapones y rodillos desde un perfil de radios y alturas.
- **Cortes:** unir, restar e intersectar piezas.
- **Tornillos:** agujeros M2, M2.5, M3 y M4 con paso, avellanado, cabeza cilíndrica, tuerca o inserto.
- **Bordes:** bisel y redondeo de aristas rectas, de la boca de un agujero o avellanado, del pie de una torre, de un arco
  suelto o de todo el contorno de una cara.
- **Vaciado:** pared pareja, también con entrantes, torres y agujeros, con las caras que quieras abiertas y esquinas rectas o redondas.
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
│ FORMIR3D  ☰ guardar  proyecto    modo paneles │
├──────────┬───────────────────────┬────────────┤
│ Piezas   │ ojo                   │ Pieza      │
│          │       Vista 3D        │ Imagen     │
│          │                       │ Módulos    │
│ agregar… │ ejes             nota │            │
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
| Alt + clic | Elige la cara tapada que sigue detrás; al llegar al fondo vuelve al frente |
| Ctrl + clic | Suma o quita una pieza de las elegidas, para agruparlas o alinearlas con la primera |

| Tecla | Qué hace |
|---|---|
| `1` `3` `7` | Frente, derecha y arriba; con `Ctrl`, la vista opuesta |
| `2` `4` `6` `8` | Gira 15° |
| `Inicio`, `.` o `Ctrl+0` | Encuadra la pieza |
| `C` | Pone o quita el corte |
| `T` `N` | Oculta o muestra Piezas y Propiedades |
| `A` `H` | Abre las notas para la IA; las oculta o las muestra |
| `Ctrl+N` | Crea un proyecto con una caja; pide dónde guardarlo |
| `Ctrl+O` | Abre un proyecto |
| `Ctrl+S` | Guarda el proyecto abierto; sin proyecto, la pieza en STL, 3MF o GLB |
| `Ctrl+E` | Con un proyecto abierto, exporta en STL, 3MF o GLB |
| `Ctrl+Z` `Ctrl+Y` | Deshace y rehace un cambio del proyecto |
| Doble clic | Entra en el conjunto o la copia elegidos; en una pieza suelta, la ve completa |
| `Esc` | Cierra el menú, cancela el arrastre, sube un nivel de la ruta o suelta la selección |
| `Ctrl+D` | Duplica la pieza, o todo su grupo, a un lado |
| `Ctrl+Shift+D` | Copia ligada: sigue al original y solo guarda su lugar |
| `Ctrl+G` | Agrupa las piezas elegidas: después se mueven juntas |
| `Supr` | Borra el paso o la pieza elegidos; dentro de un campo, texto |

Con un proyecto abierto, la lista muestra sus piezas y sus pasos, y las medidas de lo elegido se pueden escribir.
Debajo de la lista, **Agregar** abre un menú con cajas, cajas redondeadas, cilindros, barras redondas o rectangulares y torneados.
Elige ahí **Unir** o **Quitar** antes de agregar el cuerpo. En Propiedades, pulsa el número del punto o pasa con **<** y **>**.
**+ Punto** inserta después del elegido y **− Punto** lo borra. Los campos del perfil son radio y altura.

Al arrastrar, la marca y las medidas anticipan el cambio en milímetros. El salto es de 1 mm o de 0.1 mm con Mayús.
Soltar aplica el cambio y se deshace de una vez. Perder el ratón cancela el cambio. Los acabados se quedan en su sitio.

Un clic junto a una arista muestra las dos caras que separa. En **Acabado**, **Biselar** y **Redondear** trabajan esa arista.
Con **Las iguales** trabajan todas las que separan esas dos caras, como `@todas` en una orden.
Para cambiar la lista, elige el acabado, pulsa otra arista y usa **Agregar o quitar arista**. También puedes quitar una
desde la lista del acabado. Lejos del borde se elige la cara. Dos clics en caras o esquinas permiten medir.

Un agujero para tornillo, un texto,
un redondeo, un bisel o un vaciado van en la cara elegida con un clic; sin cara, el agujero y el texto van arriba. Un paso del que depende otro no
se borra hasta quitar ese otro. Si hay cambios sin guardar, la ventana pregunta antes de cerrar o de abrir otro.

El **ojo** sobre la vista abre las vistas fijas, el corte y la opacidad.

La **Opacidad** deja ver a través de la pieza elegida o, sin nada elegido, de todas. Se elige igual que siempre: la cara
más cercana, aunque sea transparente.

El **Corte** parte la pieza con un plano en X, Y o Z para ver por dentro: el deslizador lo mueve y el
último botón quita el otro lado. La sección se ve rayada. Lo cortado no se puede elegir, y cortar no cambia lo que se guarda.

Para abrir en una pieza (1 a 17), una vista (`frente`, `derecha` o `arriba`), un corte (`x`, `y` o `z`), hasta
2,000 copias y una opacidad (10 a 100):

```sh
./salida/formir3d --pieza 9 --vista arriba --corte x --copias 6 --opacidad 50
./salida/formir3d --proyecto ejemplos/caja.formir
./salida/formir3d --proyecto ejemplos/etiqueta.formir --paso 3
```

Un clic en una arista dice su largo y el ángulo que forman sus caras; en una redonda, su diámetro.

Con un proyecto abierto, el panel derecho tiene tres pestañas:

| Pestaña | Qué hay |
|---|---|
| Pieza | Medidas del paso elegido, girar, escalar, alinear, duplicar, agrupar, material, color, «Ver colores» y medir |
| Imagen | La toma, su cámara y sus luces, su ambiente (espacio, interior o exterior), cada efecto con su interruptor y sus ajustes, y el render |
| Módulos | Instalar, encender, apagar y quitar lo que va aparte. La descarga de internet viene apagada; encendida, baja solo lo que pides y lo comprueba antes de instalar |

Pulsa **Terreno** para editar el primer terreno activo o crear **Prado** si no hay ninguno. Elige el terreno a la
izquierda y el pincel, la capa, el radio y la fuerza a la derecha. Arrastra con el botón izquierdo para **Subir**,
**Bajar**, **Alisar** o **Pintar**. Mantén `Mayús` al empezar para invertir Subir y Bajar o pintar pasto.
`Esc` cancela la pasada. Al soltar, `Ctrl+Z` la deshace entera y `Ctrl+Y` la rehace. Pulsa **Terreno** para volver a las piezas.

Pulsa **Esculpir** para trabajar la pieza elegida como si fuera barro. Se ve sola y sin girar; sin piezas, empiezas con una bola.
Elige pincel, radio, fuerza y simetría a la derecha y arrastra sobre ella; fuera de la pieza, arrastrar gira la vista.
**Jalar** estira hacia donde lleves el ratón. **Barro** suma material y llena los huecos antes de subir; **Pliegue** marca una arruga o costura fina;
**Raspar** baja lo que sobresale, **Rellenar** sube lo hundido y **Capa** pone una lámina pareja aunque repases. En los que van en mm (Inflar, Surco, Ruido, Barro,
Pliegue y Capa), `Mayús` al empezar invierte. **Caída** dice cómo se apaga el pincel hacia la orilla; con **Curva** eliges cuánto mueve a medio camino. **Jalar** tiene la opción **Sin agregar volumen** y **Alisar**, **Sin encoger**.
Jalar puede ir **Sin agregar volumen** y Alisar **Sin encoger**. `Esc` cancela la pasada y
`Ctrl+Z` la quita entera. Cada pasada queda en el proyecto como un trazo, igual que con la orden `esculpir`, así que tú y una IA pueden seguir la misma pieza.

Pulsa **Notas** o `A`, haz clic en la pieza y escribe corto qué quieres ahí, como «mete cabello». Si arrastras desde el punto, la nota dice
también hacia dónde y cuántos milímetros; `Mayús` deja la flecha sin enderezar. En un lugar vacío, arrastrar marca el tamaño de lo que falta.
La nota guarda la pieza y la parte que señalaste y las sigue si cambian. Si no tenías otros cambios, se guarda sola y la IA la lee con
`ver notas`; si los tenías, la lee cuando guardas. Al terminar, la IA la marca como lista: ahí la apruebas, contestas o la pides **Otra vez**.
La IA también puede dejarte notas: la lista las marca con **IA** y tú les das **Resuelta**. Si la toma tiene claves de cámara, un botón pega la
nota al cuadro de la clave elegida, y desde la nota vuelves a él. Las aprobadas se esconden de la lista.
`H` las oculta y nunca salen en una imagen final ni en un archivo exportado.

El menú ☰ crea, abre, guarda y exporta. La luna cambia a modo oscuro y el sol vuelve al claro; se recuerda para la próxima vez.
En el ojo, **Daltonismo** cambia los colores de X, Y y Z por otros que se distinguen sin ver el rojo, el verde o el azul; también se recuerda.
En la brújula, X es una línea seguida, Y va a rayas y Z a puntos.

Un clic en una cara elige también su pieza: ya se puede mover con las flechas.

**Usar esta vista** pone la cámara de la toma donde estás mirando y **Ver desde ahí** hace lo contrario. **+ Sol** y **+ Punto** ponen una luz
en ese mismo lugar; al tocarla salen su fuerza, su tono y **Traer aquí**. La vista de la pieza no enseña materiales ni luces: usa **Ver un cuadro**.

**Ver solo este efecto** filma un cuadro con ese efecto y sin los demás. Mientras se filma, sobre la vista se ve cuántos cuadros van, cuánto
falta, la memoria y un botón para parar. Filmar necesita el módulo `pantalla`; los cuadros quedan en `<proyecto>.cuadros`.

`--panel imagen`, `--panel modulos` o `--panel guardado` abre esa pestaña, y `--efecto niebla`, los ajustes de ese efecto.
`--tema claro` u `--tema oscuro` elige el modo y `--menu archivo`, `agregar`, `acabado` o `ver` abre ese menú.
`--daltonismo` abre con esos colores. `--esculpir` abre la primera pieza lista para esculpir. `--notas` abre en las notas.

Para ver un borde o un movimiento sin soltar el ratón, agrega `--arista "base.arriba|base.derecha"` o
`--arrastre 5,0,0` al abrir un proyecto. `--paso` cuenta desde 1 en la primera pieza.

## Medir 60 cuadros por segundo

En Windows, con la ventana ya construida, ejecuta desde PowerShell:

```powershell
.\programas\medir-60.ps1 -Prueba
.\programas\medir-60.ps1
```

La prueba usa 12 piezas y una vuelta. La medición usa 500 piezas y un millón de triángulos.
Cada tramo reúne tres vueltas de 60 intervalos tras ocho cuadros de calentamiento por vuelta.
Solo cumple si el p99 de **cada** tramo es como máximo 16,67 ms. Sin tarjeta física o sin terminar, no vale.
El guion muestra una tabla y guarda `salida/medir-60.json`. La prueba guarda `medir-60-prueba.json` aparte.

Se mide entre retornos correctos de Present. Con sincronía vertical, un monitor de 60 Hz pone el techo en 60 cuadros/s.
El JSON separa el trabajo sin presentar, el dibujo hasta que termina la tarjeta (incluye espera) y la CPU total
del hilo por tramo. No hay un reloj exclusivo de GPU. La memoria se expresa en bytes y el tamaño en píxeles.

`formir medir-60` pide la misma medición. `formir medir-60 ultimo` y la herramienta MCP `buscar`
con `{"que":"medir-60"}` leen el último resumen junto al ejecutable, sin abrir la ventana.

## Editar sin ventana

```sh
./salida/formir --editar soporte.formir "pieza Soporte" "poner caja nombre=base ancho=60 fondo=30 alto=8"
./salida/formir soporte.formir --aristas
./salida/formir --editar soporte.formir "poner bisel largo=1 aristas=base.arriba|base.derecha"
```

Cada llamada guarda todos sus cambios juntos y conserva la versión anterior. Consulta las
[órdenes y medidas](../proyecto/FORMATO.md#editar-sin-ventana) o usa `formir --ayuda`.

## Con una IA, o con tres órdenes

```sh
./salida/formir buscar mi.formir              # resumen corto, con ids
./salida/formir hacer mi.formir "medir Caja/base ancho=80" "efecto abrir niebla densidad=0.4" "ambiente abrir exterior"
./salida/formir hacer mi.formir deshacer      # deshace el grupo entero
./salida/formir hacer campo.formir "terreno crear Prado desde=-64,-64 tamano=128,128 celda=1" "terreno subir Prado radio=8 fuerza=2 capa=forma puntos=0,0;2,0"
./salida/formir hacer campo.formir "terreno pintar Prado radio=6 fuerza=0.6 capa=roca puntos=0,0"
./salida/formir ver campo.formir terreno Prado
./salida/formir ver mi.formir Caja            # números; agrega --imagen caja.png si hace falta verla
./salida/formir ver mi.formir abrir segundos=0,1,2 angulos=camara,arriba --imagen lamina.png   # todo en una imagen
./salida/formir --mcp mi.formir               # las tres por MCP, para ese proyecto
```

En `hacer`, usa `terreno crear`, `terreno ver` o `terreno quitar` seguido del nombre. Para `subir`, `bajar` y `alisar`,
elige `capa=base`, `forma` o `detalle`. Para `pintar`, elige `pasto`, `tierra`, `roca`, `arena` o `nieve`.
Cada par de coordenadas en `puntos=0,0;2,0` es una muestra de la misma pasada. La orden usa los puntos tal como los escribes.

### Un paisaje entero

```sh
./salida/formir hacer valle.formir "terreno crear Valle tamano=2000000,2000000 celda=4000" "terreno relieve Valle alto=180000 escala=700000 cresta=0.5 semilla=7 inclina=0,0.12 borde=420000,0" "terreno erosionar Valle pasos=40" "terreno rios Valle desde=0.008 ancho=30000" "terreno zona Valle roca pendiente=30,90" "terreno zona Valle nieve altura=420000,10000000"
./salida/formir ver valle.formir terreno Valle angulos=frente,arriba colores=si --imagen valle.png
```

| Paso | Qué hace |
|---|---|
| `relieve` | Sube y baja el suelo con una semilla. `inclina` lo ladea; `borde` sube las orillas (valle) o, con números negativos, las hunde (isla) |
| `imagen` | Suma las alturas de un PNG en grises de 8 o 16 bits: `archivo=mapa.png alto=180000`. Blanco es `alto` y negro, `bajo`. Cubre todo el terreno o lo que digan `desde` y `tamano`; `orilla` la desvanece |
| `bloquear`, `soltar` | Un pincel. Lo bloqueado no lo mueven la lluvia, los ríos ni `llenar`. La mitad de adentro queda fija del todo |
| `llenar` | Quita los hoyos sin salida: abre las barreras de hasta `corta` mm y llena lo demás. Nunca corta lo bloqueado |
| `erosionar` | La lluvia cava cauces, derrumba lo muy parado y deja tierra abajo |
| `rios` | Traza los ríos con su lecho, sus orillas y sus lagos. Siempre bajan. El más angosto mide tres celdas |
| `zona` | Cubre con un material donde se cumplen `pendiente`, `altura`, `humedad`, `curvatura` (−1 hundido, 1 lomo) y `sol` (1 de frente; `rumbo` dice dónde está, sin contar sombras de otras lomas). La última manda |

Son pasos de una lista y se calculan en orden. `terreno ver Valle` los numera; `terreno cambiar Valle paso=2 pasos=60` cambia uno y
`terreno sacar Valle paso=3` lo quita. Lo que pintes o esculpas después manda. Deja `rios` después de lo que mueva el suelo:
`--revisar` mide los ríos y avisa si algo los tapa.

La imagen queda dentro del proyecto: el PNG ya no hace falta. Una de 8 bits solo trae 256 alturas y entra con
`suavizado=4`; si la lluvia deja rayas rectas, súbelo o suma un `relieve` bajito antes de erosionar. Para mapas grandes usa 16 bits.
`terreno imagen Valle paso=1 archivo=otro.png` cambia la imagen de ese paso y deja lo demás igual.

`terreno ajustar Valle mar=0` pone el mar: ahí terminan los ríos. Con `cerca=x,y fino=60` los cuadros se juntan alrededor de ese punto, sin
usar más, y `detalle=150,400` agrega ahí un relieve menudo. Lejos del punto los cuadros crecen y un río angosto puede verse cortado.
El agua es una pieza aparte, `Valle.agua`: dale color y acabado como a cualquiera.

Un terreno grande se revisa antes de calcularlo: si no cabe en la memoria libre, dejando 1.5 GB, lo dice y no hace nada. La memoria nunca
cambia cómo sale. `--revisar` avisa si un paso se hizo con una versión anterior y hoy puede verse un poco distinto.

### Poblar un terreno

`repartir` con `sobre=` un terreno pone árboles, piedras, casas o gente con la misma regla. Son copias ligadas: cambias el molde y cambian todas.

```sh
./salida/formir hacer valle.formir "repartir Pino sobre=Valle cantidad=2000 pendiente=0,30 zona=pasto minimo=0.7 tamano=1.3"
./salida/formir hacer valle.formir "repartir Casa sobre=Valle cantidad=400 catalogo=Casa:5,Torre:1 pendiente=0,15 cuadra=60000,40000 calle=8000 colores=#d9cbb0,#b8a58a"
```

| Campo | Qué hace |
|---|---|
| `pendiente`, `altura`, `humedad`, `zona`, `evita` | Dónde se puede. Nunca en el agua |
| `centro` y `radio` | Más juntas cerca del centro. Con `curva=Linea`, cerca de esa línea |
| `calle` con `calles=Linea` o `cuadra=ancho,fondo,giro` | Las fachadas (el lado −Y del molde) miran a la calle más cercana y se alinean con ella |
| `camina=si` | Van encima de la calle: gente, faroles |
| `altas=x,y,radio` | Cerca de ese punto sale lo último del catálogo y lo más grande |
| `alza=a,b` | Vuelan a esa altura sobre el suelo, también sobre el agua |
| `descanso` y `hueco` | Parte del suelo que queda vacía, en manchas de ese tamaño |
| `distancia`, `inclina`, `colores` | Aire entre copias, cuánto siguen la ladera y sus tonos |

No se enciman. De pie se apoyan en su esquina más baja, así que dales cimiento si la ladera es fuerte. Cada regla mira solo sus propias
copias: para que dos no choquen usa `zona`, `evita` o calles. Si cambias el terreno, la regla o un molde, se acomodan solas.

`hacer` aplica todas las órdenes o ninguna. `arreglar` solo aplica lo que no cambia la imagen; lo demás lo propone. Lo que se
cambia en la ventana queda marcado como hecho a mano al guardar: ninguna orden lo cambia, y si lo intenta dice qué era. Se
suelta en la pestaña Imagen.

Con la ventana abierta en el mismo proyecto, lo que hace una orden aparece ahí en unos tres segundos y `Ctrl+Z` lo deshace entero. Si hay
cambios sin guardar no se toca nada y al guardar se avisa. Las medidas van en milímetros y los ángulos, en grados. `ver` no
escribe sobre una imagen que ya existe sin `--reemplazar`.

## Escultura libre

```sh
./salida/formir hacer bicho.formir "escultura parte Bicho nombre=Cuerpo forma=bola centro=0,0,30 radios=20,30,18" "esculpir Bicho inflar en=Cuerpo.arriba radio=6 fuerza=2"
./salida/formir ver bicho.formir Bicho --imagen bicho.png
```

La foto muestra frente y derecha arriba, atrás y esquina abajo. En cada casilla, las marcas indican cuartos.
`en=foto:frente:0.5,0.5` señala el centro de la primera. Los trazos que nombran una zona la siguen al moverla.
Para partir de una pieza existente usa `escultura desde Pieza detalle=1`. Por MCP pide a `buscar` «ayuda escultura», «ayuda esculpir» o «ayuda barro».

Una `jaula` hace superficies lisas, como una carrocería, con pocos puntos. `vista=franjas` muestra reflejos para comprobar que corren sin quiebres:

```sh
./salida/formir hacer cofre.formir "jaula red Cofre filas=2 espejo=x grueso=2 puntos=0,0,40;60,0,30;0,90,44;60,90,30" "jaula ajustar Cofre detalle=2"
./salida/formir ver cofre.formir Cofre angulos=esquina,arriba vista=franjas --imagen franjas.png
```

`jaula panel Cofre Tapa desde=arriba puntos=x,y;x,y;...` corta una puerta o un vidrio con su ranura y su bisel, y lo deja como pieza
aparte que sigue a la jaula. Necesita una jaula cerrada.

Una nota pegada dice qué cambiar y dónde, sin mandar una imagen. Sigue a su pieza cuando esta cambia:

```sh
./salida/formir hacer mesa.formir "nota poner Mesa/pata.abajo 'más larga' hacia=abajo mm=40"
./salida/formir ver mesa.formir notas
./salida/formir hacer mesa.formir "medir Mesa/pata alto=70" "nota 1 lista"
./salida/formir hacer mesa.formir "nota 1 reabrir 'falta un poco'"
./salida/formir hacer mesa.formir "nota 1 deshacer"
./salida/formir hacer mesa.formir "nota poner Mesa 'aquí choca' toma=noche cuadro=36"
```

`nota 1 deshacer` regresa solo lo que se hizo por esa nota. Las notas no salen en imágenes ni en archivos exportados, y `--revisar`
dice cuáles faltan y cuáles se quedaron sin su pieza. Por MCP se firman como IA, y una IA no aprueba, cambia ni quita las tuyas.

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
  [proyecto/FORMATO.md](../proyecto/FORMATO.md). `versiones/` es el historial en disco y no sabe qué guarda.
- `biblioteca/` tiene piezas y materiales listos para poner en un proyecto. [Cómo funciona](../biblioteca/COMO-FUNCIONA.md).
- `modulos/` instala, enciende y quita lo que no trae la base, como `pantalla`. [Cómo funciona](../modulos/COMO-FUNCIONA.md).
- `puente/` y `puentes/` ponen las piezas y arman escenas en un Godot abierto. Es un módulo aparte. [Cómo funciona](../puentes/COMO-FUNCIONA.md).
- `orden/` construye un proyecto sin abrir la ventana: saca STL, 3MF, GLB o una imagen y puede cambiar medidas al llamarla.
- `revisor/` busca destellos, saltos y ruido en los cuadros de un video. [Cómo funciona](../revisor/COMO-FUNCIONA.md).
- `sonido/` hace por código los sonidos de un corto y los mezcla. Se instala aparte. [Cómo funciona](../sonido/COMO-FUNCIONA.md).
- `estudio/` es la ventana para oír, cambiar y revisar esos sonidos. Se instala aparte.
- `espacio/` lleva esos sonidos a un lugar: distancia, paredes, rebotes y sala, para bocinas o audífonos. [Cómo se usa](../espacio/README.md).
- `pantalla/` prepara una copia de las piezas para verse en un juego o un video. Lo que se imprime no pasa por ahí. Los
  detalles están en [pantalla/COMO-FUNCIONA.md](../pantalla/COMO-FUNCIONA.md).
- `escena/` guarda las tomas: qué hacen la cámara, las piezas y las luces en cada segundo. No depende de la ventana ni del dibujo.
  `escena/efectos.blood` es la única lista de efectos y ajustes: de ahí salen la ventana, las órdenes y el MCP.
- `corto/` guarda los planos, las capas, las transiciones y los sonidos de un video. [Cómo funciona](../corto/COMO-FUNCIONA.md).
- `fisica/` guarda en el proyecto qué piezas se mueven, su movimiento cuadro a cuadro y lo que se tocó. No necesita ningún motor para
  verse. [Cómo funciona](../fisica/COMO-FUNCIONA.md).
- `simulacion/` traduce las piezas a escenas físicas. Limita la memoria de trabajo y suelta la biblioteca al terminar.

## Usarlo

Necesitas Git, `curl`, Clang (LLVM) y Python (`python3` o `python`). En Windows usa Git Bash y ten también las herramientas de C++ de Visual Studio.

```sh
./construir.sh revisar    # revisa el código y las dependencias de la ventana
./construir.sh probar     # pruebas del motor, el dibujo, la ventana, los proyectos y la terminal
./construir.sh ventana    # crea ./salida/formir3d y ./salida/letras
./construir.sh orden      # crea ./salida/formir, que construye proyectos desde la terminal
./salida/formir ejemplos/placa.formir placa.stl placa.png --medida base.ancho=80
./salida/formir ejemplos/placa.formir --espera ancho=60 --espera cuerpos=1   # comprueba cuánto mide
./construir.sh pantalla   # crea ./salida/formir-pantalla, para juegos y video
./construir.sh sonido   # crea ./salida/formir-sonido, los sonidos de un corto
./construir.sh estudio  # crea ./salida/formir-estudio, su ventana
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

Los materiales por fórmula (madera, ladrillo, metal...) llegan a un juego como imágenes si el proyecto lo pide en `pantalla`:
`"hornear": { "cerca": 1, "tope": 2048, "sin": ["Muro"] }`. `cerca` es a cuántos metros debe verse nítida la pieza, `tope` el lado más
grande de sus imágenes y `sin` las que se quedan con su color. En la ventana se enciende en **Módulos**, junto a **Llevar o actualizar**. Cada versión de `--lejos` lleva imágenes más chicas.

La primera vez, `preparar.sh` descarga Blood 0.0.28 a `blood/`, comprueba que sea exactamente la versión esperada y le
aplica los parches. Pesa unos 120 MB. Para usar otro Blood 0.0.28 ya preparado, indica su carpeta en `BLOOD_DIR`.

Las pruebas de `simulacion/` necesitan MuJoCo 4.2.0. En Linux copia `libmujoco.so`; en Windows, `mujoco.dll`, de su [descarga oficial](https://github.com/google-deepmind/mujoco/releases) a `simulacion/terceros/` y usa `./construir.sh fisica`.

## Límites

- El bisel y el redondeo siguen curvas alrededor de una cara plana, no entre dos superficies curvas. Las paredes
  de ese borde pueden tener distinta inclinación, pero no unas subir y otras bajar.
- Las holguras de los bloques y el hueco de USB son supuestos: haz una prueba impresa antes.
- Las medidas de insertos térmicos dependen del fabricante: compruébalas antes de imprimir.
- Falta probar las piezas en una impresión real.

El código de terceros y sus licencias están en [AVISOS.md](../AVISOS.md).
