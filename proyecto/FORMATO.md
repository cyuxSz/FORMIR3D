# El archivo `.formir`

Un proyecto es un texto JSON en UTF-8. Lo puede escribir la app, una persona u otro programa. Solo lleva datos: FORMIR3D nunca
ejecuta nada de lo que haya en él. Todas las medidas van en milímetros, y Z apunta hacia arriba.

```json
{
  "formato": 1,
  "piezas": [
    {
      "nombre": "Placa",
      "pasos": [
        { "nombre": "base", "tipo": "caja", "medidas": { "ancho": 60, "fondo": 40, "alto": 5 } },
        { "nombre": "agujero", "tipo": "cilindro", "modo": "quitar", "medidas": { "diametro": 6, "alto": 7 }, "x": 20, "z": -1 }
      ]
    }
  ]
}
```

## Proyecto

| Campo | Qué es |
|---|---|
| `formato` | `1`; `2` si una pieza va girada o escalada; `3` si hay una escultura; `4` si hay una jaula; `5` si hay un boceto y `6` si hay un barrido, un boceto con `hacer=seccion` o una pieza reflejada; `7` si una pieza lleva `controles`; `8` si hay conjuntos; `9` si hay copias ligadas; `10` si una textura lleva imagen de `aspereza`, `metal`, `emision` u `opacidad`. Obligatorio. Lo pone FORMIR al guardar: un proyecto sin eso nuevo no cambia de formato, y antes de subirlo deja el original en su historial |
| `piezas` | Lista de piezas. Obligatorio |
| `siguiente` | Próximo id libre. Lo lleva la app; a mano se omite |
| `conjuntos` | El árbol de piezas: `[{ "id": 9, "nombre": "Torre", "x": 0, "y": 0, "z": 0 }, { "id": 10, "nombre": "Piso", "en": 9 }]`. `en` es el id del conjunto que lo lleva; una pieza también lo dice con su `en`. `x`, `y`, `z` son su punto de apoyo. Los grupos de los formatos 1 a 7 se convierten solos al abrir |
| `copias` | Copias ligadas: `[{ "id": 12, "nombre": "Piso 2", "en": 9, "de": 10, "x": 0, "y": 0, "z": 3000, "cambios": [{ "que": [4], "color": "#aa3333" }] }]`. `de` es la pieza o el conjunto que copian. En `cambios` va solo lo distinto: `color`, `escala`, `giro`, `semilla`, `pose`; `que` es el camino por ids hasta lo cambiado, vacío si es la copia entera, y `por` la pieza suelta que lo sustituye, `0` si ya no se ve |
| `modulos` | Datos de partes de la app que no todos usan, como la electrónica: `[{ "nombre": "electrónica", "datos": { … } }]`. Puede omitirse |

Los `datos` de un módulo son JSON de cualquier forma. Quien no usa ese módulo no los interpreta: los conserva tal cual, letra
por letra, al guardar.

El módulo `comodo` lo escribe la app. `manos` lista lo que la persona cambió en la ventana: `#7` es una pieza o un paso por su id,
`imagen/noche/lente` un ajuste de una toma y `toma/noche` su cámara y sus luces. Ninguna orden cambia lo que está en esa lista.
`apagados` conserva los valores de un efecto apagado para devolverlos al encenderlo.

El módulo `notas` guarda las notas pegadas: `siguiente`, `cambio` y `notas`. Cada una lleva `id`, `texto`, `estado` (`pendiente`,
`lista`, `otra vez` o `aprobada`), `tipo`, el id de su `pieza` y su `paso`, la `zona` si es una parte de una escultura, y su `punto` en
mm de la pieza, sin giro ni escala. `de` dice quién la dejó (`persona` o `ia`; sin él, la persona). En una toma lleva `toma`, `desde` y `hasta` en
segundos y, si es de un cuadro, `cuadro` y `cps`. `bajo` y `alto` son la caja de lo señalado cuando se puso: con ella el punto sigue a la pieza. El texto
de una nota es solo texto; no se ejecuta.

El módulo `etapas` solo aparece si se usa la guía de etapas. Lleva `objetivo`, `imagen`, `pieza`, `angulo`, `tope`, `cerradas` e `intentos`.
Cada etapa cerrada guarda `estado` (`lista` o `a medias`), `motivo`, `medidas`, `foto` (PNG chico en base64) y `huella`, que es el BLAKE3
de la versión del historial a la que se vuelve. `vuelta` y `hasta` dicen que se está mirando una etapa anterior. Al quitarlas no queda rastro.

## Pieza

