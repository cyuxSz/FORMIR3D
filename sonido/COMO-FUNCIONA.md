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
- `contactos.blood`: del registro de la física a sonidos propuestos. Lo débil junto a un golpe fuerte se quita.
- `capas.blood`: sonidos armados con grabaciones y recetas, en un archivo `.capas` que se corrige a mano.
- `oye.blood`: por dónde llega un sonido y qué se calla en el vacío.
- `musica.blood`: música escrita como texto y tocada con instrumentos SFZ.
- `revision.blood`: volumen final y avisos de la mezcla.
- `renglones.blood`: cambiar un `.capas` o `.musica` sin reescribirlo.
- `servir.blood`: las mismas órdenes por MCP.
- `mezclar.blood`: cada sonido en su muestra exacta, a 48 kHz.

**Choque de rocas.** `velocidad`, `destruccion` y `tamano` van de 0 a 1. Justo antes del golpe lo demás baja 9 dB para que se note; `fondo=0` lo apaga. Dos rocas de un metro o más lo usan solas al proponer: cuantos más trozos deja el golpe, más destrucción. De esos trozos solo suenan aparte los seis más fuertes, separados y más bajos; los demás ya van en el choque.

**Grabaciones.** `FORMIR_BANCO` es una carpeta con WAV y un `banco.lista`, un renglón por sonido: `nombre|archivo|licencia`. Con ella, `choque`, `piedra` y los golpes de piedra contra piedra usan grabaciones. Si falta alguna, salen por código y se avisa; `con=codigo` lo pide siempre.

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

**Volumen final.** `formir corto mi.corto "corto perfil=redes"` deja la mezcla en -14 LUFS; `juego` en -18 y `cine` en -23. Lo que pasaría del pico se aprieta un instante y las pistas separadas bajan igual. Sin perfil no cambia nada.

**Revisar.** `formir sonido revisar mi.corto` da un renglón de resumen y uno por aviso, y sale con código 1 si hay alguno. `--sin tapado,hueco` los apaga.

| Aviso | Cuándo |
|---|---|
| `tapado` | un efecto queda 10 dB bajo los demás en todas sus bandas; dice cuál lo tapa |
| `voz` | se pierde en más de 30 % de lo que dice |
| `junto` | más de cinco efectos fuertes a la vez |
| `hueco` | un segundo o más sin ni siquiera ambiente; el vacío real no cuenta |
| `descanso` | más de 20 s sin un segundo de calma |
| `corrido` | los dos lados se cancelan y en una sola bocina se perdería |
| `clic`, `tarde` | un salto brusco en la onda; un sonido que empieza después del final |

**Con una IA.** `formir-sonido --mcp CARPETA` abre una sola herramienta, `sonido`, que recibe varias órdenes de una vez. Solo toca esa carpeta.

**En una ventana.** [`estudio/`](../estudio/) abre un `.corto`, `.musica` o `.capas`, deja oír cada cosa sola o todo junto y cambiarla. Corre las mismas órdenes y todo se deshace.

**Espacio.** Un plano con `espacio=real` calla lo que va por el aire. Se oye lo que diga por dónde llega: `oye=contacto`, `cabina`, `traje` o `radio`. La música y la voz de la pista `voz` no se callan. Con `espacio=cine` todo suena.

**Proponer no pisa lo hecho a mano.** Un sonido propuesto que alguien cambió se queda como está y uno que quitó no vuelve.

**Sin el módulo**, el corto se abre y se filma igual; `formir pantalla` avisa qué falta para que lleve sonido.
