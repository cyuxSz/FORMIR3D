# De FORMIR a Godot

Desde la raíz del repositorio, lleva [giro.formir](godot/giro.formir) y su toma `Vuelta` a un proyecto existente de Godot 4.5 o posterior (`mi-juego`).

```sh
formir modulos instalar puente-godot
formir puente-godot mi-juego "avisar puentes/godot/giro.formir toma=Vuelta"
formir puente-godot conectar mi-juego
# Abre mi-juego en Godot y activa Proyecto > Configuración del proyecto > Complementos > FORMIR3D.
formir puente-godot mi-juego "nueva giro.tscn" "llevar puentes/godot/giro.formir toma=Vuelta" guardar
formir puente-godot mi-juego jugar "captura juego.png" errores detener
# Descomenta la línea siguiente solo para sobrescribir los ajustes locales.
# formir puente-godot mi-juego "llevar puentes/godot/giro.formir toma=Vuelta forzar=si" guardar
```

**Desde la ventana de FORMIR**, guarda el archivo y abre la escena de destino en Godot con el complemento activo. En **Módulos**, con `puente-godot` instalado y encendido, pulsa **Elegir juego…** y selecciona `project.godot`. **Materiales en imágenes** calcula los materiales por fórmula para el juego y deja elegir desde qué distancia se ven nítidos y el tamaño de sus imágenes; se guarda en el proyecto. **Llevar o actualizar** envía las piezas. **Con toma** incluye la elegida en **Imagen**. Pulsa **Más avisos** si hay más páginas. Guarda la escena en Godot.

## Órdenes

| Orden | Qué hace |
| --- | --- |
| `avisar archivo.formir [toma=nombre]` | Muestra qué pasará sin crear el GLB ni contactar con Godot. Va sola. |
| `llevar archivo.formir [toma=nombre] [forzar=si]` | Añade o actualiza todas las piezas en la escena abierta. Con toma incluye cámara, luces y animación. Un solo `llevar` por llamada. |
| `ver [nodo]` | Lista la escena o una rama. |
| `nueva escena` · `abrir escena` · `guardar` | Crea, abre o guarda una escena. |
| `pieza nombre archivo.glb [en=nodo] [posicion=x,y,z]` | Importa un GLB suelto, con un nombre que no use `llevar`. Conserva el modelo si es editable o si detecta cambios. |
| `poner nombre tipo [en=nodo] [propiedad=valor]` | Añade una cámara (`camara`), un `sol`, una `luz`, una `malla` u otro nodo. |
| `cambiar nodo propiedad=valor` | Admite `posicion`, `giro`, `escala` y propiedades de Godot como `mesh:size=4,4`. |
| `quitar nodo` | Retira el nodo de la escena. |
| `deshacer` · `rehacer` | Revierte o repite el último grupo. Si editaste después, usa Ctrl+Z en Godot. |
| `jugar [escena]` · `detener` · `errores` | Inicia o detiene el juego y consulta avisos y errores con archivo y línea. |
| `captura archivo.png` | Captura el juego en marcha o, si está detenido, la escena 3D sin mover tu vista. |

Usa comillas simples para nombres con espacios. Los cambios consecutivos entran y se deshacen juntos. Si uno falla, se revierte el grupo. Para MCP, `conectar` indica cómo abrir directamente el programa con `--mcp`.

## Qué llega a Godot

| Resultado | Campos de FORMIR |
| --- | --- |
| Igual | hornear, piezas, colores, acabados, texturas, figuras, tallas, segundos, nombre, id |
| Aproximado | materiales, terrenos, camara, luces, viva, peso, vibracion, planeta, relieve, movimiento |
| No pasa | imagen, brillos, capas, andares, andar, particulas, volumenes, viento, relieve_lejos, ambiente, licencias, muestras, rebotes, ruido, minimo, limpiar, detalle, obturador, lente, niebla, entorno, resplandor, tono, vineta, grano, contactos, revision, arriba, horizonte, abajo, fuerza, estrellas, nebulosa, ventanas, arboles, zonas, reparto, reflejos, tope, procesos, humo, fisica, simulacion, sonido, uniones |

El terreno llega como malla. Un material por fórmula pasa con su dibujo si el proyecto lleva `"hornear": {}` en `pantalla`; sin eso pasa solo el color. Revisa la luz y el giro en Godot. El error máximo indicado solo cubre los instantes muestreados.

## Al volver a llevar el archivo

El puente identifica las piezas por la ruta del archivo y el `id` (o el nombre si falta el `id`). Repite `toma=nombre`: si la omites, se retiran la cámara, las luces y el reproductor anteriores que no hayas editado.

- **Por defecto**, el puente compara cada propiedad con el último envío. Respeta cambios de posición y giro, materiales superpuestos o sustituidos y ediciones de duración, repetición, pistas y claves de la toma. Si el proyecto trae una pista que tú ya agregaste, queda la tuya. También conserva las animaciones que agregues al reproductor. Si un nodo deja de venir, solo lo retira si no detecta cambios locales.
- **Con `forzar=si`**, sobrescribe las propiedades enviadas y la animación `Formir/Toma`, quita los materiales locales de las mallas actualizadas y retira los nodos ausentes aunque los hayas editado. En ambos casos, los nodos que permanecen conservan su nombre, padre, hijos, scripts, grupos y conexiones de señales.

## Conexión y permisos

`puente/` valida las órdenes y usa `pantalla` y `escena` para preparar el informe y el GLB con los datos de la toma. `puente.json` indica las rutas del motor. El complemento de Godot aplica los cambios y guarda versiones del GLB en `res://formir/` para poder deshacerlos.

El complemento escucha en `127.0.0.1` y crea una clave por sesión en `.godot/formir/sesion.json`. En Linux y macOS restringe el acceso a tu usuario. **En Windows la clave hereda los permisos de la carpeta.** El puente avisa, pero no los cambia. Limita el acceso a `.godot/formir/` a tu cuenta. Quien lea la clave puede cambiar el proyecto.

## Pruebas

- [puentes.yml](../.github/workflows/puentes.yml) ejecuta las pruebas de `escena`, `pantalla` y `puente` en Linux y Windows, compila, instala el módulo y lanza el script con Godot 4.8. Linux usa Xvfb y Windows intenta usar ANGLE.
- [probar.sh](godot/probar.sh) prueba `avisar` antes de abrir Godot. Sin pantalla comprueba la conexión local, la clave, los permisos Unix, MCP, los cambios en grupo, la actualización con y sin forzado, deshacer, rehacer y reabrir. [comprobar.gd](godot/comprobar.gd) lee la escena guardada, revisa material, cámara y luces y mide el movimiento en 4001 instantes. [editar.gd](godot/editar.gd) edita la escena como una persona y comprueba que nada se pierda al actualizar.
- Con pantalla prueba las capturas de escena y juego, jugar, detener y los avisos, errores y pausas del juego. Si ANGLE no arranca en Windows y el complemento no registra errores, **el script termina con un aviso y deja esas pruebas sin ejecutar**.