| Campo | Qué es |
|---|---|
| `nombre` | Obligatorio |
| `pasos` | Lista de pasos, en orden. El primero debe `unir` |
| `x`, `y`, `z` | Dónde va en el proyecto. 0 si se omite |
| `giro` | `[x, y, z]` en grados: gira primero en X, luego en Y y al final en Z, sobre el origen de la pieza. Se omite si está derecha |
| `escala` | Cuántas veces el tamaño de sus medidas, de 0.001 a 1000. Se omite si es 1 |
| `reflejada` | `true` si la pieza está en espejo. Se omite si no. La pone `colocar … espejo=` |
| `uniones` | Dónde se junta con otras: `[{ "nombre": "boca", "hacia": "arriba", "z": 20 }]`, medido desde la pieza. Dos se unen si miran en sentidos contrarios. Puede omitirse |
| `id` | Número que no se repite en todo el proyecto. Si se omite, la app pone uno |

## Paso

Cada paso es un cuerpo que se junta con lo que ya hay en la pieza.

| Campo | Qué es |
|---|---|
| `tipo` | Uno de la tabla de abajo. Obligatorio |
| `medidas` | Todas las de su tipo y ninguna más, en cualquier orden. Se omite si no lleva. Mayores que 0 y hasta 1,000,000 |
| `modo` | `unir` (si se omite; un agujero siempre quita), `quitar` o `cruzar`, que deja solo lo común |
| `x`, `y`, `z` | El centro de su base. 0 si se omite; pueden ser negativos |
| `nombre` | Para encontrarlo y cambiarle medidas. Conviene que no se repita |
| `id` | Como en la pieza |

| Tipo | Medidas |
|---|---|
| `caja` | `ancho` (X), `fondo` (Y), `alto` (Z) |
| `caja redondeada` | `ancho`, `fondo`, `alto`, `radio`. El doble del radio debe ser menor que las otras tres |
| `cilindro` | `diametro`, `alto`. Queda parado sobre Z |
| `roca` | `diametro` de lado a lado, `semilla` entera, `crateres` hasta 400 y `detalle`, el tamaño de sus triángulos. Queda centrada en su punto |
| `texto` | `alto` de las mayúsculas y `grueso`. Lo que dice va en el campo `texto`, con ñ y acentos. Para grabarlo, `quitar` |
| `agujero` | `hondo`. Lleva `tornillo` (`M2`, `M2.5`, `M3`, `M4`), `boca` (`simple` si se omite, `avellanada`, `cilindrica`, `tuerca` o `inserto`) y `hacia`, el lado al que mira la boca (`arriba` si se omite). `x`, `y`, `z` es el centro de la boca |
| `barra` | `diametro` y `curva`, el radio de cada esquina medido al centro. El recorrido va en el campo `puntos` |
| `barra rectangular` | `ancho`, `alto` y `curva`. También lleva `puntos` |
| `boceto` | `alto` para estirar. Ninguna para girar |
| `barrido` | Ninguna. La receta va en `barrido` |
| `torneado` | Ninguna. Gira sobre Z el contorno del campo `perfil` |
| `jaula` | `detalle`, el lado de los cuadros de la superficie. Lleva el campo `jaula` con `puntos` y `caras` |
| `escultura` | `detalle`, el lado de los triángulos antes de esculpir. Lleva el campo `escultura` con `partes` y `trazos` |

Una `barra` pasa por sus `puntos` y dobla en cada uno. Unida es un asa o un gancho; con `quitar`, un conducto para un cable:

```json
{ "tipo": "barra", "modo": "quitar", "medidas": { "diametro": 6, "curva": 8 }, "puntos": [[0, -16, 8], [0, 0, 8], [0, 0, 25]] }
```

- Los puntos se cuentan desde `x`, `y`, `z` del paso; son de 2 a 100.
- La curva debe ser mayor que la mitad de lo que mide la barra hacia ese lado, y caber entre los puntos. Si el recorrido se cruza consigo mismo, falla.
- Los dos extremos son planos: mételos en la pieza, o sácalos un poco si es un conducto.

El perfil admite de 2 a 1000 puntos; al editarlo se pueden agregar hasta llegar a 100. Un `torneado` sirve para perillas, tapones y rodillos. Cada punto de su `perfil` es `[radio, altura]`, de abajo hacia arriba; el cuerpo es
macizo y se cierra solo hasta el eje:

```json
{ "nombre": "tapón", "tipo": "torneado", "perfil": [[10, 0], [10, 3], [6, 3], [6, 12]] }
```

- Las alturas se cuentan desde `z`. Un radio de 0 solo va al principio o al final, y termina en punta.
- El contorno no puede cruzarse. Para un hueco en el centro, quita otro torneado o un cilindro.

Una `barra rectangular` lleva su `alto` hacia arriba y su `ancho` de lado; si empieza vertical, `ancho` va en X y `alto` en Y. Una canaleta son
dos: una de fuera y otra más angosta que se quita, más arriba y más larga por las dos puntas. Está en `ejemplos/canaleta.formir`.
Dobla a los lados o hacia arriba y abajo, pero no las dos cosas en la misma esquina: así su alto sigue derecho.

Una `jaula` guarda pocas caras que gobiernan una superficie lisa, nunca sus triángulos, y eleva `formato` a `4`:

