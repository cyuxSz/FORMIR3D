<div align="center">

<img src="imagenes/portada.svg" alt="FORMIR. Build it. Print it. Film it. Play it." width="100%" />

# FORMIR

**One model for parts, films and games.**

Shape a part, cut it, test it and save it for printing. That works today, from the terminal.<br />
Films, games and AI on that same model are in development.

<img src="https://img.shields.io/badge/status-in%20development-e5402f?style=flat-square&labelColor=1b1b1d" alt="status: in development" />
<a href="https://github.com/anomalyco/blood"><img src="https://img.shields.io/badge/written%20in-Blood%200.0.28-ffcb2e?style=flat-square&labelColor=1b1b1d" alt="written in Blood 0.0.28" /></a>
<img src="https://img.shields.io/badge/STL%20%2B%203MF-2b6fd6?style=flat-square" alt="STL + 3MF" />

<sub>**English** · [Español](docs/readme/README_es.md) · [Português (Brasil)](docs/readme/README_pt-BR.md) · [简体中文](docs/readme/README_zh.md) · [日本語](docs/readme/README_ja.md)</sub>

<a href="#how-it-works">How it works</a> · <a href="#what-it-does-today">Today</a> · <a href="#where-it-is-going">What comes next</a> · <a href="#architecture">Architecture</a> · <a href="#try-it">Try it</a> · <a href="#translations">Translations</a>

</div>

## How it works

<img src="imagenes/how-it-works.svg" alt="A profile becomes a closed mesh, gets cut, is tested with physics and is saved as STL or 3MF" width="100%" />

A part moves through the engine and stays a **closed mesh** at every step. If an operation cannot give a correct result, it stops and says why. It never hands you a broken part.

Physics is optional: you can go from the cuts straight to the file.

| Folder | What is inside |
|---|---|
| `motor/` | The engine: shapes, cuts, screws, edges and files. No interface |
| `simulacion/` | Turns parts into physics scenes. Opens MuJoCo only while it simulates |

## What it does today

<img src="imagenes/cuts.svg" alt="Join, subtract and intersect" width="100%" />

- **Shapes.** Boxes, cylinders, rounded boxes, turned shapes and 2D profiles with lines, arcs and holes
- **Cuts.** Join, subtract and intersect parts
- **Screws.** M2, M2.5, M3 and M4 holes: clearance, countersunk, cap head, nut or insert
- **Edges.** Bevels and rounds on straight edges
- **References.** Finds the same face or edge again after other cuts, and tells you if it is gone or unclear
- **Files.** STL and 3MF, in millimeters
- **Physics.** Falls, collisions, friction and mass with MuJoCo. Results are estimates

## Where it is going

<img src="imagenes/roadmap.svg" alt="FORMIR and its four paths: parts today, films, games and AI in development" width="100%" />

Only **Parts** is in this branch today. The window, `.glb` files for games, filmed shots with a moving camera and the Godot bridge are being built in the [open pull requests](https://github.com/cyuxSz/FORMIR3D/pulls). The AI tools that work on the same project are in development too.

Modules install separately, so the app stays small.

## Architecture

<img src="imagenes/architecture.svg" alt="You and an AI use the same commands. They reach general operations that change one project, and what you make is saved in your folders" width="100%" />

You and an AI work on the same project with the **same commands**. FORMIR brings general operations: model, sculpt, paint, light, animate and add sound. It has no module for one object, one material or one style. Those are things you make, and they live in **your own folders** so you can use them again.

<img src="imagenes/reuse.svg" alt="A phrase becomes commands, the commands become a model, it is checked and fixed, then saved in your folder" width="100%" />

The AI checks its work with a photo and real measurements, fixes it and repeats. When you like the result, you save it and place it in another project.

This is still being built and is not in this branch yet. The development version can already save simple parts from the terminal. Letting the AI save them, and saving textures too, comes next.

## Try it

There is no installer yet; you build it yourself. On Windows, use Git Bash. You need LLVM; `preparar.sh` downloads [Blood 0.0.28](https://github.com/anomalyco/blood/releases/tag/v0.0.28) and checks it.

```sh
git clone https://github.com/cyuxSz/FORMIR3D && cd FORMIR3D
./preparar.sh                 # download Blood into ./blood
./construir.sh revisar        # check the code
./construir.sh probar         # run the engine tests
./construir.sh compilar       # create ./salida/motor
./salida/motor 13 placa.3mf   # save a sample part (1 to 17)
```

The physics tests need MuJoCo 4.2.0. Copy `mujoco.dll` from its [official download](https://github.com/google-deepmind/mujoco/releases) to `simulacion/terceros/` and run `./construir.sh fisica`.

## Limits

- Bevels and rounds do not follow curves
- Heat-set insert sizes depend on the maker, so check them before printing
- The parts have not been tested in a real print yet

## Translations

I write in English and Spanish. The Portuguese, Chinese and Japanese versions were **translated by Claude, an AI**, and no native speaker has checked them yet.

If you speak one of these languages and something sounds off, a pull request is very welcome. New languages are too. [How to contribute](CONTRIBUIR.md) (in Spanish).

## License

Free, with the source in plain sight. What you make is yours and you can sell it. The engine code cannot be copied into another program or redistributed. [LICENCIAS.md](LICENCIAS.md) explains each part, and third-party code is listed in [AVISOS.md](AVISOS.md) (both in Spanish).
