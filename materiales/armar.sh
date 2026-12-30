#!/bin/sh
# Junta la prueba con los materiales de `pantalla` tal como están, para comparar contra ellos y no contra una copia vieja. Uso: materiales/armar.sh [blood]
set -e
R="$(cd "$(dirname "$0")/.." && pwd)"; D="${1:-$R/blood}/apps/materiales"
rm -rf "$D"; mkdir -p "$D/gpu" "$D/vulkan"
cp "$R/materiales/package.blood" "$R/materiales/main.blood" "$D/"
cp "$R"/materiales/gpu.c "$R"/materiales/*.inc "$R"/tarjeta/gpu/* "$D/gpu/"
cp "$R"/tarjeta/vulkan/*.inc "$D/vulkan/"
# Materia valida el mundo con Mundo.hacer. Aquí no se arma la escena.
for f in materia materia_ladrillo materia_suelo materia_lados materia_modo materia_azar32 materia_dibujo planeta reparto mundo; do
    sed -e 's/^namespace pantalla/namespace materiales/' -e 's|^///|//|' \
        -e '/^fn Plato\./,/^}/d' -e '/^fn Mundo\.hacer(/,/^}/ { /^}/q; }' \
        "$R/pantalla/$f.blood" > "$D/$f.blood"
done
# Astronomico necesita Orbe con su @derive(Copy). Cuatro ya existe en el banco.
grep -B 1 '^struct Orbe ' "$R/pantalla/orbes.blood" >> "$D/mundo.blood"
