<div align="center">

<img src="../../imagenes/portada.svg" alt="FORMIR. Build it. Print it. Film it. Play it." width="100%" />

# FORMIR

**Un solo modelo para piezas, cine y juegos.**

Da forma a una pieza, córtala, pruébala y guárdala para imprimir. Eso ya funciona, desde la terminal.<br />
El cine, los juegos y la IA sobre ese mismo modelo están en desarrollo.

<img src="https://img.shields.io/badge/estado-en%20desarrollo-e5402f?style=flat-square&labelColor=1b1b1d" alt="estado: en desarrollo" />
<a href="https://github.com/anomalyco/blood"><img src="https://img.shields.io/badge/escrito%20en-Blood%200.0.28-ffcb2e?style=flat-square&labelColor=1b1b1d" alt="escrito en Blood 0.0.28" /></a>
<img src="https://img.shields.io/badge/STL%20%2B%203MF-2b6fd6?style=flat-square" alt="STL + 3MF" />

<sub>[English](../../README.md) · **Español** · [Português (Brasil)](README_pt-BR.md) · [简体中文](README_zh.md) · [日本語](README_ja.md)</sub>

<a href="#cómo-funciona">Cómo funciona</a> · <a href="#qué-hace-hoy">Hoy</a> · <a href="#hacia-dónde-va">Lo que viene</a> · <a href="#arquitectura">Arquitectura</a> · <a href="#pruébalo">Pruébalo</a> · <a href="#traducciones">Traducciones</a>

</div>

## Cómo funciona

<img src="../../imagenes/how-it-works-es.svg" alt="Un perfil se vuelve malla cerrada, recibe cortes, se prueba con física y sale como STL o 3MF" width="100%" />

La pieza avanza por el motor y en cada paso sigue siendo una **malla cerrada**. Si una operación no puede dar un resultado correcto, se detiene y dice por qué. Nunca entrega una pieza rota.

La física es opcional: puedes pasar de los cortes al archivo.

| Carpeta | Qué contiene |
|---|---|
| `motor/` | El motor: formas, cortes, tornillos, bordes y archivos. No tiene interfaz |
| `simulacion/` | Convierte las piezas en escenas de física. Abre MuJoCo solo mientras simula |

## Qué hace hoy

<img src="../../imagenes/cuts-es.svg" alt="Unir, restar e intersectar" width="100%" />

- **Formas.** Cajas, cilindros, cajas redondeadas, torneados y perfiles 2D con líneas, arcos y huecos
- **Cortes.** Une, resta e intersecta piezas
- **Tornillos.** Agujeros M2, M2.5, M3 y M4: con paso, avellanado, cabeza cilíndrica, tuerca o inserto
- **Bordes.** Bisel y redondeo de aristas rectas
- **Referencias.** Vuelve a encontrar la misma cara o arista después de otros cortes, y avisa si ya no existe o hay duda
- **Archivos.** STL y 3MF, en milímetros
- **Física.** Caídas, choques, roce y masa con MuJoCo. Los resultados son estimados

## Hacia dónde va

<img src="../../imagenes/roadmap-es.svg" alt="FORMIR y sus cuatro caminos: piezas hoy, cine, juegos e IA en desarrollo" width="100%" />

En esta rama hoy solo está **Piezas**. La ventana, los archivos `.glb` para juegos, las tomas con cámara en movimiento y el puente con Godot se construyen en los [pull requests abiertos](https://github.com/cyuxSz/FORMIR3D/pulls). Las herramientas de IA que trabajan sobre el mismo proyecto también están en desarrollo.

Los módulos se instalan aparte para que la app siga ligera.

## Arquitectura

<img src="../../imagenes/architecture-es.svg" alt="Tú y una IA usan las mismas órdenes. Llegan a operaciones generales que cambian un solo proyecto, y lo que haces se guarda en tus carpetas" width="100%" />

Tú y una IA trabajan en el mismo proyecto con las **mismas órdenes**. FORMIR trae operaciones generales: modelar, esculpir, pintar, iluminar, animar y poner sonido. No tiene un módulo para un objeto, un material o un estilo. Eso lo creas tú y vive en **tus carpetas**, para usarlo otra vez.

<img src="../../imagenes/reuse-es.svg" alt="Una frase se vuelve órdenes, las órdenes un modelo, se revisa y se corrige, y se guarda en tu carpeta" width="100%" />

La IA revisa su trabajo con una foto y medidas reales, corrige y repite. Cuando te gusta el resultado, lo guardas y lo pones en otro proyecto.

Todavía se está construyendo y aún no está en esta rama. La versión en desarrollo ya guarda piezas simples desde la terminal. Falta que la IA pueda guardarlas y que se guarden también las texturas.

## Pruébalo

Todavía no hay instalador: se compila. En Windows usa Git Bash. Necesitas LLVM; `preparar.sh` descarga [Blood 0.0.28](https://github.com/anomalyco/blood/releases/tag/v0.0.28) y lo comprueba.

```sh
git clone https://github.com/cyuxSz/FORMIR3D && cd FORMIR3D
./preparar.sh                 # descarga Blood en ./blood
./construir.sh revisar        # revisa el código
./construir.sh probar         # pruebas del motor
./construir.sh compilar       # crea ./salida/motor
./salida/motor 13 placa.3mf   # guarda una pieza de ejemplo (1 a 17)
```

Las pruebas de física necesitan MuJoCo 4.2.0. Copia `mujoco.dll` de su [descarga oficial](https://github.com/google-deepmind/mujoco/releases) a `simulacion/terceros/` y corre `./construir.sh fisica`.

## Límites

- El bisel y el redondeo no siguen curvas
- Las medidas de insertos térmicos dependen del fabricante: compruébalas antes de imprimir
- Falta probar las piezas en una impresión real

## Traducciones

Yo escribo en inglés y español. Las versiones en portugués, chino y japonés **las tradujo Claude, una IA**, y todavía no las ha revisado ningún hablante nativo.

Si hablas alguno de esos idiomas y algo suena raro, se agradece mucho un pull request. También si quieres agregar otro idioma. [Cómo contribuir](../../CONTRIBUIR.md).

## Licencia

Gratis y con el código a la vista. Lo que creas es tuyo y puedes venderlo. El código del motor no se puede copiar a otro programa ni redistribuir. Cada parte está explicada en [LICENCIAS.md](../../LICENCIAS.md), y el código de terceros en [AVISOS.md](../../AVISOS.md).
