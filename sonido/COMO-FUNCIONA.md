# Sonido
Los sonidos se hacen por código o con las grabaciones que tenga la persona en su PC; la app no trae ninguna. En el corto se guarda la receta, no el audio: se puede cambiar siempre y la misma receta da los mismos bytes.

```sh
formir corto mi.corto "sonido hecho='taller ambiente' pista=ambiente sube=2s baja=2s"
formir corto mi.corto "sonido hecho='choque velocidad=0.8 destruccion=0.6' plano=choque desde=1.25s"
formir sonido proponer mi.corto contactos.json caida     # un sonido por cada contacto que se vaya a oír
formir sonido mezclar mi.corto video --pistas            # video/sonido.wav y una pista por tipo
formir pantalla mi.corto video                           # los cuadros y la orden que los junta con ese sonido
```

- `cuerpo.blood`: qué tonos tiene una pieza por su material, forma y tamaño.
- `golpe.blood`: de un contacto a la onda. Lo que las piezas pasan tocándose decide el brillo.
- `taller.blood`: los efectos aprobados al escuchar y el choque de rocas.
- `receta.blood`: el renglón que se guarda en el corto.
- `clima.blood`: viento, lluvia y truenos por código.
- `contactos.blood`: del registro de la física a sonidos propuestos. Lo débil junto a un golpe fuerte se quita.
- `huellas.blood`: de los pasos que mueven la cámara a sonidos propuestos.
- `capas.blood`: sonidos armados con grabaciones y recetas, en un archivo `.capas` que se corrige a mano.
- `oye.blood`: por dónde llega un sonido y qué se calla en el vacío.
- `musica.blood`: música escrita como texto y tocada con instrumentos SFZ.
- `limpia.blood`: copias de un instrumento grabado sin retumbo ni ruido de fondo.
- `sinte.blood`: instrumentos por código y tratamientos para la música.
- `lugar.blood`: de qué lado y qué tan lejos se oye cada sonido, según la cámara.
- `revision.blood`: volumen final y avisos de la mezcla.
- `renglones.blood`: cambiar un `.capas` o `.musica` sin reescribirlo.
- `servir.blood`: las mismas órdenes por MCP.
- `mezclar.blood`: cada sonido en su muestra exacta, a 48 kHz.

**Choque de rocas.** `velocidad`, `destruccion` y `tamano` van de 0 a 1. Justo antes del golpe lo demás baja 9 dB para que se note; `fondo=0` lo apaga. Dos rocas de un metro o más lo usan solas al proponer: cuantos más trozos deja el golpe, más destrucción. De esos trozos solo suenan aparte los seis más fuertes, separados y más bajos; los demás ya van en el choque.

**Grabaciones.** `FORMIR_BANCO` es una carpeta con WAV y un `banco.lista`, un renglón por sonido: `nombre|archivo|licencia`. Con ella, `choque`, `piedra` y los golpes de piedra contra piedra usan grabaciones. Si falta alguna, salen por código y se avisa; `con=codigo` lo pide siempre, también en `abrir`: sale una sola capa que hace la receta.

```sh
formir sonido banco piedra                                   # qué grabaciones hay
formir sonido hacer "piedra rompe tamano=400 con=cine" a.wav  # golpe, rompe o caen; natural o cine
formir sonido abrir "choque velocidad=1" mio.capas            # las capas, para cambiarlas
formir corto mi.corto "sonido hecho='armado mio.capas' plano=choque"
```

Sin `con`, una piedra de 25 cm o más va como en el cine. Cada semilla toma otro golpe grabado.

**Música.** Un `.musica` es texto: el tempo, una `voz` por instrumento y sus notas. `de=` es un instrumento de `banco.lista` o un `.sfz` de la carpeta del proyecto. Las notas van como `do4:2` (nota, octava y tiempos), `-:1` es silencio y `re3+fa3:4` un acorde; `fuerza=50~100` crece. Sin los instrumentos, el corto se mezcla sin esa música y lo avisa.

