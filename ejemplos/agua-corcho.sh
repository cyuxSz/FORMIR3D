#!/usr/bin/env bash
set -eu
f=${1:-agua-corcho.formir}
if test -e "$f"; then echo "Ya existe $f" >&2; exit 1; fi
formir hacer "$f" "pieza Fuente" "poner Fuente caja ancho=96 fondo=96 alto=60 z=12" \
  "pieza Corcho" "poner Corcho caja ancho=36 fondo=36 alto=30 z=23" \
  "pieza Vaso" "poner Vaso caja ancho=120 fondo=120 alto=100" "poner Vaso caja ancho=100 fondo=100 alto=100 z=10 modo=quitar" \
  "material Fuente vidrio color=#b2eafa aspereza=0.03 transparencia=0.98" "material Vaso vidrio transparencia=0.94" "material Corcho madera" "nueva toma 0.20" "camara toma 0 desde=210,-340,240 hacia=0,0,55 abertura=45" \
  "liquido toma agregar Agua pieza=Fuente choca=Vaso responde=Corcho detalle=12 espuma=0"
formir-fisica "$f" "cuerpo toma Corcho densidad=180" "ajustar toma motor=jolt cps=30 paso=3" --simular toma
