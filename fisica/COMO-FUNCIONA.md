# La física

Se simula una vez y el resultado queda en el proyecto como movimiento: el lugar y el giro de cada pieza en cada cuadro. Filmar, dibujar
o abrir el proyecto solo lee ese movimiento, sin motor y sin volver a calcular.

```sh
formir-fisica caida.formir                                              # qué física tiene
formir-fisica caida.formir 'cuerpo caida Mesa tipo=fijo' 'cuerpo caida "Tornillo 1" densidad=7850 rebote=0.35'
formir-fisica caida.formir --simular --revisar                          # calcula, guarda y avisa
formir-fisica caida.formir 'fijar caida "Tornillo 1" 1.2 mueve=60,20,-80' --simular
formir-fisica caida.formir --contactos caida                            # qué tocó a qué, cuándo y con cuánta fuerza
formir-fisica caida.formir --contactos caida --json > contactos.json    # lo mismo para el sonido, en segundos de la toma
```

Por MCP es `formir-fisica --mcp`, con una herramienta que recibe las mismas órdenes. Se aplican todas o ninguna, y el proyecto guarda la
versión anterior.

- **Cada simulación es de una toma.** Lo que no se nombra queda fijo; `fuera` lo ignora la física. Densidad en kg/m³, velocidad en mm/s,
  giro en grados por segundo, gravedad en mm/s².
- **Fijar un cuadro** es exacto: la pieza llega ahí poco a poco, empuja a las demás en el camino y sigue desde ese lugar. `ventana` dice
  con cuánto tiempo de anticipación. Al fijar se ve de una vez; al volver a simular lo respetan las demás piezas.
- **Lo guardado pesa poco.** Una pieza que vuela libre necesita pocas claves; se quitan las que se pueden recuperar a menos de 0.01 mm.
- **Quieto es quieto.** Con gravedad, lo que lleva una décima de segundo a menos de 3 mm/s se queda parado hasta que algo lo mueva.
- **El paso se elige solo** según la pieza más chica y lo más rápido que se mueve algo. `paso` lo fija a mano.
- **La misma semilla da el mismo resultado**, bit por bit, en la misma computadora.
- **Lento** cambia el reloj de la toma sin volver a simular: `lento choque 0:0 1:1 3:1.2 4:2.2`.

## Los avisos

`--revisar` dice si una pieza tiembla, si una atraviesa a otra, si sale volando más rápido de lo que un choque limpio permite, si sigue
cayendo al final y si el proyecto cambió después de simular.

## El registro de contactos

Cada contacto lleva cuándo empezó y terminó, las dos piezas y su material, el punto en milímetros, la fuerza, el impulso, la rapidez y si
fue `golpe`, `roce` o `rodar`. Lo usan el sonido, las chispas y el polvo.

## Romper

```sh
formir-fisica choque.formir 'romper choque "Asteroide A" trozos=60 trocitos=900 semilla=3 estallido=0.15' --simular --revisar
```

- La pieza va entera hasta el primer golpe de más de `desde` m/s. Desde ahí se cambia por sus trozos: `trozos` que siguen chocando
  y `trocitos` que salen disparados de donde pegó. Hay más mientras más cerca del golpe.
- Los trozos son mallas cerradas y encajan sin huecos: la suma de sus volúmenes es la de la pieza con un error menor a una parte en mil
  millones. Las caras de afuera conservan su forma; las de adentro son irregulares y pueden llevar otro material.
- Cada trozo sigue como iba su lugar en la pieza. `estallido` es la parte de la energía del choque que se llevan los trocitos. La masa,
  el impulso y las vueltas quedan iguales antes y después, contando todo, y `--simular` escribe los dos valores.
- La grieta sale del golpe y cruza la pieza en `grieta` segundos. Lo que todavía no alcanza sigue siendo una sola pieza que choca y gira.
  En la roca de verdad va a uno o dos kilómetros por segundo y casi no se ve; `grieta=0` la rompe toda en un cuadro.
- Lo que choca suelto se aplasta, contra otra pieza suelta o contra algo fijo: cada una cede `aplasta` de su tamaño antes de frenarse. El golpe pasa de trozo en trozo, y el
  que nadie ha empujado sigue como venía. Más `aplasta` es más lento y más hondo; en ese rato los trozos se enciman hasta esa parte de su
  tamaño. Con `aplasta=0` manda `grieta`, igual que cuando se rompe algo fijo.
- En el proyecto no se guardan los trozos, solo dónde pegó y cuándo: salen iguales con la misma `semilla`. `entera` quita la rotura.
- Una pieza se rompe una vez y en una sola toma. Los trozos chocan con un contorno sin huecos.
- Los trocitos chocan con lo fijo, con los trozos, con las telas y entre ellos; `juntos=no` quita lo último y simula más rápido. Son tan
  ligeros que no mueven a los trozos: así las cuentas de la rotura quedan exactas. Siempre los mueve Jolt, aunque la toma use MuJoCo.

