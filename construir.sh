#!/bin/sh
# Copia el código al árbol de Blood y lo revisa, prueba o compila. La primera vez prepara Blood.
# Uso: ./construir.sh [revisar|probar|compilar|orden|pantalla|ventana|fisica]   (BLOOD_DIR es opcional: usa otro Blood 0.0.23)
set -e
AQUI="$(cd "$(dirname "$0")" && pwd)"
case "$1" in revisar | probar | compilar | orden | pantalla | ventana | fisica) ;; *) echo "Uso: ./construir.sh [revisar|probar|compilar|orden|pantalla|ventana|fisica]" >&2; exit 2 ;; esac
if [ -z "$BLOOD_DIR" ]; then "$AQUI/preparar.sh"; BLOOD_DIR="$AQUI/blood"; for p in motor visor simulacion versiones proyecto revisor orden pantalla; do rm -rf "$BLOOD_DIR/apps/$p"; done; fi
BLOOD_DIR="$(cd "$BLOOD_DIR" && pwd)"
ruta() { if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s' "$1"; fi; }
BLOOD="$BLOOD_DIR/blood"; [ -x "$BLOOD.exe" ] && BLOOD="$BLOOD.exe"
# Usa este compilador y no otro que haya instalado en la cuenta.
export BLOOD_TOOLCHAIN=local BLOOD_TOOLCHAIN_AUTO=0
if [ -d "$BLOOD_DIR/std-store" ]; then BLOOD_STD_STORE="$(ruta "$BLOOD_DIR/std-store")"; export BLOOD_STD_STORE; fi
for p in motor visor versiones proyecto revisor orden pantalla; do mkdir -p "$BLOOD_DIR/apps/$p"; cp "$AQUI/$p"/*.blood "$BLOOD_DIR/apps/$p/"; done
cp -r "$AQUI/visor/gpu" "$AQUI/visor/recursos/letras" "$BLOOD_DIR/apps/visor/"
# Los programas buscan las letras en una carpeta junto a ellos.
letras() { mkdir -p "$AQUI/salida/letras"; cp "$AQUI"/visor/recursos/letras/* "$AQUI/salida/letras/"; }
cd "$BLOOD_DIR"
case "$1" in
  revisar) "$BLOOD" check --all-errors apps/motor/ apps/visor/ apps/versiones/ apps/proyecto/ apps/revisor/ apps/orden/ apps/pantalla/ ;;
  probar) "$BLOOD" test apps/motor/ apps/visor/ apps/versiones/ apps/proyecto/ apps/revisor/ apps/orden/ apps/pantalla/ ;;
  compilar) mkdir -p "$AQUI/salida"; "$BLOOD" build --release motor.main -o "$(ruta "$AQUI")/salida/motor$(case "$BLOOD" in *.exe) echo .exe ;; esac)" ;;
  orden) letras; "$BLOOD" build --release orden.main -o "$(ruta "$AQUI")/salida/formir$(case "$BLOOD" in *.exe) echo .exe ;; esac)" ;;
  pantalla) letras; "$BLOOD" build --release pantalla.main -o "$(ruta "$AQUI")/salida/formir-pantalla$(case "$BLOOD" in *.exe) echo .exe ;; esac)" ;;
  ventana)
    SALIDA="$(ruta "$AQUI")/salida/formir3d$(case "$BLOOD" in *.exe) echo .exe ;; esac)"
    mkdir -p "$AQUI/salida"; "$BLOOD" build --release visor.main -o "$SALIDA"
    letras
    case "$BLOOD" in *.exe) python "$(ruta "$AQUI")/visor/sin_consola.py" "$SALIDA" "$(ruta "$AQUI")/visor/recursos/formir3d.ico" ;; esac ;;
  fisica)
    mkdir -p "$BLOOD_DIR/apps/simulacion"
    cp -r "$AQUI"/simulacion/*.blood "$AQUI/simulacion/c" "$AQUI/simulacion/terceros" "$BLOOD_DIR/apps/simulacion/"
    "$BLOOD" test apps/simulacion/ ;;
esac
