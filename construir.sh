#!/bin/sh
# Copia el código al árbol de Blood y lo revisa, prueba o compila. La primera vez prepara Blood.
# Uso: ./construir.sh [revisar|probar|compilar|orden|pantalla|puente|paquetes|ventana|fisica]   (BLOOD_DIR es opcional: usa otro Blood 0.0.24)
set -e
AQUI="$(cd "$(dirname "$0")" && pwd)"
case "$1" in revisar | probar | compilar | orden | pantalla | puente | paquetes | ventana | fisica) ;; *) echo "Uso: ./construir.sh [revisar|probar|compilar|orden|pantalla|puente|paquetes|ventana|fisica]" >&2; exit 2 ;; esac
if [ "$1" = revisar ]; then
  # Estos paquetes se usan sin ventana. Conserva las cadenas al quitar los comentarios.
  (cd "$AQUI" && find agua biblioteca corto fisica modulos orden escena pantalla proyecto puente revisor tarjeta trazo -name '*.blood' -type f -exec awk '
    /\/\// {
      pos = 1
      while (match(substr($0, pos), /"([^"\\]|\\.)*"|\/\//)) {
        pos += RSTART - 1
        if (substr($0, pos, 2) == "//") { $0 = substr($0, 1, pos - 1); break }
        pos += RLENGTH
      }
    }
    /(^|[^[:alnum:]_])(ui|visor)[[:space:]]*\./ || (FILENAME ~ /package\.blood$/ && /"(ui|visor)"/) || (FILENAME !~ /^tarjeta\// && tolower($0) ~ /d3d12|direct3d[[:space:]]*12/) {
      print FILENAME ":" FNR ": dependencia de la ventana: " $0
      fallo = 1
    }
    END { if (fallo) exit 1 }
  ' {} +) >&2