```json
{
  "nombre": "forma",
  "tipo": "jaula",
  "medidas": { "detalle": 10 },
  "jaula": {
    "espejo": "x",
    "puntos": [[0, 0, 40], [60, 0, 30], [60, 90, 30], [0, 90, 44]],
    "caras": [[1, 2, 3, 4]],
    "filos": [{ "puntos": [2, 3], "radio": 4 }],
    "puntas": [2, 3],
    "zonas": [{ "nombre": "Cofre", "caras": [1] }],
    "grueso": 2
  }
}
```

- Los puntos y las caras se cuentan desde 1. Una cara lleva de 3 a 64 puntos; las de cuatro quedan más parejas.
- Con `espejo`, `x` negativa se dibuja sola y lo que toca `x = 0` queda sin costura.
- Un `filo` va por aristas seguidas; su `radio` es lo redondo que queda, y 0 es lo más vivo que permite el detalle. Una `punta` es una esquina.
- Si la superficie queda abierta lleva `grueso`, hacia dentro; cerrada es maciza.
- `paneles` son contornos vistos desde un lado (`desde`), con `esquina`, `ranura`, `bisel`, `grueso` y `fondo`. La superficie queda con
  su hueco y la tapa es otra pieza, cuya jaula es una copia con `solo`, el nombre del panel, y `de`, el id de la pieza de la que sale.

Una `escultura` guarda partes y trazos de pincel, nunca triángulos, y eleva `formato` a `3` para que una versión anterior no la abra sin conocerla. Si es el primer paso de la pieza, nace fundiendo sus `partes` (`bola`, `capsula` o `caja`, con `suavidad` y `quita` opcionales); si va después de otros pasos, esculpe la pieza que ya hay y no lleva `partes`.

```json
{
  "nombre": "forma",
  "tipo": "escultura",
  "medidas": { "detalle": 2 },
  "escultura": {
    "partes": [
      { "nombre": "Cuerpo", "forma": "bola", "centro": [0, 0, 20], "radios": [20, 30, 18] }
    ],
    "trazos": [
      { "id": 1, "pincel": "inflar", "zona": "Cuerpo", "puntos": [[0, 0, 18]], "radio": 6, "fuerza": 2, "simetria": "x" }
    ]
  }
}
```

- Los pinceles son `jalar`, `inflar`, `alisar`, `pellizcar`, `aplanar`, `surco`, `ruido`, `relieve`, `barro`, `pliegue`, `raspar`, `rellenar`, `capa`, `limpiar` y `unir`, con caída `suave`, `lineal`, `punta` o `plana`.
- `caida` también guarda una curva de 2 a 8 puntos, del centro a la orilla: `"0:1,0.5:0.8,1:0"`. Empieza en `0:`, termina en `1:0` y cada fuerza va de 0 a 1. Sin `caida` vale `suave`; la orden `esculpir` escribe `plana` en `capa`.
- `fuerza` va de 0 a 1 en `jalar`, `alisar`, `pellizcar`, `aplanar`, `raspar` y `rellenar`, y en milímetros en los demás.
- `conserva: true` en `jalar` no agrega volumen y en `alisar` no encoge la forma. Sin él, todo queda como antes.
- Con `zona`, los `puntos` se miden desde el centro de esa parte y la siguen si se mueve; sin `puntos`, el pincel abarca toda la zona con `radio` en su orilla. Una zona o una línea con nombre también sirve: `en=Ala`, `dentro=Ala` o `por=costura`.
- `reglas` guarda esas zonas y líneas. Caben 64. El nombre no se repite con una parte ni con otra regla.
- `tope` fija el máximo de triángulos del paso (si es 0, los que quepan en la memoria libre menos 0.5 GB, y siempre se intenta hasta 1,000,000; una versión anterior no abre más de 2,000,000). No lleva `modo` ni posición.

## Bocetos

El paso guarda las posiciones resueltas en `puntos`. Abrir el archivo conserva esas coordenadas.
Este disco tiene el centro en el origen y deja libres los dos movimientos del centro.

```json
{
  "tipo": "boceto", "nombre": "base", "plano": "xy", "hacer": "estirar", "medidas": {"alto": 3},
  "puntos": [[0, 0]], "trazos": [{"id": 1, "tipo": "circulo", "a": 1, "radio": 12}],
  "reglas": [{"tipo": "radio", "a": 1, "valor": 12}], "siguiente_trazo": 2
}
```

Los planos `xy`, `xz` e `yz` se estiran hacia +Z, −Y y +X. El primer contorno por área es el exterior y los demás son agujeros.
Con `hacer` igual a `girar`, dibuja un solo contorno cerrado. La primera coordenada es el radio, desde cero.
La segunda va sobre el eje de la vuelta completa. El paso puede unir, quitar o cruzar como una caja.

Para crear el disco y cambiar su radio, pasa estas órdenes juntas a `hacer` o `--editar`.
El contorno debe cerrar al final del lote.

```text
pieza Caja
poner Caja boceto nombre=base plano=xy hacer=estirar alto=3
boceto Caja/base punto 0,0
boceto Caja/base circulo 1 12
regla Caja/base radio trazo1 12
medir Caja/base regla1=16
```

