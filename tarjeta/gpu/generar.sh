#!/bin/sh
# Traduce los programas de la tarjeta a HLSL y los compila para Windows. Solo hace falta al cambiarlos; usa dxc 1.9 del SDK de Windows 26100.
# Uso: [DXC=/ruta/dxc.exe] sh tarjeta/gpu/generar.sh
set -e
cd "$(dirname "$0")"
DXC="${DXC:-/c/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64/dxc.exe}"
PY=python; "$PY" -c "" 2>/dev/null || PY=python3
obra="$(mktemp -d ./obra.XXXXXX)"; trap '[ -n "$GUARDA" ] || rm -rf "$obra"' EXIT
hacer() { # salida programa.hlsl modelo entradas...
  salida="$1"; fuente="$2"; modelo="$3"; shift 3
  pids=""
  for f in "$@"; do "$DXC" -nologo -HV 2021 -T "$modelo" -E "$f" -O3 -Wno-conversion -Qstrip_debug -Qstrip_reflect -Fo "$obra/$f" "$obra/$fuente" >&2 & pids="$pids $!"; done
  for pid in $pids; do wait "$pid"; done
  {
    echo "// Generado por tarjeta/gpu/generar.sh. No editar."
    for f in "$@"; do
      [ -s "$obra/$f" ]
      echo "static const uint8_t dx_$f[] = {"
      od -An -v -tu1 -w32 "$obra/$f" | sed 's/  */,/g; s/^,//; s/$/,/'
      echo "};"
    done
  } > "$obra/salida.inc"
  mv "$obra/salida.inc" "$salida"
}
# La biblioteca 6.9 exige DXC de distribución 1.9.2602.16 o posterior.
if [ "$1" = ser ]; then
  for v in 0 1 2 3 4 5 6 7; do
    "$PY" a_hlsl.py "$obra/ser.hlsl" --ser rayos.inc:RAYOS materia.inc camino.inc:$v
    "$DXC" -nologo -HV 2021 -T lib_6_9 -exports ordenar -O3 -Wno-conversion -Qstrip_debug -Fo "$obra/ser" "$obra/ser.hlsl"
    {
      echo "static const uint8_t dx_ser$v[] = {"
      od -An -v -tu1 -w32 "$obra/ser" | sed 's/  */,/g; s/^,//; s/$/,/'
      echo "};"
    } >> "$obra/ordenar.inc"
  done
  {
    echo 'static const Codigo bibliotecas[] = {'
    for v in 0 1 2 3 4 5 6 7; do echo "  {dx_ser$v, sizeof dx_ser$v},"; done
    echo '};'
  } >> "$obra/ordenar.inc"
  mv "$obra/ordenar.inc" ordenar.inc
  exit 0
fi
if [ "$1" != variantes ]; then
  "$PY" a_hlsl.py "$obra/luz.hlsl" rayos.inc:RAYOS materia.inc camino.inc
  hacer programas.inc luz.hlsl cs_6_0 exponer
  "$PY" a_hlsl.py "$obra/unidad.hlsl" --rayquery rayos.inc:RAYOS materia.inc camino.inc
  hacer unidad.inc unidad.hlsl cs_6_5 exponer_tarjeta
fi
# Las variantes quedan aparte para admitir también un árbol sin regenerar.
for v in 1 2 3 4 5 6 7 8 9; do
  "$PY" a_hlsl.py "$obra/v.hlsl" rayos.inc:RAYOS materia.inc camino.inc:$v
  hacer "$obra/mano.inc" v.hlsl cs_6_0 exponer
  "$PY" a_hlsl.py "$obra/v.hlsl" --rayquery rayos.inc:RAYOS materia.inc camino.inc:$v
  hacer "$obra/dxr.inc" v.hlsl cs_6_5 exponer_tarjeta
  sed "s/dx_exponer/dx_v$v/g" "$obra/mano.inc" "$obra/dxr.inc" >> "$obra/variantes.inc"
done
{
  echo 'static const Codigo variantes[][2] = {'
  for nombre in exponer v1 v2 v3 v4 v5 v6 v7 v8 v9; do
    echo "  {{dx_$nombre, sizeof dx_$nombre}, {dx_${nombre}_tarjeta, sizeof dx_${nombre}_tarjeta}},"
  done
  echo '};'
} >> "$obra/variantes.inc"
mv "$obra/variantes.inc" variantes.inc
[ "$1" != variantes ] || exit 0
"$PY" a_hlsl.py "$obra/contraste.hlsl" --contrastar rayos.inc:RAYOS
hacer contraste.inc contraste.hlsl cs_6_5 contrastar
[ "$1" != luz ] || exit 0
"$PY" a_hlsl.py "$obra/materia.hlsl" materia.inc ../../materiales/gpu.c:PRUEBA
hacer ../../materiales/programas-materia.inc materia.hlsl cs_6_0 comparar completo sencillo de_mapa numeros
