<div align="center">

<img src="docs/assets/banner.png" alt="FORMIR3D, with its ant on the move" width="960" />

# FORMIR3D

**A 3D builder for parts and devices: cases, brackets and pieces made for 3D printing.**

Start from simple shapes. Join them, cut them, add screw holes, and save a file for your slicer.

![Status: in development](https://img.shields.io/badge/status-in%20development-e5402f?style=flat-square&labelColor=1b1b1d)
![Platform: Windows](https://img.shields.io/badge/platform-Windows-2b6fd6?style=flat-square&labelColor=1b1b1d)
[![Written in Blood 0.0.20](https://img.shields.io/badge/written%20in-Blood%200.0.20-ffcb2e?style=flat-square&labelColor=1b1b1d)](https://github.com/anomalyco/blood)
![Files: STL and 3MF](https://img.shields.io/badge/files-STL%20%2B%203MF-b4aea2?style=flat-square&labelColor=1b1b1d)

<sub>**English** · [Español](docs/readme/README_es.md)</sub>

<p>
  <a href="#what-it-does-today">What it does</a> ·
  <a href="#how-it-works">How it works</a> ·
  <a href="#preview">Preview</a> ·
  <a href="#try-it">Try it</a> ·
  <a href="#in-development">In development</a>
</p>

</div>

---

## Why FORMIR3D

<img src="docs/assets/logo.png" alt="FORMIR3D logo: a tilted ant" width="130" align="right" />

A part for printing has to be a closed shape with the right size. A small hole in the surface can ruin the print.

FORMIR3D works in millimeters. Each operation gives you a closed shape, or stops and tells you why. It never hands back a broken part.

## What it does today

You use it from the terminal. The window is still in development.

- **Shapes.** Boxes, cylinders, rounded boxes, turned shapes, and 2D profiles with lines, arcs and holes.
- **Cuts.** Join, subtract and intersect parts.
- **Screws.** M2, M2.5, M3 and M4 holes: clearance, countersunk, cap head, nut or insert.
- **Edges.** Bevel and round straight edges.
- **References.** Finds the same face or edge again after other cuts. If it is gone or unclear, it warns you.
- **Files.** STL and 3MF, in millimeters.
- **Physics.** Falls, collisions, friction and mass with MuJoCo. The results are estimates.

## How it works

```mermaid
flowchart LR
  A["Profile or shape"] --> B["Closed mesh"]
  B --> C["Cuts, screws and edges"]
  C --> D["STL or 3MF"]
  B --> E["Physics with MuJoCo"]
```

| Folder | What is inside |
|---|---|
| `motor/` | The engine: shapes, cuts, screws, edges and files. It has no interface |
| `simulacion/` | Turns parts into physics scenes, and opens MuJoCo only while it simulates |

## Preview

<div align="center">
  <img src="docs/assets/ui-preview.png" alt="FORMIR3D window with a handle and a cable guide" width="960" />
  <br />
  <sub>Real capture of the window, which is still in development and not in <code>main</code> yet. The app is in Spanish.</sub>
</div>

## Try it

There is no installer yet, so you build it yourself. On Windows, use Git Bash. You need [Blood 0.0.20](https://github.com/anomalyco/blood/releases/tag/v0.0.20) next to its source code, and LLVM.

```sh
git clone https://github.com/cyuxSz/FORMIR3D && cd FORMIR3D
export BLOOD_DIR=/path/to/blood
./construir.sh probar         # run the engine tests
./construir.sh compilar       # create the engine in ./salida/
./salida/motor 13 plate.3mf   # save a sample part (1 to 17)
```

The physics tests need MuJoCo 4.2.0. Copy `mujoco.dll` from its [official download](https://github.com/google-deepmind/mujoco/releases) into `simulacion/terceros/` and run `./construir.sh fisica`.

## In development

These features are written and under review in the [open pull requests](https://github.com/cyuxSz/FORMIR3D/pulls). They are not in `main` yet.

- A window with a 3D view, live measurements, section cuts and transparency
- Projects made of steps, with sizes you can edit, versions and variants
- Raised or engraved text, handles, cable guides and turned knobs
- Bevels and rounding on curved edges, and hollow parts with even walls
- Parts that fit together, with a warning when they collide
- GLB files with materials and textures for games and video

<div align="center">
  <img src="docs/assets/ui-section.png" alt="A case cut in half to see inside" width="470" />
  <img src="docs/assets/ui-knobs.png" alt="A knob and a plug made by turning a profile" width="470" />
  <br />
  <sub>A case cut in half to see inside, and two turned parts. Real captures of the version in development.</sub>
</div>

To try the window on Windows, use Git Bash with Git, `curl`, Clang (LLVM), the Visual Studio C++ tools and Python. The script downloads Blood for you.

```sh
git fetch origin pull/47/head && git switch --detach FETCH_HEAD
./construir.sh ventana   # create the window
./salida/formir3d --proyecto ejemplos/cable.formir
```

**Still missing:** testing the parts in a real print. Insert sizes depend on the maker, so check them before you print.

## Credits and license

Third-party code and its licenses are listed in [AVISOS.md](AVISOS.md). FORMIR3D itself has no license yet.