- Los puntos y las reglas se cuentan desde 1. `linea 1 2` une los puntos `a` y `b`.
  `arco 1 2 3` va de 1 a 2 alrededor del punto `centro` 3 en sentido antihorario. Añade `horario` para el otro sentido.
  En `circulo 1 12`, `a` es el centro y `radio` vale 12.
- `boceto Caja/base -3` borra el trazo 3 si ya no lo usa ninguna regla.
  `siguiente_trazo` conserva el próximo id. Las caras se llaman `base.trazo1`, `base.trazo2` y así sucesivamente.
- Tras `regla Caja/base` escribe el tipo y las referencias `a` y, si hace falta, `b`.
  `fijo punto1` guarda las coordenadas en `valor` e `y`. `coincidir punto1 punto2` junta dos puntos.
- `horizontal`, `vertical` y `distancia` aceptan una línea o dos puntos. Usa `puntos: true` para referirte a puntos en el archivo.
  En `distancia trazo1 40` y `radio trazo2 8`, `valor` va en mm.
- `paralela`, `perpendicular` e `igual` llevan dos trazos. La igualdad compara largos o radios.
  `angulo trazo1 trazo2 90` mide el giro en grados desde la primera línea. Con una sola línea se mide desde el eje horizontal.
- `tangente trazo1 trazo2` admite línea y curva o dos curvas. Para tangencia interior entre curvas añade `interna`.
- `regla Caja/base -2` quita la segunda regla. Las siguientes bajan un número.
  Si una medida contradice otras, el cambio se rechaza. `--revisar` informa del estado sin cambiar la pieza.
  Un contorno cerrado se puede exportar aunque aún tenga movimientos libres.
  Un proyecto con boceto eleva `formato` a `5`.

### Barridos

```text
poner Asa barrido nombre=asa guia=0,0,0;40,0,30;0,0,60 seccion=circulo,6
editar Asa/asa escala=1;1.3;0.8 gira=0;0;45
poner Casco barrido nombre=c secciones=S1,S2,S3,Otra/S4
```

La guía pasa por los puntos. Usa `camino=recto` para unirlos con rectas y `cierra=si` para volver al inicio sin repetirlo.
La sección se centra en la guía. Admite `circulo,r`, `elipse,a,b` (semiejes), `rect,ancho,alto,redondeo` y un boceto de un solo contorno.
Da una escala general o una por punto. Un giro en grados se reparte por longitud. Una lista da los ángulos en cada punto.

Con `secciones`, los bocetos conservan su posición y plano. Usa `hacer=seccion` sin alto para dibujarlos sin agregar sólidos.
Ponlos antes del barrido en el mismo lote. Los de la propia pieza se leen por nombre en cada cambio.
Los de otra se copian en coordenadas locales al elegirlos. Para actualizar la copia, vuelve a indicar las secciones con `editar`.

Las tapas son planas. Admite `tapas=redondas` o `tapas=no pared=2` para dejar la boca abierta.
Por defecto el círculo tiene 64 lados. `detalle` da el error de cuerda en mm.
Hasta 100 puntos de guía o bocetos, 2048 puntos por sección y 250000 triángulos. Una vuelta cerrada pide al menos tres puntos o secciones y no lleva tapas redondas. El giro llega a 100 vueltas; al cerrar, el giro total completa vueltas.

### Zonas y líneas con nombre

Van con `hacer` o MCP. Nombran una parte de cualquier escultura, también importada. Se guarda la regla y se busca otra vez al cambiar la pieza; si ya no halla su lugar, la orden falla y dice qué la usa.

```text
zona Tapa Bicho crece=Cuerpo.arriba radio=10
linea costura Bicho corte=z,438
zona Ala Bicho dentro=costura hacia=arriba
esculpir Bicho surco por=costura radio=10 fuerza=3
esculpir Bicho inflar en=Tapa radio=3 fuerza=0.4
```

- `zona Nombre Pieza crece=LUGAR radio=30` mide sobre la piel. `hasta=cuello` para en el angostamiento. `zona Nombre Pieza dentro=linea hacia=arriba` toma un lado de una línea cerrada. `hacia` es `arriba`, `abajo`, `frente`, `atras`, `derecha` o `izquierda`.
- `linea Nombre Pieza corte=z,438`, `por=LUGAR;LUGAR` o `entre=ZonaA,ZonaB`. Si salen varias, `cerca=LUGAR`. `por=` lleva al menos dos lugares.
- El lugar puede ser un punto, una parte, `Cuerpo.arriba` o `foto:frente:0.5,0.5`.
- En `esculpir`: `en=Ala`, `en=Ala.arriba`, `dentro=Ala`, `salvo=Ala` o `por=costura`. Repetir el nombre cambia la regla.
- `formir ver mi.formir Bicho` lista zonas y líneas.
- `escultura quitar Bicho/Tapa` borra una zona o línea. Si un trazo u otra regla la usa, falla y dice cuál.

### Trazos editables

