#!/usr/bin/env bash
set -eu
f=${1:-agua-mantel.formir}
if test -e "$f"; then echo "Ya existe $f" >&2; exit 1; fi
formir hacer "$f" "pieza Fuente" "poner Fuente caja ancho=48 fondo=48 alto=32 z=92" \
  "pieza Mantel" "poner Mantel caja ancho=96 fondo=96 alto=2 z=54" \
  "pieza Vaso" "poner Vaso caja ancho=120 fondo=120 alto=100" "poner Vaso caja ancho=100 fondo=100 alto=100 z=10 modo=quitar" \
  "material Fuente vidrio color=#b2eafa aspereza=0.03 transparencia=0.98" "material Vaso vidrio transparencia=0.94" "material Mantel color=#d99a64 aspereza=0.9" "nueva toma 0.20" "camara toma 0 desde=210,-340,240 hacia=0,0,55 abertura=45" \
  "liquido toma agregar Agua pieza=Fuente choca=Vaso responde=Mantel detalle=12 espuma=0 porosidad=0.65 humedad=0.08"
formir-fisica "$f" "tela toma Mantel lado=18 sujeta=esquinas gramos=200" "ajustar toma motor=jolt cps=30 paso=3" --simular toma
