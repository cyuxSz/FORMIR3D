# Los puentes con motores de juegos

FORMIR3D hace las piezas y el motor hace el juego. El puente pone las piezas en el proyecto que ya tienes abierto, arma la escena,
corre el juego y te trae sus errores y una imagen. Hoy hay uno: Godot 4.5 o más nuevo.

```sh
formir modulos instalar puente-godot
formir puente-godot conectar mi-juego        # copia el complemento; enciéndelo una vez en Godot
formir caja.formir caja.glb
formir puente-godot mi-juego "nueva cuarto.tscn" "pieza Caja caja.glb posicion=0,1,0" "poner Sol sol giro=-50,30,0" guardar
formir puente-godot mi-juego jugar "captura juego.png" errores detener
```

## Órdenes

Son las mismas para todos los motores.

| Orden | Qué hace |
| --- | --- |
| `ver [nodo]` | Lo que hay en la escena, un renglón por nodo |
| `nueva escena` · `abrir escena` · `guardar` | Escenas del proyecto |
| `pieza nombre archivo.glb [en=nodo] [posicion=x,y,z]` | Pone la pieza. Si ya estaba, cambia su forma y respeta su lugar |
| `poner nombre tipo [propiedad=valor]` | `camara`, `sol`, `luz`, `malla`, `cuerpo`…, cualquier tipo del motor o una escena |
| `cambiar nodo propiedad=valor` | `posicion`, `giro`, `escala` o el nombre que usa el motor. `mesh:size=4,4` llega más adentro |
| `quitar nodo` | |
| `deshacer` · `rehacer` | El último grupo de cambios. Ctrl+Z en el motor también sirve |
| `jugar [escena]` · `detener` · `errores` | Al jugar, Godot guarda la escena, igual que con F6 |
| `captura archivo.png` | Del juego si está corriendo; si no, de la escena, sin mover tu vista |

- **Los cambios seguidos entran juntos.** Si uno falla no entra ninguno, y se deshacen de una vez.
- Si cambiaste algo a mano después, `deshacer` no lo toca: te dice que uses Ctrl+Z.
- Los nombres con espacios van entre comillas simples.
- Una IA las usa por MCP con el mismo programa y `--mcp`; `conectar` dice la ruta exacta. Se abre directo y no con `formir`, que no le pasa
  la entrada a los módulos. La IA ve una sola herramienta, para gastar poco.
- Si el juego falla, Godot lo pausa: `jugar` lo dice y trae el error con su archivo y su renglón.

## Cómo está hecho

`puente/` es el programa: revisa las órdenes y las manda ya separadas. No sabe nada de Godot; lo que cambia de un motor a otro está en
su `puente.json`. `puentes/godot/complemento/` es la parte que vive dentro del editor y las cumple.

- **Solo desde tu computadora.** El complemento escucha en `127.0.0.1`, en un puerto distinto cada vez. Al abrir crea una clave nueva y la
  deja en `.godot/formir/`, que solo tu usuario puede leer en Linux y macOS. Sin esa clave no hace nada. En Windows vale el permiso de la carpeta.
- Quien tenga la clave puede hacer en tu proyecto lo mismo que tú desde el editor.
- Cada versión de una pieza se guarda en `res://formir/` con su huella en el nombre, y por eso `deshacer` regresa a la anterior sin
  importarla otra vez. Las viejas se quedan ahí; puedes borrarlas cuando ya no las uses.
- Los errores llegan por `juego.gd`, que el complemento agrega al proyecto. En un juego exportado se quita solo al arrancar.
- `puentes/godot/probar.sh` prueba todo con un Godot de verdad.

## Lo que falta

Escenas 2D en `captura`, señales y programas del juego.