Cada trazo tiene un número (`#1`, `#2`…) que no cambia al reordenar. `ver Bicho` los lista y `ver Bicho/#2` da sus valores, listos para pegarlos en `medir`.

```sh
formir ver mi.formir 'Bicho/#2'
formir hacer mi.formir "medir Bicho/#2 fuerza=1.2 radio=5"
formir hacer mi.formir "mover Bicho/#2 0,0,1"
formir hacer mi.formir "mover Bicho/#3 antes=#2"
formir hacer mi.formir "escultura quitar Bicho/#2"
```

- `medir` cambia los valores del pincel: `radio`, `fuerza`, `caida` y los demás que dé `campos inflar` (o el pincel del trazo), menos `en`, `puntos`, `hacia` y `camino`. En `unir`, solo `hasta`; `limpiar` no lleva valores.
- `mover Bicho/#2 dx,dy,dz` desplaza sus puntos en mm. No va con trazos `por=` ni con los de una zona entera, y el primer punto no puede quedar más lejos de la piel que el radio.
- `mover Bicho/#3 antes=#2` o `tras=#2` cambia el orden.
- `escultura quitar Bicho/#2` borra el trazo. `quitar Bicho/#2` no: ese número sería el de un paso.
- En una pieza con escultura, `Pieza/#7` en `medir` y `mover` es el trazo.
- Si el cambio deja una zona o línea sin lugar, o un trazo antes de la zona que usa, se rechaza y el archivo queda igual. `deshacer` regresa el cambio anterior.

### Efectos pintados

`ensuciar`, `trapo`, `rayar` y `escurrir` son pinceles de `esculpir`. Pintan encima sin mover la forma: cambian color, aspereza y un relieve chico de la luz. Llevan lugar, zona, línea, `dentro`, `salvo`, `simetria`, `caida` y `semilla` como los demás, y se corrigen, se ordenan o se quitan por su número.

```text
esculpir Tambor ensuciar en=Cuerpo radio=5 fuerza=0.5 escala=12 semilla=3
esculpir Tambor escurrir por=borde radio=1.2 cuantos=9 largo=60 color=#4a2f1c
esculpir Tambor rayar en=Tapa radio=0.4 cuantos=12 largo=25
esculpir Tambor trapo en=Cuerpo.frente radio=15 fuerza=0.8
```

- `fuerza` va de 0 a 1. `color`, `aspereza` y `grueso` en mm tienen valor de fábrica; `campos ensuciar` los da.
- `encima=1` deja la suciedad solo en lo que mira hacia arriba, como polvo.
- `trapo` quita lo que se puso antes que él, no las rayas ni el material.
- `escurrir` baja hacia el suelo del proyecto, también si la pieza está girada. En lo plano de abajo se detiene.
- Se ven al filmar en el procesador. La tarjeta todavía no los sabe y `--revisar` lo dice. No salen en la ventana ni en un `.glb`, y un vidrio no los muestra.
- En una pieza pintada, el relieve de `pared` y `ladrillo` se queda en la luz y no mueve la forma.

### Lo ya hecho

Junto al historial, `ARCHIVO.historial/hechas/` guarda cómo quedó cada escultura y la malla de las piezas que tardan más de 0.15 s. El siguiente trazo sigue desde ahí y no repite los anteriores. No es parte del proyecto: se puede borrar y sale lo mismo, solo tarda más la primera vez. Lo que cambió, lo dañado y lo de otra versión de FORMIR no se usa.

### Unir cuerpos

`esculpir Pieza unir` junta los cuerpos sueltos de una escultura con un puente donde más se acercan. `hasta=2` es la distancia máxima en mm, mayor que 0. Sin `hasta`, llega al 1 % del lado mayor. Lo encerrado en otro cuerpo se queda aparte. Si la pieza ya es un solo cuerpo, no cambia nada.

```text
esculpir Bicho unir hasta=2
```

### Colocar

`colocar` apoya, reparte o refleja una pieza. Una sola forma por orden: `sobre`, `circulo`, `linea` o `espejo`. Hasta 256 copias. Dice los nombres y la distancia al apoyo o entre orígenes vecinos. Avisa si chocan.

```text
colocar Taza sobre=Mesa en=120,40
colocar Rin sobre=Muro.frente en=0,0,300 giro=30
colocar Pata circulo=4 radio=200
colocar Pata espejo=x
colocar Pata linea=0,0,0;1000,0,0 cada=200
```

- `sobre=Mesa en=120,40` o `sobre=Muro.frente en=0,0,300`. Apoya la base en la primera cara desde `arriba`, `abajo`, `frente`, `atras`, `izquierda` o `derecha`. Z sigue la normal. `giro` va en grados. `hunde=2` o `separa=1`, no los dos.
- `circulo=4 radio=200` incluye el original, desde +X (+Y si `eje=x`). `centro=0,0,0` y `eje=z` si se omiten. `circulo` va de 2 a 257 piezas.
- `espejo=x` o `espejo=x,120` refleja en ese plano y deja la copia con `reflejada`.
- `linea=0,0,0;1000,0,0 cada=200` parte del original en el primer punto. La línea no puede ser más corta que `cada`.