fi
if [ -z "$BLOOD_DIR" ]; then "$AQUI/preparar.sh"; BLOOD_DIR="$AQUI/blood"; for p in motor agua trazo tarjeta visor simulacion versiones proyecto biblioteca revisor modulos orden fisica escena corto pantalla puente; do rm -rf "$BLOOD_DIR/apps/$p"; done; fi
BLOOD_DIR="$(cd "$BLOOD_DIR" && pwd)"
ruta() { if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s' "$1"; fi; }
BLOOD="$BLOOD_DIR/blood"; [ -x "$BLOOD.exe" ] && BLOOD="$BLOOD.exe"
# Usa este compilador y no otro que haya instalado en la cuenta.
export BLOOD_TOOLCHAIN=local BLOOD_TOOLCHAIN_AUTO=0
if [ -d "$BLOOD_DIR/std-store" ]; then BLOOD_STD_STORE="$(ruta "$BLOOD_DIR/std-store")"; export BLOOD_STD_STORE; fi
for p in motor agua trazo tarjeta visor versiones proyecto biblioteca revisor modulos orden fisica escena corto pantalla puente; do mkdir -p "$BLOOD_DIR/apps/$p"; cp "$AQUI/$p"/*.blood "$BLOOD_DIR/apps/$p/"; done
cp -r "$AQUI/visor/gpu" "$AQUI/visor/recursos/letras" "$BLOOD_DIR/apps/visor/"
cp -r "$AQUI/tarjeta/gpu" "$BLOOD_DIR/apps/tarjeta/"
# Los programas buscan las letras en una carpeta junto a ellos.
letras() { mkdir -p "$AQUI/salida/letras"; cp "$AQUI"/visor/recursos/letras/* "$AQUI/salida/letras/"; }
cd "$BLOOD_DIR"
case "$1" in
  revisar) "$BLOOD" check --all-errors apps/motor/ apps/agua/ apps/trazo/ apps/tarjeta/ apps/visor/ apps/versiones/ apps/proyecto/ apps/biblioteca/ apps/revisor/ apps/modulos/ apps/orden/ apps/fisica/ apps/escena/ apps/corto/ apps/pantalla/ apps/puente/ ;;
  probar)
    cp -r "$AQUI/biblioteca/entradas" apps/biblioteca/
    # PAQUETES prueba solo esos; sin él, todos.
    set --; for p in ${PAQUETES:-motor agua trazo tarjeta visor versiones proyecto biblioteca revisor modulos orden fisica escena corto pantalla puente}; do set -- "$@" "apps/$p/"; done
    "$BLOOD" test "$@" ;;
  compilar) mkdir -p "$AQUI/salida"; "$BLOOD" build --release motor.main -o "$(ruta "$AQUI")/salida/motor$(case "$BLOOD" in *.exe) echo .exe ;; esac)" ;;
  orden) letras; mkdir -p "$AQUI/salida/biblioteca"; cp -r "$AQUI"/biblioteca/entradas/* "$AQUI/salida/biblioteca/"; "$BLOOD" build --release orden.main -o "$(ruta "$AQUI")/salida/formir$(case "$BLOOD" in *.exe) echo .exe ;; esac)" ;;
  pantalla) letras; "$BLOOD" build --release pantalla.main -o "$(ruta "$AQUI")/salida/formir-pantalla$(case "$BLOOD" in *.exe) echo .exe ;; esac)" ;;
  puente) mkdir -p "$AQUI/salida"; "$BLOOD" build --release puente.main -o "$(ruta "$AQUI")/salida/formir-puente$(case "$BLOOD" in *.exe) echo .exe ;; esac)" ;;
  paquetes)
    # Empaca los módulos que ya se compilaron. Los deja junto a `formir`, listos para `formir modulos instalar`.
    cd "$AQUI"; EXE="$(case "$BLOOD" in *.exe) echo .exe ;; esac)"; PY="$(command -v python3 || command -v python)"
    SISTEMA="$(case "$(uname -s)" in Darwin) echo macos ;; Linux) echo linux ;; *) echo windows ;; esac)"
    if [ -f "salida/formir-pantalla$EXE" ]; then
      "$PY" modulos/empacar.py pantalla/modulo.json "$SISTEMA" salida/paquetes "salida/formir-pantalla$EXE=formir-pantalla$EXE" \
        visor/recursos/letras/Barlow-SemiBold.ttf=letras/Barlow-SemiBold.ttf visor/recursos/letras/Barlow-OFL.txt=letras/Barlow-OFL.txt AVISOS.md=AVISOS.md
    fi
    if [ -f "salida/formir-fisica$EXE" ]; then
      MOTOR=libmujoco.so; OTRO=libjolt.so; [ "$EXE" ] && MOTOR=mujoco.dll && OTRO=jolt.dll
      set --; [ -f "simulacion/terceros/$OTRO" ] && set -- "simulacion/terceros/$OTRO=$OTRO"
      "$PY" modulos/empacar.py simulacion/modulo.json "$SISTEMA" salida/paquetes "salida/formir-fisica$EXE=formir-fisica$EXE" \
        "simulacion/terceros/$MOTOR=$MOTOR" "$@" simulacion/terceros/LICENSE=LICENSE-MuJoCo simulacion/terceros/LICENSES_THIRD_PARTY.md=LICENSES-MuJoCo.md \
        visor/recursos/letras/Barlow-SemiBold.ttf=letras/Barlow-SemiBold.ttf visor/recursos/letras/Barlow-OFL.txt=letras/Barlow-OFL.txt AVISOS.md=AVISOS.md
    fi
    if [ -f "salida/formir-puente$EXE" ]; then
      set -- "salida/formir-puente$EXE=formir-puente$EXE" puentes/godot/puente.json=puente.json
      for f in puentes/godot/complemento/*; do set -- "$@" "$f=complemento/$(basename "$f")"; done
      "$PY" modulos/empacar.py puentes/godot/modulo.json "$SISTEMA" salida/paquetes "$@"
    fi ;;
  ventana)
    SALIDA="$(ruta "$AQUI")/salida/formir3d$(case "$BLOOD" in *.exe) echo .exe ;; esac)"
    mkdir -p "$AQUI/salida"; "$BLOOD" build --release visor.main -o "$SALIDA"
    letras
    case "$BLOOD" in *.exe) python "$(ruta "$AQUI")/visor/sin_consola.py" "$SALIDA" "$(ruta "$AQUI")/visor/recursos/formir3d.ico" ;; esac ;;
  fisica)
    mkdir -p "$BLOOD_DIR/apps/simulacion"
    cp -r "$AQUI"/simulacion/*.blood "$AQUI/simulacion/c" "$AQUI/simulacion/terceros" "$BLOOD_DIR/apps/simulacion/"
    "$BLOOD" test apps/simulacion/
    letras; EXE="$(case "$BLOOD" in *.exe) echo .exe ;; esac)"
    "$BLOOD" build --release simulacion.main -o "$(ruta "$AQUI")/salida/formir-fisica$EXE"
    for f in mujoco.dll libmujoco.so jolt.dll libjolt.so; do if [ -f "$AQUI/simulacion/terceros/$f" ]; then cp "$AQUI/simulacion/terceros/$f" "$AQUI/salida/"; fi; done ;;
esac