```
musica tempo=60 dura=15 sala=3
voz chelos de=orquesta-chelos nivel=0.7 lado=0.2
toca chelos notas=re3:4,la3:2,re3+la3:4 fuerza=50~90
```

```sh
formir corto mi.corto "sonido hecho='musica tema.musica' pista=musica"
formir sonido ver tema.musica                    # cada renglón con su número
formir sonido cambiar tema.musica 2 nivel=0.5    # solo ese campo; `lado=` lo quita
```

**Otra estética.** `de=sinte-bajo`, `sinte-colchon`, `sinte-pulso`, `sinte-campana`, `sinte-bombo`, `sinte-caja`, `sinte-platillo` y `sinte-bateria` salen por código y no piden banco. `trato=` cambia el carácter de una voz o de toda la música sin cambiar su volumen, y se juntan con `+`:

| Trato | Qué hace |
|---|---|
| `cinta` | el tono flota un poco, se calienta y pierde brillo |
| `lejos` | como si sonara en el cuarto de junto |
| `latido` | se hunde en cada tiempo y vuelve |
| `eco` | repite a tres cuartos de tiempo, de un lado al otro |
| `ancho` | suena a más músicos tocando lo mismo |
| `crece` | suave es oscuro, y se abre al subir |
| `espacio` | un lugar enorme que tarda nueve segundos en callar |
| `aliento` | se oye el aire del arco o del soplo, muy cerca |
| `pegada` | el golpe pega más y el tambor tiene más cuerpo |
| `fieltro` | un piano íntimo: tapado, con cuerpo y muy cerca |
| `rugido` | una flauta u oboe soplados hasta sonar a metal |
| `bramido` | trombones o tuba con su octava de abajo, sin alargar la nota |
| `canta` | unas cuerdas que parecen decir «a» |
| `resina` | el roce del arco al frente; mejor con `seco=si` |

**Batería.** `de=orquesta-percusion` toca la grabada del banco, y `de=sinte-bateria` la hace por código. Las dos se escriben por nombre: `notas=bombo:1,caja:0.5,bombo+choque:2`. Hay `bombo`, `aro`, `caja`, `redoble`, `tambor`, `gong`, `crece`, `choque`, `platillo`, `pandero`, `conga`, `tumba`, `yunque`, `claves`, `tronco` y `triangulo`. Ningún golpe se repite igual.

**Gong.** En `voz metales de=sinte-bateria florece=si`, solo cambia `gong`. Su grave alimenta el brillo. Cuanto más suave el golpe, más tenue y tardío el brillo. Omitir el campo equivale a `florece=no`. En las demás voces se omite.

**Coro y órgano.** `de=sinte-coro` son nueve personas por nota; `dice=o~a` en un renglón `toca` cambia la vocal a mitad de la frase (`a e i o u`). `de=sinte-organo` tiene tubos de 32 a 1 pie: es el fondo que las grabaciones no dan, y más fuerte abre más tubos.

**Efectos que se tocan.** Van como cualquier voz, con nota, duración y fuerza:

| Voz | Qué es |
|---|---|
| `sinte-hondo` | golpe grave que baja dos octavas y se queda en la nota; mejor `re1` a `mi1` |
| `sinte-filo` | dos aceros que chocan; la nota da el tamaño y la fuerza, cuánto dura |
| `sinte-viento` | aire en ráfagas; la nota mueve su altura |
| `sinte-lluvia` | fondo y gotas sueltas; más fuerza, más gotas |
| `sinte-fuego` | soplo grave y chispas en grupos |
| `sinte-subida` | sube hasta la nota y calla justo al terminar: ponla antes del golpe |

**Estirar.** `estira=10` en una `voz` alarga cada sonido diez veces sin cambiar su tono (1 a 40). Vuelve un fondo un piano, un gong o unas cuerdas.

**Acelerar y abrir.** `acelera=16:80,32:135` en `musica` lleva el tempo de un punto a otro (tiempo:pulsos por minuto). `brillo=0:450,32:6500` en `musica` o en una `voz` abre el sonido poco a poco: se siente más intenso sin subir el volumen.

