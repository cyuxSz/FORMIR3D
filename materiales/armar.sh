#!/bin/sh
# Junta la prueba con los materiales de `pantalla` tal como están, para comparar contra ellos y no contra una copia vieja. Uso: materiales/armar.sh [blood]
set -e
R="$(cd "$(dirname "$0")/.." && pwd)"; D="${1:-$R/blood}/apps/materiales"
rm -rf "$D"; mkdir -p "$D/gpu"
cp "$R/materiales/package.blood" "$R/materiales/main.blood" "$D/"
cp "$R"/materiales/gpu.c "$R"/materiales/*.inc "$R"/tarjeta/gpu/* "$D/gpu/"
# Lo de `Plato` es de la escena entera y aquí no hace falta.
for f in materia materia_modo materia_azar32 planeta reparto; do sed -e 's/^namespace pantalla/namespace materiales/' -e 's|^///|//|' -e '/^fn Plato\./,/^}/d' "$R/pantalla/$f.blood" > "$D/$f.blood"; done