## Acabados

Trabajan la pieza que ya hay en ese momento. No llevan `modo` ni posición.

| Tipo | Medida | Qué elige |
|---|---|---|
| `redondeo` | `radio` | `aristas`, `caras` o las dos |
| `bisel` | `largo`, desde la arista sobre cada cara | `aristas`, `caras` o las dos |
| `vaciado` | `pared` | `caras`: las que deja abiertas; sin ninguna, el hueco queda encerrado. `esquinas`: `rectas` si se omite, o `redondas` |

Una cara se nombra con su paso y hacia dónde mira: `base.arriba`. Los lados son `arriba`, `abajo`, `izquierda` (−X), `derecha`,
`frente` (−Y) y `atras`. Una arista son las dos caras que separa:

```json
{ "tipo": "redondeo", "medidas": { "radio": 4 }, "aristas": [["base.frente", "base.derecha"]] }
```

En una arista, la pared de un cilindro se llama `curva`: `["base.arriba", "agujero.curva"]` es la boca de un agujero y
`["base.arriba", "torre.curva"]`, el pie de una torre. Donde la pared baja se quita material; donde sube, se agrega.

En una `barra` y en un `torneado` cada tramo tiene nombre, en el orden en que se escribió: `asa.tramo1` va del primer punto al segundo. Así se
distinguen las dos patas de un asa:

```json
{ "tipo": "redondeo", "medidas": { "radio": 3 }, "aristas": [["placa.arriba", "asa.tramo1"], ["placa.arriba", "asa.tramo3"]] }
```

En una barra el tramo es la parte recta, no la curva de la esquina. `curva` sigue valiendo si no hay duda de cuál es.

En una arista cerrada, `radio_medio` fija el radio a media vuelta por longitud y vuelve al radio inicial al cerrar. Con `suave=si` la sección usa una curva de grado cinco. Para volver al perfil circular y al radio constante usa `medir Pieza/paso radio_medio=no suave=no`.

Con `caras`, un bisel o un redondeo trabaja todo el contorno de esa cara, con sus rectas, curvas y esquinas, pero no sus agujeros.
Las paredes de ese contorno pueden tener distinta inclinación, como la tapa de una caja con un lado en rampa.
Este bisel evita que la primera capa salga más ancha al imprimir:

```json
{ "tipo": "bisel", "medidas": { "largo": 0.4 }, "caras": ["base.abajo"], "aristas": [["base.abajo", "agujero.curva"]] }
```

- Si un corte partió una cara en varias, se dice cuál con un punto sobre ella, medido desde la pieza: `base.arriba@20,0,5`. Si después
  esa cara cambia de lugar, hay que corregir el punto.
- Para no corregirlo cada vez, `base.arriba@todas` trabaja todas las partes y `base.arriba@cerca:20,0,5`, la más cercana a ese punto,
  aunque el punto quede fuera. Si dos quedan igual de cerca, falla. En una arista basta escribirlo en una de sus dos caras.
- Al guardar, la app cambia el nombre del paso por su id (`#2.arriba`), que no cambia aunque el paso se llame de otra forma.
- Se trabajan aristas rectas entre caras planas y bordes curvos de una cara plana. Haz los bordes después de redondear las esquinas:
  el contorno las sigue.
- Un arco se trabaja solo si termina en esquinas contra caras planas. Si sigue sin esquina en otra arista, como en una ranura, o
  termina en otra curva, elige todas las aristas de ese borde o, si es el de afuera, su cara en `caras`.
- El filo que deja un bisel en la boca de un agujero se nombra con el paso del bisel: `["base.arriba", "bisel.curva"]`.
- Si una elección ya no existe o hay varias iguales, falla y lo dice; nunca elige otra por su cuenta.
- Un vaciado sirve con torres, agujeros y entrantes. Donde no caben dos paredes la pieza queda maciza, y el hueco puede salir en
  varias partes. Con `"esquinas": "redondas"` la pared mide lo mismo alrededor de un entrante; rectas, ahí es más gruesa.
- Si una forma no se puede vaciar limpia, la pieza se exporta maciza y se avisa. Si las redondas no salen, quedan rectas y se avisa.

## Consejos

- Para hacer un agujero, el cuerpo que quita debe salir un poco por los dos lados: con una placa de 5, un cilindro de alto 7 que
  empieza en `z` -1.
- Dos cuerpos que se unen deben compartir volumen, no solo tocarse.
- Un campo mal escrito se rechaza y se dice cuál fue, para que un error de dedo no pase en silencio.

## Editar sin ventana

`formir --editar archivo.formir "orden" ["orden" …]` crea el proyecto si falta. Aplica el lote en memoria, construye
cada pieza y guarda por el historial del proyecto. Si falla una orden o una pieza no se construye, identifica la orden y
deja el archivo intacto. Termina con 0 si guarda, 2 si la sintaxis es incorrecta y 1 si el cambio o el guardado falla.
Las mismas órdenes van en `formir hacer` y por MCP. Zonas, líneas, unir, estilo y esqueleto se piden con `hacer`.