**Notas largas que crecen.** `mueve=0:0.2,16:1,24:0.3` en una `voz` sube y baja su volumen: en qué tiempo y cuánto. Con `trato=crece` también se abre su brillo. Es lo que separa una orquesta de un teclado.

**Cada golpe en su cuadro.** A 24 cuadros por segundo un golpe cae entre dos cuadros, y si suena en su instante exacto se oye antes de verse. `proponer` lo pasa al primer cuadro que lo enseña, entre 0 y 15 ms después, y mueve juntos los rebotes de una pieza para que sigan separados casi igual. `--cuadro no` lo apaga. `formir sonido alinear mi.corto` hace lo mismo en un corto ya hecho; lo que una persona fijó se queda.

**Con qué pega.** `golpe acero 45x7x7 madera 900x500x20 choca=1 parte=cabeza` deja que mande la pieza ligera: la cabeza canta, la punta es más aguda y corta, y de lado tabletea. La mesa queda como un golpe grave y breve; `apoya`, de 0 a 1, dice cuánto se oye. `parte=diente` es el diente de un engrane que entra. `proponer` usa la `parte` que diga el contacto, y un metal chico sobre madera sin ese dato cae de lado.

**Pisadas de cámara.** `proponer … --pisadas si` lee los pasos que mueven la cámara de la toma y les pone sonido donde cae cada uno: suela de goma si va en la mano, pata de acero si la lleva una máquina que anda. `persona` y `maquina` lo deciden a mano; `--suelo` es madera (de fábrica), piedra, metal o tierra. La suela también va suelta: `pisada suelo=madera fuerza=0.7 semilla=3` es el talón, la planta entre 60 y 110 ms después y un roce corto. Suenan en su instante exacto y se omiten si el registro ya trae un golpe de pata a menos de 60 ms. Sin la opción no se agregan ni se tocan los que ya estén; `--pisadas no` los quita. Al revisar, una cámara que da pasos sin sonido se avisa como `pisadas`.

**Una máquina que camina.** Cada pata es su propio golpe con `parte=pata`: llega de punta y se acuesta. Suena en su instante exacto, sin esperar al cuadro, porque baja frenando. Mientras va en el aire, `articula dura=0.2 gira=22` es su junta: el tono sube y baja con su velocidad. En el registro de contactos es `tipo: "articula"`.

**Industrial de cine.** `proponer … --estilo industrial` cambia toda la escena: a cada golpe con `parte` le suma una masa grave y la cola de una estructura de acero en una nave grande; a los engranes les pone `engrana`, su carga continua que sube hasta que entra cada diente; y al fondo, `fabrica`. `--cine 0..1` dice cuánto (0.6 de fábrica). También sirve suelto: `cine=0.6` en un golpe con `parte`, `articula` o `engrana`. Sin el estilo nada cambia.

**Puertas.** `puerta de=madera|acero masa=25 choca=0.8` no es un golpe de lámina: da tres o cuatro golpes casi iguales en una décima de segundo (la lengua del pestillo, la hoja, su rebote en el marco y el pestillo que cae), la manija tiembla y todo se calla en un cuarto de segundo. Sus números salen de medir puertas grabadas. `abre=1.3` la deja oírse venir esos segundos, con `bisagra=0..1`; el golpe sigue siendo el instante del cuadro. Al proponer, lo que se llama puerta, compuerta, portón o escotilla y mide 40 cm o más la usa solo.

**Golpes con peso.** Tres controles sueltos, apagados de fábrica. `filo=si` en un golpe baja solo su punta, hasta 10 dB, para que lo demás llegue a su volumen; sin él, una punta muy alta deja el golpe entero bajo. `soporte=si` suma el grave de la mesa, el marco o la caja que lo apoya, con sus múltiplos hechos del mismo tono, así también lo da una bocina de laptop. `corto lugar=taller` pone un solo cuarto para todos los golpes en vez de uno por golpe; hay `taller`, `cabina`, `tunel`, `exterior` y `no`, y con `--pistas` sale aparte como `lugar.wav`. `proponer … --estilo pesado` es el industrial con filo en todos los golpes y soporte solo en lo que empuja de verdad algo pesado; los engranes quedan igual; un tornillo ya trae su cuerpo. Los tres solo quitan o suman después del contacto: nada suena antes de su cuadro.

