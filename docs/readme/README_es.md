<div align="center">

<img src="../assets/banner.png" alt="FORMIR3D, con su hormiga en camino" width="960" />

# FORMIR3D

**Un constructor 3D para piezas y dispositivos: carcasas, soportes y partes hechas para imprimirse.**

Empieza con formas simples. Únelas, córtalas, agrega agujeros para tornillos y guarda un archivo para tu laminador.

![Estado: en desarrollo](https://img.shields.io/badge/estado-en%20desarrollo-e5402f?style=flat-square&labelColor=1b1b1d)
![Plataforma: Windows](https://img.shields.io/badge/plataforma-Windows-2b6fd6?style=flat-square&labelColor=1b1b1d)
[![Escrito en Blood 0.0.20](https://img.shields.io/badge/escrito%20en-Blood%200.0.20-ffcb2e?style=flat-square&labelColor=1b1b1d)](https://github.com/anomalyco/blood)
![Archivos: STL y 3MF](https://img.shields.io/badge/archivos-STL%20%2B%203MF-b4aea2?style=flat-square&labelColor=1b1b1d)

<sub>[English](../../README.md) · **Español**</sub>

<p>
  <a href="#qué-hace-hoy">Qué hace</a> ·
  <a href="#cómo-funciona">Cómo funciona</a> ·
  <a href="#vista-de-la-app">Vista de la app</a> ·
  <a href="#pruébalo">Pruébalo</a> ·
  <a href="#en-desarrollo">En desarrollo</a>
</p>

</div>

---

## Por qué FORMIR3D

<img src="../assets/logo.png" alt="Logo de FORMIR3D: una hormiga inclinada" width="130" align="right" />

Una pieza para imprimir tiene que ser una forma cerrada y con la medida correcta. Un hueco pequeño en la superficie puede arruinar la impresión.

FORMIR3D trabaja en milímetros. Cada operación te da una forma cerrada, o se detiene y dice por qué. Nunca entrega una pieza rota.

## Qué hace hoy

Se usa desde la terminal. La ventana sigue en desarrollo.

- **Formas.** Cajas, cilindros, cajas redondeadas, torneados y perfiles 2D con líneas, arcos y huecos.
- **Cortes.** Une, resta e intersecta piezas.
- **Tornillos.** Agujeros M2, M2.5, M3 y M4: con paso, avellanado, cabeza cilíndrica, tuerca o inserto.
- **Bordes.** Bisel y redondeo de aristas rectas.
- **Referencias.** Vuelve a encontrar la misma cara o arista después de otros cortes. Si ya no existe o hay duda, avisa.
- **Archivos.** STL y 3MF, en milímetros.
- **Física.** Caídas, choques, roce y masa con MuJoCo. Los resultados son estimados.

## Cómo funciona

```mermaid
flowchart LR
  A["Perfil o forma"] --> B["Malla cerrada"]
  B --> C["Cortes, tornillos y bordes"]
  C --> D["STL o 3MF"]
  B --> E["Física con MuJoCo"]
```

| Carpeta | Contenido |
|---|---|
| `motor/` | El motor: formas, cortes, tornillos, bordes y archivos. No tiene interfaz |
| `simulacion/` | Convierte las piezas en escenas de física, y abre MuJoCo solo mientras simula |

## Vista de la app

<div align="center">
  <img src="../assets/ui-preview.png" alt="Ventana de FORMIR3D con un asa y un pasacable" width="960" />
  <br />
  <sub>Captura real de la ventana, que sigue en desarrollo y todavía no está en <code>main</code>.</sub>
</div>

## Pruébalo

Todavía no hay instalador: se compila. En Windows usa Git Bash. Necesitas [Blood 0.0.20](https://github.com/anomalyco/blood/releases/tag/v0.0.20) junto a su código fuente, y LLVM.

```sh
git clone https://github.com/cyuxSz/FORMIR3D && cd FORMIR3D
export BLOOD_DIR=/ruta/a/blood
./construir.sh probar         # corre las pruebas del motor
./construir.sh compilar       # crea el motor en ./salida/
./salida/motor 13 placa.3mf   # guarda una pieza de ejemplo (1 a 17)
```

Las pruebas de física necesitan MuJoCo 4.2.0. Copia `mujoco.dll` de su [descarga oficial](https://github.com/google-deepmind/mujoco/releases) a `simulacion/terceros/` y corre `./construir.sh fisica`.

## En desarrollo

Estas funciones ya están escritas y en revisión en los [pull requests abiertos](https://github.com/cyuxSz/FORMIR3D/pulls). Todavía no están en `main`.

- Una ventana con vista 3D, medidas al momento, cortes para ver por dentro y transparencia
- Proyectos hechos de pasos, con medidas que se pueden cambiar, versiones y variantes
- Texto en relieve o grabado, asas, pasacables y perillas
- Bisel y redondeo en bordes curvos, y piezas huecas de pared pareja
- Piezas que encajan entre sí, con aviso cuando chocan
- Archivos GLB con materiales y texturas para juegos y video

<div align="center">
  <img src="../assets/ui-section.png" alt="Una carcasa cortada para ver por dentro" width="470" />
  <img src="../assets/ui-knobs.png" alt="Una perilla y un tapón torneados" width="470" />
  <br />
  <sub>Una carcasa cortada para ver por dentro, y dos piezas torneadas. Capturas reales de la versión en desarrollo.</sub>
</div>

Para probar la ventana en Windows usa Git Bash, con Git, `curl`, Clang (LLVM), las herramientas de C++ de Visual Studio y Python. El script descarga Blood por ti.

```sh
git fetch origin pull/47/head && git switch --detach FETCH_HEAD
./construir.sh ventana   # crea la ventana
./salida/formir3d --proyecto ejemplos/cable.formir
```

**Falta:** probar las piezas en una impresión real. Las medidas de los insertos dependen del fabricante: compruébalas antes de imprimir.

## Créditos y licencia

El código de terceros y sus licencias están en [AVISOS.md](../../AVISOS.md). FORMIR3D todavía no tiene licencia propia.
