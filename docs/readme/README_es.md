<div align="center">

<img src="../../imagenes/portada.svg" alt="FORMIR. Build it. Print it. Film it. Play it." width="100%" />

# FORMIR

**Un solo modelo para piezas, cine y juegos.**

Da forma a una pieza, córtala, pruébala y guárdala para imprimir. Eso ya funciona, desde la terminal.<br />
El cine y los juegos con ese mismo modelo están en desarrollo.

<img src="https://img.shields.io/badge/estado-en%20desarrollo-e5402f?style=flat-square&labelColor=1b1b1d" alt="estado: en desarrollo" />
<a href="https://github.com/anomalyco/blood"><img src="https://img.shields.io/badge/escrito%20en-Blood%200.0.20-ffcb2e?style=flat-square&labelColor=1b1b1d" alt="escrito en Blood 0.0.20" /></a>
<img src="https://img.shields.io/badge/STL%20%2B%203MF-2b6fd6?style=flat-square" alt="STL + 3MF" />

<sub>[English](../../README.md) · **Español** · [Português (Brasil)](README_pt-BR.md) · [简体中文](README_zh.md) · [日本語](README_ja.md)</sub>

<a href="#cómo-funciona">Cómo funciona</a> · <a href="#qué-hace-hoy">Hoy</a> · <a href="#hacia-dónde-va">Lo que viene</a> · <a href="#pruébalo">Pruébalo</a> · <a href="#traducciones">Traducciones</a>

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

<img src="../../imagenes/roadmap-es.svg" alt="FORMIR y sus cuatro caminos: piezas hoy, cine y juegos en desarrollo, IA en camino" width="100%" />

En esta rama hoy solo está **Piezas**. La ventana, los archivos `.glb` para juegos, las tomas con cámara en movimiento y el puente con Godot se construyen en los [pull requests abiertos](https://github.com/cyuxSz/FORMIR3D/pulls). Después vienen las herramientas de IA que trabajan sobre el mismo proyecto.

Los módulos se instalan aparte para que la app siga ligera.

## Pruébalo

Todavía no hay instalador: se compila. En Windows usa Git Bash. Necesitas [Blood 0.0.20](https://github.com/anomalyco/blood/releases/tag/v0.0.20) junto a su código fuente, y LLVM.

```sh
git clone https://github.com/cyuxSz/FORMIR3D && cd FORMIR3D
export BLOOD_DIR=/ruta/a/blood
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
