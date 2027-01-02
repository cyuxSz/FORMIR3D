#!/usr/bin/env bash
set -eu
f=${1:-agua-vuelco.formir}
if test -e "$f"; then echo "Ya existe $f" >&2; exit 1; fi
formir hacer "$f" "pieza Fuente" "poner Fuente caja ancho=96 fondo=96 alto=60 z=12" \
  "pieza Cubo" "poner Cubo caja ancho=120 fondo=120 alto=100" \
  "poner Cubo caja ancho=100 fondo=100 alto=100 z=10 modo=quitar" \
  "material Fuente vidrio color=#b2eafa aspereza=0.03 transparencia=0.98" "nueva toma 0.20" "camara toma 0 desde=300,-480,210 hacia=0,0,-50 abertura=45" \
  "liquido toma agregar Agua pieza=Fuente responde=Cubo detalle=12 espuma=0"
formir-fisica "$f" "cuerpo toma Cubo densidad=750 giro=0,640,0" "ajustar toma motor=jolt cps=30 paso=3" --simular toma