- `reparto` dice cuántos chicos hay por cada grande. La roca rota anda entre 2.5 y 3.5; con 0 todos salen parejos.

## Dos motores

`ajustar choque motor=jolt` cambia de motor; todo lo demás es igual. MuJoCo es el de siempre y el más exacto para mecanismos. Jolt va
mejor con muchos cuerpos y es el único con telas. `simulacion/jolt/armar.sh` lo baja de su repositorio, lo comprueba y lo compila.

## Telas

```sh
formir-fisica cena.formir 'tela cae Mantel gramos=300' --simular --revisar
formir-fisica plaza.formir 'tela ondea Bandera sujeta=izquierda viento=9000,1500,0' --simular
```

- Sirve cualquier pieza delgada y alineada a los ejes: su lado más corto es el grueso. `lado` es lo que mide cada cuadrito.
- `sujeta` la agarra de una o varias orillas; vacía cae libre. `tiesa` va de seda a cartón y `viento` lleva mm por segundo. Las ráfagas avanzan con él: recorren
  la tela y llegan después a lo que está más lejos. Es el mismo viento de las partículas y el humo si llevan los mismos números.
- Queda guardada punto por punto, treinta veces por segundo. `sintela` la quita.
- `--revisar` avisa si se mete en algo, si se atraviesa a sí misma o si al final tiembla. `forma=cuerda` hace una cuerda o un cable (gramos por metro; el viento también la mueve, y si la inclina menos de un grado `--revisar` lo dice) y
  `forma=blando`, un cuerpo de goma (gramos por litro) que conserva su volumen; un blando todavía no choca consigo mismo. `propia=no` la deja
  doblarse sin tocarse, más rápido.
- `choca=si` hace que una cuerda choque consigo misma y con las demás que también chocan, con su grueso y su `roce`: así se amontona, se
  enrolla y aprieta un nudo. Se busca en qué momento del paso se tocan, así que ir rápido no las cruza. Los tramos seguidos que caben en su
  vuelta más cerrada no cuentan. Si dos empiezan encimadas, `--revisar` dice dónde y se separan despacio. Lo amontonado que ya casi no se mueve
  se queda quieto hasta que algo lo toque o le dé el viento. Pide la biblioteca de Jolt rearmada con `armar.sh`. Sin esa opción todo sale igual que antes.
- Va con piezas que se rompen. Las piezas siguen en su motor y la tela en Jolt: cada milésima se avisan dónde están y cuánto se empujaron.
  La tela no rompe nada al tocarlo. Todavía no siente el agua.

## Agua

```
formir-fisica alberca.formir 'agua cae Agua freno=0.12' --simular --revisar
formir-fisica mar.formir 'agua llega Mar olas=600 largo=9000 rumbo=20 densidad=1025' --simular
```

- La pieza hace de alberca, lago o mar: su cara de arriba es la superficie, y su caja, el fondo y las orillas. `sinagua` la quita.
- Cada cara mojada de un cuerpo recibe el peso del agua que tiene encima. De ahí sale solo que lo ligero flote, tan hundido como pesa, y
  que lo pesado se vaya al fondo. También lo frena y le estorba al arrancar.
- Al entrar, el cuerpo sube el nivel lo que ocupa y hace ondas que rebotan en las orillas y mueven a los demás. No entra ni sale agua.
- `olas` pone las que ya traía, de esa altura en mm. `freno` es qué tan pronto se calma: 0 casi nada y 1 como aceite. `lado` es el tamaño
  de los cuadritos; más chico da ondas más finas y tarda más.
- Cada entrada queda como contacto contra `agua`, con su lugar y su fuerza: de ahí toman el sonido y las gotas.
- La superficie no se enrolla ni salpica: si se para más de 45 grados, `--revisar` avisa que ahí de verdad reventaría. También avisa si
  nada la toca.
- Va con piezas que se rompen: cada trozo flota o se hunde y hace sus ondas. Los trocitos también, como bolas del mismo peso.
- Se guarda como una tela, treinta veces por segundo.

## Polvo y chispas

Salen del registro de contactos y se saben en cualquier instante. `restos choque modo=cine polvo=2 chispas=0 suelo=0` los ajusta sin volver a
simular. En `real` el polvo es una centésima de la masa de los trocitos, se abre y tapa menos mientras más se abre. Sin gravedad va derecho.
Con gravedad cae, el aire lo frena y se queda en el suelo. Los metales sueltan chispas al golpear o tallar a más de 1 m/s; la roca solo
brilla si choca a más de 2 km/s, que es cuando se derrite. Cada grano se apaga según su grueso: 0.1 mm en un segundo. En `cine` hay seis
veces más polvo y brasas desde 2 m/s, más gruesas.

## Límites

- Cada pieza choca con su contorno sin huecos; si está hecha de varias partes que se unen, con el de cada parte. Las fijas con huecos
  usan su malla completa.
- El resultado puede cambiar entre computadoras distintas. El movimiento guardado no.