**Una voz que entra poco a poco.** `sube=3` en un renglón `voz` es lo más que puede crecer, en decibeles por segundo. En 0, como siempre.

**Cuerdas que siguen sonando.** `resuena=si` en una `voz` de guitarra, arpa o vibráfono deja sonar cada nota hasta que se vuelve a tocar su cuerda. Sin él la nota se apaga al acabar su tiempo y se oye el corte; al revisar se avisa como `cortada`.

**Grabaciones limpias.** `limpiar guitarra.sfz limpia.sfz` escribe una copia del instrumento y no toca las originales. A cada nota le quita lo que suena debajo de ella (la sala), le baja el soplido que queda entre sus armónicos, la termina antes de un ruido ajeno y empareja su fuerza con las de su capa; la ganancia queda en `volume=`, para corregirla a mano. `--soplido 0..40` dice cuántos decibeles bajarlo (30 de fábrica; 0 lo deja). Es para lo que tiene nota: a un platillo o un tambor no se le quita soplido. En arcos y vientos usa poco, porque el aire y la cerda son parte del sonido. Una nota que truena al empezar, mucho más seca que sus vecinas, se cambia por la de al lado. Si una cuerda o lámina trae soplido, al revisar se avisa como `soplido`; si trae un salto seco al empezar, como `chasquido`.

**Alma.** `alma=0.5` en el renglón `musica`, de 0 a 1, la toca como una persona: la frase se demora al empezar y al cerrar, los tiempos fuertes pesan más, los acordes de piano y arpa se abren, la nota de arriba canta y cada voz crece y baja. En 0 todo va parejo, y al revisar se avisa como `plana`.

**Una piedra que cae.** `piedra cae tamano=4000` es una sola piedra que pega y queda entera: un golpe corto. Desde un metro se acomoda después con un rebote corto y más chico; `rebota=si` o `rebota=no` lo decide. `piedra rompe` y `choque` son para lo que se destruye. `proponer` escoge según si la física dice que se partió.

**De dónde viene.** Un sonido con `punto=x,y,z` (milímetros, en el mundo de su toma) se coloca según la cámara de esa toma, y si la cámara se mueve la sigue. `proponer` pone el punto solo, con lo que dice el registro de contactos. Lo que la cámara mira de frente queda a su volumen de siempre. La música, la voz y lo que se oye por contacto, cabina, traje o radio no se mueven.

| `corto oido=` | Cómo se oye |
|---|---|
| `bocinas` | lo normal: la orilla de la pantalla se oye en la orilla, baja 3 dB al doble de distancia y llega junto con la imagen |
| `audifonos` | igual, y además cada oído oye en su momento |
| `real` | baja 6 dB al doble de distancia, pierde agudos y llega tarde |
| `no` | todo al centro |

**Clima.** `clima` hace viento, lluvia y truenos sin grabaciones, los tres juntos o por separado. Dura lo que su lugar en el corto.

```sh
formir sonido hacer "clima viento=9 silba=0.4 hojas=0.5" viento.wav
formir sonido hacer "clima viento=4 lluvia=0:5;8:40 sobre=metal+charco rayos=2 lejos=1700 dura=20" lluvia.wav
formir corto mi.corto "sonido hecho='clima de=mi.formir toma=Bandera hojas=0.6' plano=bandera"
```

