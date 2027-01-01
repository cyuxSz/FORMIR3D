#!/bin/sh
# Programa de líquido aparte para mantener el binario de las escenas secas.
set -eu
cd "$(dirname "$0")"
DXC="${DXC:-/c/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64/dxc.exe}"
obra=$(mktemp -d ./agua.XXXXXX)
trap 'rm -rf "$obra"' EXIT
for tipo in unidad arbol; do
  set -- --rayquery
  modelo=cs_6_5
  entrada=exponer_tarjeta
  if [ "$tipo" = arbol ]; then set --; modelo=cs_6_0; entrada=exponer; fi
  python a_hlsl.py --sin-parejas "$obra/$tipo.hlsl" "$@" rayos.inc:RAYOS modo.inc:COMPLETO vuelta.inc materia.inc brillos.inc procesos.inc cine.inc planeta.inc cielo.inc camino.inc
  "$DXC" -nologo -HV 2021 -T "$modelo" -E "$entrada" -O3 -Wno-conversion -Qstrip_debug -Qstrip_reflect -Fo "$obra/$tipo" "$obra/$tipo.hlsl"
  {
    echo "static const uint8_t dx_agua_$tipo[] = {"
    od -An -v -tu1 -w32 "$obra/$tipo" | sed 's/  */,/g; s/^,//; s/$/,/'
    echo '};'
  } >> "$obra/agua.inc"
done
mv "$obra/agua.inc" agua.inc
python a_hlsl.py "$obra/video.hlsl" video.inc
"$DXC" -nologo -HV 2021 -T cs_6_0 -E limpiar_video -O3 -Wno-conversion -Qstrip_debug -Qstrip_reflect -Fo "$obra/video" "$obra/video.hlsl"
{
  echo '#define GUIAS_25_limpiar_video 1'
  echo 'static const uint8_t dx_limpiar_video[] = {'
  od -An -v -tu1 -w32 "$obra/video" | sed 's/  */,/g; s/^,//; s/$/,/'
  echo '};'
  echo '#define ESPACIAL_VIDEO 1'
} > "$obra/programas-video.inc"
mv "$obra/programas-video.inc" programas-video.inc
