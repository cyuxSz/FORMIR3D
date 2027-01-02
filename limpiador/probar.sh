#!/bin/sh
# Prueba el módulo ya empacado con el programa ya compilado: lo instala, limpia un cuadro, lo compara con el nuestro y lo quita.
# Antes: ./construir.sh orden, ./construir.sh pantalla, limpiador/traer.sh y ./construir.sh paquetes
set -e
cd "$(dirname "$0")/../salida"
foto() { rm -rf "limpia-$1"; FORMIR_LIMPIADOR="$2" ./formir-pantalla ../tarjeta/medir.formir --toma medir "limpia-$1" --cuadro 12 --tamano 320x180 --muestras "$3" > "limpia-$1.txt" 2>&1 || { cat "limpia-$1.txt"; exit 1; }; }
igual() { cmp -s "limpia-$1/cuadro-0012.png" "limpia-$2/cuadro-0012.png"; }
usa() { grep -q "Open Image Denoise en" "limpia-$1.txt"; }
di() { echo "$1"; exit 1; }
COPIA=""
PREVIO=0
if [ -d modulos/limpiador ]; then
  PREVIO=1
  COPIA=$(mktemp -d)
  cp -a modulos/limpiador "$COPIA/"
fi
restaurar() {
  ./formir modulos quitar limpiador > /dev/null 2>&1 || true
  if [ "$PREVIO" = 1 ]; then
    mkdir -p modulos
    cp -a "$COPIA/limpiador" modulos/
    rm -rf "$COPIA"
  fi
}
trap restaurar EXIT
./formir modulos quitar limpiador > /dev/null 2>&1 || true
foto sin "" 16; ! usa sin || di "se usó sin estar instalado"
./formir modulos instalar limpiador
foto con "" 16; usa con || { cat limpia-con.txt; di "instalado y no se usó"; }
! igual sin con || di "la imagen no cambió"
foto otra "" 16; igual con otra || di "dos corridas iguales dieron imágenes distintas"
foto propio propio 16; ! usa propio && igual sin propio || di "FORMIR_LIMPIADOR=propio no dejó el nuestro"
foto muchas "" 512; usa muchas || di "no se usó con 512 muestras"
./formir modulos apagar limpiador
foto apagado "" 16; igual sin apagado || di "apagado cambió la imagen"
./formir modulos quitar limpiador
grep -h "limpiador:" limpia-con.txt limpia-muchas.txt
echo "limpiador: todo bien"