| Campo | Qué es |
|---|---|
| `viento`, `rafagas` | m/s de media, y de 0 a 1 cuánto cambia. Hay rachas de décimas, de segundos y de medio minuto |
| `silba`, `canto` | silbido en orillas y cables de `canto` mm: más viento o más delgado, más agudo |
| `hojas`, `hueco` | hojas que se rozan, y el aire en una chimenea o una ventana |
| `lluvia`, `sobre` | mm por hora, sobre `hoja`, `metal`, `vidrio`, `tierra` o `charco`; se juntan con `+` |
| `truenos`, `lejos` | cuántos por minuto y a unos cuántos metros: cerca es un chasquido, lejos un retumbo largo |
| `rayos` | los segundos en que se ve cada rayo, `2;7`. Su trueno llega un segundo después por cada 343 m de `lejos` |
| `de`, `toma` | sopla el viento de esa toma (`efecto TOMA viento` o el de sus telas): se oye la ráfaga que se ve. `punto=x,y,z` dice dónde y `desde`, en qué segundo de la toma empieza |

`viento` y `lluvia` cambian con el tiempo: `lluvia=0:2;8:40`. Con una toma, `viento` solo cambia la velocidad media. Suena más parejo que una grabación buena.

**Volumen final.** `formir corto mi.corto "corto perfil=redes"` deja la mezcla en -14 LUFS; `juego` en -18 y `cine` en -23. Lo que pasaría del pico se aprieta un instante y las pistas separadas bajan igual. Sin perfil no cambia nada.

**Revisar.** `formir sonido revisar mi.corto` da un renglón de resumen y uno por aviso, y sale con código 1 si hay alguno. `--sin tapado,hueco` los apaga.

| Aviso | Cuándo |
|---|---|
| `tapada` | una nota de menos de 10 s de `efectos-practicos`, `efectos-ambientes`, `sinte-viento`, `sinte-lluvia` o `sinte-fuego` no sube 4 dB en ninguna banda (40–250, 250–1000 y 1000–6000 Hz) durante su primer segundo. Se compara la música con y sin esa voz antes de la sala común. `--sin tapada` lo apaga. |
| `flojo` | la punta de un golpe lo deja 6 dB o más bajo su volumen; `filo=si` lo corrige |
| `salas` | 8 golpes o más traen cada uno su cuarto; `corto lugar=` los junta |
| `puerta` | algo que se llama puerta, compuerta, portón o escotilla suena con `golpe`, como lámina |
| `delgado` | un golpe con empuje de 1 N·s o más pega en algo de 20 kg o más sin `soporte=si` |
| `brusca` | una voz con `trato=canta` crece 6 dB o más en medio segundo cuando ya venía sonando; `sube=` lo corrige |
| `tapado` | un efecto queda 10 dB bajo los demás en todas sus bandas; dice cuál lo tapa |
| `voz` | se pierde en más de 30 % de lo que dice |
| `junto` | más de cinco efectos fuertes a la vez |
| `hueco` | un segundo o más sin ni siquiera ambiente; el vacío real no cuenta |
| `descanso` | más de 20 s sin un segundo de calma |
| `corrido` | los dos lados se cancelan y en una sola bocina se perdería |
| `adelantado` | un golpe se oye antes del cuadro que lo enseña; `alinear` lo corrige |
| `pisadas` | la cámara de un plano da pasos que no suenan; `proponer … --pisadas si` los agrega |
| `gong` | un gong de `sinte-bateria` sin `florece=si` |
| `plana` | una música de 8 segundos o más sin `alma` |
| `clic`, `tarde` | un salto brusco en la onda; un sonido que empieza después del final |

**Con una IA.** `formir-sonido --mcp CARPETA` abre una sola herramienta, `sonido`, que recibe varias órdenes de una vez. Solo toca esa carpeta.

**En una ventana.** [`estudio/`](../estudio/) abre un `.corto`, `.musica` o `.capas`, deja oír cada cosa sola o todo junto y cambiarla. Corre las mismas órdenes y todo se deshace.

**Espacio.** Un plano con `espacio=real` calla lo que va por el aire. Se oye lo que diga por dónde llega: `oye=contacto`, `cabina`, `traje` o `radio`. La música y la voz de la pista `voz` no se callan. Con `espacio=cine` todo suena.

**Proponer no pisa lo hecho a mano.** Un sonido propuesto que alguien cambió se queda como está y uno que quitó no vuelve.

**Sin el módulo**, el corto se abre y se filma igual; `formir pantalla` avisa qué falta para que lleve sonido.