```sh
formir --editar asa.formir "pieza 'Mi soporte'" "poner 'Mi soporte' caja nombre=base ancho=90 fondo=24 alto=5"
formir --editar asa.formir "poner barra nombre=asa diametro=10 curva=12 puntos=-28,0,2;-28,0,32;28,0,32;28,0,2"
formir asa.formir --aristas --pieza "Mi soporte"
formir --editar asa.formir "mover asa 1,0,0" "poner redondeo radio=3 aristas=base.arriba|asa.tramo1;base.arriba|asa.tramo3"
```

| Orden | Efecto |
|---|---|
| `pieza Nombre` | Agrega una pieza vacía. Ponle el primer cuerpo en el mismo lote |
| `quitar Pieza` o `quitar Pieza/paso` | Borra la pieza o el paso |
| `poner Pieza tipo nombre=… medida=valor …` | Agrega un paso con todas las medidas de su tipo. El nombre es opcional |
| `medir Pieza/paso medida=valor …` | Cambia medidas o coordenadas. En un vaciado, también `esquinas=redondas` |
| `medir Pieza/#7 campo=valor …` · `mover Pieza/#7 …` | Corrige o mueve un trazo de escultura. Ver arriba |
| `campos [tipo\|Pieza/paso] [--json]` | Dice qué se puede editar |
| `mover Pieza[/paso] dx,dy,dz` | Suma el desplazamiento |
| `llevar Pieza[/paso] x,y,z` | Fija la posición. La del paso se mide desde la pieza |
| `girar Pieza grados [eje=z] [centro=x,y,z]` | Suma un giro. Un grupo gira junto. `girar Pieza a=0,0,45` deja ese giro |
| `escalar Pieza veces` | Multiplica su tamaño, también roscas y paredes. `escalar Pieza a=1` lo regresa |
| `alinear Pieza [con=Otra] [x=…] [y=…] [z=…]` | La mueve según las cajas que envuelven a las dos: `min`, `centro` o `max` igualan ese lado; `antes` o `despues` la pegan. Sin `con`, respecto al cero: `z=min` la apoya en el piso |
| `colocar Pieza sobre=Mesa en=0,0` | Apoya, reparte en círculo o línea, o refleja. Ver arriba |
| `poner Pieza barrido …` | Sigue una guía o une bocetos. `editar Pieza/paso` cambia la receta |
| `zona Nombre Pieza …` · `linea Nombre Pieza …` | Nombra una zona o una línea de una escultura |
| `esculpir Pieza unir [hasta=2]` | Junta los cuerpos sueltos de una escultura |
| `estilo crear\|usar\|cambiar\|guardar\|mezclar\|quitar` | Elige cómo debe verse todo. Ver `estilos/COMO-FUNCIONA.md` |
| `esqueleto TOMA NOMBRE …` | Juntas con topes y, si se pide, piel. Ver `pantalla/COMO-FUNCIONA.md` |
| `sigue TOMA Rueda.giro y = grados(camino(Moto) / 310)` | Un campo sigue a otros en toda la toma. `sigue TOMA CAMPO quitar` lo suelta. Ver `pantalla/COMO-FUNCIONA.md` |
| `copiar Pieza x,y,z [veces=N]` | Copia la pieza con su aspecto; cada copia queda a esa distancia de la anterior |
| `copiar Torre/Piso ligada=si cada=0,0,3000 veces=9` | Copias que siguen al original y solo guardan su lugar |
| `cambiar 'Torre/Piso 4' color=#a33 solo=si` | Cambia nada más esa copia o algo de adentro: `color`, `escala`, `giro`, `semilla`, `pose=brazo:0.5`. Sin `solo=si` cambia el original y todas. Otra orden sobre algo de adentro suelta solo esa rama |
| `material Nave/*/Tornillo color=#333` | Cada `*` vale por un nivel o por parte de un nombre: toma todas las que van con la ruta |
| `soltar 'Torre/Piso 4'` | Esa copia, o solo esa rama de ella, deja de seguir al original |
| `agrupar Grupo Pieza Pieza …` | Junta piezas. `mover`, `girar`, `escalar`, `alinear`, `quitar`, `copiar` y `material` aceptan el nombre del grupo |
| `conjunto Torre/Piso que=Muro,Balcon en=0,0,0` | Crea un conjunto dentro de otro o le suma piezas y conjuntos. `sale=` los saca, `nombre=` lo renombra y `dentro=Casa` lo cambia de dueño |
| `desagrupar Grupo` | Las piezas dejan de ir juntas y se quedan donde están |
| `material Pieza[/paso] [listo] [color=#ffcb2e aspereza=0.4 …]` | Pone un material listo, un color o los dos |
| `punto Pieza/paso N x,y,z` | Cambia el punto N, desde 1 |
| `punto Pieza/paso +N x,y,z` | Inserta después del punto N |
| `punto Pieza/paso -N` | Quita el punto N |

