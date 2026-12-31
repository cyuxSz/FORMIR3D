#!/bin/sh
# Copia el código al árbol de Blood y lo revisa, prueba o compila.
# Uso: ./construir.sh [revisar|probar|compilar|fisica]. Usa Blood de ./blood o el que diga BLOOD_DIR.
set -e
AQUI="$(cd "$(dirname "$0")" && pwd)"
BLOOD_DIR="${BLOOD_DIR:-$AQUI/blood}"
[ -d "$BLOOD_DIR/apps" ] || { echo "Falta Blood: corre primero ./preparar.sh" >&2; exit 1; }
ruta() { if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s' "$1"; fi; }
BLOOD="$BLOOD_DIR/blood"; [ -x "$BLOOD.exe" ] && BLOOD="$BLOOD.exe"
if [ -d "$BLOOD_DIR/std-store" ]; then BLOOD_STD_STORE="$(ruta "$BLOOD_DIR/std-store")"; export BLOOD_STD_STORE; fi
mkdir -p "$BLOOD_DIR/apps/motor"
cp "$AQUI"/motor/*.blood "$BLOOD_DIR/apps/motor/"
cd "$BLOOD_DIR"
case "$1" in
  revisar) "$BLOOD" check --all-errors apps/motor/ ;;
  probar) "$BLOOD" test apps/motor/ ;;
  compilar) mkdir -p "$AQUI/salida"; "$BLOOD" build --release motor.main -o "$(ruta "$AQUI")/salida/motor$(case "$BLOOD" in *.exe) echo .exe ;; esac)" ;;
  fisica)
    mkdir -p "$BLOOD_DIR/apps/simulacion"
    cp -r "$AQUI"/simulacion/*.blood "$AQUI/simulacion/c" "$AQUI/simulacion/terceros" "$BLOOD_DIR/apps/simulacion/"
    "$BLOOD" test apps/simulacion/ ;;
  *) echo "Uso: ./construir.sh [revisar|probar|compilar|fisica]" >&2; exit 2 ;;
esac
