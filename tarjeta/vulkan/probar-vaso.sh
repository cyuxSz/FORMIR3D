#!/bin/sh
# Desde la raíz, con el candado de render. Requiere pantalla con Vulkan y Pillow.
set -eu
dir=$(mktemp -d salida/vaso.XXXXXX)
cp tarjeta/vulkan/vaso.formir "$dir/vaso.formir"
echo "Resultados en $dir"
foto() {
    nombre=$1
    cuadro=$2
    shift 2
    nvidia-smi --query-gpu=temperature.gpu --format=csv,noheader,nounits |
        awk 'BEGIN { bien=0 } NR==1 { bien=($1>0 && $1<83) } END { exit !bien }'
    salida/formir-pantalla.exe "$dir/vaso.formir" --toma llenar "$dir/$nombre" \
        --cps 60 --cuadro "$cuadro" --tamano 64x64 --muestras 512 --sin limpiar,grano "$@" \
        >"$dir/$nombre.log" 2>&1 || { cat "$dir/$nombre.log"; exit 1; }
    if [ "$nombre" != cpu ]; then
        grep -q 'rayos=tarjeta' "$dir/$nombre.log"
        if [ "$FORMIR_VULKAN" = 1 ]; then
            grep -q 'Vulkan: imagen trazada con ray_query' "$dir/$nombre.log"
        fi
    fi
}
foto cpu 0-1
for api in dx vk; do
    export FORMIR_VULKAN=0
    if [ "$api" = vk ]; then export FORMIR_VULKAN=1; fi
    foto "$api" 0-1 --tarjeta
    foto "$api-suelto" 1 --tarjeta
    cmp "$dir/$api/cuadro-0001.png" "$dir/$api-suelto/cuadro-0001.png"
done
for k in 0000 0001; do
    python tarjeta/vulkan/comparar-agua.py "$dir/cpu/cuadro-$k.png" \
        "$dir/dx/cuadro-$k.png" "$dir/vk/cuadro-$k.png" "$dir/mapas/$k"
done