Con una sola pieza se puede omitir su nombre antes del tipo o del paso. Para nombres con espacios usa comillas
simples dentro de la orden, como `medir 'Mi soporte'/'base ancha' alto=7`. El paso también puede indicarse con `#id`.
Los tipos de dos palabras pueden ir juntos entre comillas simples o separados. Usa punto decimal.

En `poner` se aceptan los campos de las tablas de arriba, incluidos `modo=quitar`, `x=`, `y=`, `z=`, `texto='Mi caja'`,
`tornillo=M3`, `boca=simple` y `hacia=arriba`. Separa los puntos o las caras con punto y coma, como en
`perfil=10,0;10,3;6,12` o `caras=base.arriba;base.frente`. En un perfil, `punto` acepta `radio,altura` o `radio,0,altura`.
Los acabados no se mueven. El vaciado solo admite `caras` y `esquinas`.

`formir archivo.formir --aristas [--pieza nombre]` imprime una línea por arista identificable con su referencia
para `aristas=` y su largo en mm, separados por tabuladores. Si hay varias piezas y no se pidió una, primero va el
nombre de la pieza. Las curvas se miden sumando los segmentos de la malla.

## Qué se puede editar

`campos` dice qué valores lleva cada cosa. No cambia el proyecto.

```sh
formir campos
formir campos inflar
formir campos mi.formir Tapa/base
formir buscar mi.formir campos caja --json
formir hacer mi.formir "campos Tapa"
```

- Sin nada, lista los tipos: pasos, `pieza`, pinceles, `luz sol`, `luz punto`, `camara`, `toma`, `material` y sus clases.
- Con un tipo, da los nombres y unidades de sus campos.
- Con `Pieza` o `Pieza/paso` del proyecto, da además el valor actual.
- `--json` agrega rango, valor de fábrica, si es obligatorio y qué hace cada campo.
- También va en `--editar` y por MCP, en `hacer` o en `buscar`.

## Comprobar cuánto mide

`--espera` compara lo construido con lo que debe medir. Sirve para una revisión automática o para otro programa. Abajo
dice cómo crear `formir`.

```sh
./salida/formir ejemplos/caja.formir --espera Tapa.ancho=60 --espera Tapa.cuerpos=1 --espera piezas=2
./salida/formir ejemplos/placa.formir placa.stl --espera ancho=60 --espera "volumen=11.8:0.2"
```

| Medida | Qué es |
|---|---|
| `ancho`, `fondo`, `alto` | Lo que ocupa en X, Y y Z, en mm |
| `volumen` | En cm³ |
| `agujeros` | Cuántos la atraviesan de lado a lado. Un agujero que no llegó no cuenta; el hueco de un asa, sí |
| `cuerpos` | Pedazos separados. Si una pieza debe salir en uno y da 2, algo quedó flotando |
| `piezas` | Cuántas hay; va sin nombre de pieza |

- Con `Tapa.ancho` se mide esa pieza; con `ancho`, todas juntas en su lugar, o la de `--pieza`.
- Después del valor puede ir la tolerancia: `80:0.5`. Si se omite es 0.01, y `:0` pide el valor justo.
- También comprueba que la malla quede cerrada.
- Si algo no cumple, dice todo lo que falla con lo esperado y lo medido, termina con código 1 y no guarda ningún archivo. Una orden mal escrita
  termina con código 2.

## Construirlo sin ventana

```sh
./construir.sh orden                                   # crea ./salida/formir
./salida/formir ejemplos/placa.formir                  # revisa y dice cuánto mide
./salida/formir ejemplos/placa.formir placa.stl placa.png
./salida/formir ejemplos/caja.formir tapa.3mf --pieza Tapa
./salida/formir ejemplos/placa.formir ancha.glb --medida base.ancho=80 --medida "agujero derecho.diametro=8"
```

`--ajuste 1` dice qué piezas chocan, dónde y cuánto, y cuáles quedan a 1 mm o menos de otra.

`--medida` cambia una medida o una posición solo en esa salida; el archivo no se toca. El paso se nombra por su nombre o su `id`; si
dos piezas tienen un paso que se llama igual, escribe antes la pieza: `Tapa/borde.alto=4`. Si algo no sirve, dice en qué paso y
medida, termina con código 1 y no guarda ningún archivo.

En 3MF cada pieza sale como un objeto aparte, con su nombre, para que el laminador las pueda acomodar. STL y GLB llevan todo junto; en
el GLB se llama como la pieza o, si son varias, como el archivo del proyecto. El
STL y el GLB usan números de 32 bits: si una pieza está tan lejos del origen que se deformaría más de 0.01 mm,
o más de una millonésima de su diagonal si es muy grande, no se guarda y lo dice.
Los archivos se guardan en orden; si uno falla, el aviso dice cuáles sí quedaron. El mismo proyecto da siempre los mismos bytes.
