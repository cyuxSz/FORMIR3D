# La física

Se simula una vez y el resultado queda en el proyecto como movimiento: el lugar y el giro de cada pieza en cada cuadro. Filmar, dibujar
o abrir el proyecto solo lee ese movimiento, sin motor y sin volver a calcular.

```sh
formir-fisica caida.formir                                              # qué física tiene
formir-fisica caida.formir 'cuerpo caida Mesa tipo=fijo' 'cuerpo caida "Tornillo 1" densidad=7850 rebote=0.35'
formir-fisica caida.formir --simular --revisar                          # calcula, guarda y avisa
formir-fisica caida.formir 'fijar caida "Tornillo 1" 1.2 mueve=60,20,-80' --simular
formir-fisica caida.formir --contactos caida                            # qué tocó a qué, cuándo y con cuánta fuerza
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

## Límites

- Cada pieza choca con su contorno sin huecos; si está hecha de varias partes que se unen, con el de cada parte. Las fijas con huecos
  usan su malla completa.
- El resultado puede cambiar entre computadoras distintas. El movimiento guardado no.
