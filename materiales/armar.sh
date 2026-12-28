#!/bin/sh
# Junta la prueba con los materiales de `pantalla` tal como están, para comparar contra ellos y no contra una copia vieja. Uso: materiales/armar.sh [blood]
set -e
R="$(cd "$(dirname "$0")/.." && pwd)"; D="${1:-$R/blood}/apps/materiales"
rm -rf "$D"; mkdir -p "$D/gpu"
cp "$R/materiales/package.blood" "$R/materiales/main.blood" "$D/"
cp "$R/materiales/gpu.c" "$R/tarjeta/gpu/tarjeta.c" "$R/tarjeta/gpu/rayos.inc" "$R/tarjeta/gpu/materia.inc" "$D/gpu/"
for f in materia reparto; do sed 's/^namespace pantalla/namespace materiales/' "$R/pantalla/$f.blood" > "$D/$f.blood"; done
