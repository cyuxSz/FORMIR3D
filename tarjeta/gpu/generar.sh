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
  for f in "$@"; do "$DXC" -nologo -HV 2021 -T "$modelo" -E "$f" -O3 -Wno-conversion -Qstrip_debug -Qstrip_reflect -Fo "$obra/$f" "$obra/$fuente" >&2 & done
  for f in "$@"; do wait; done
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
"$PY" a_hlsl.py "$obra/zonas.hlsl" rayos.inc:RAYOS materia.inc camino.inc zonas.inc
hacer zonas-mano.inc zonas.hlsl cs_6_0 por_zonas
"$PY" a_hlsl.py "$obra/zonas-unidad.hlsl" --rayquery rayos.inc:RAYOS materia.inc camino.inc zonas.inc
hacer zonas-unidad.inc zonas-unidad.hlsl cs_6_5 por_zonas_tarjeta
"$PY" a_hlsl.py "$obra/elegir.hlsl" elegir.inc
hacer zonas-elegir.inc elegir.hlsl cs_6_0 estimar compactar
[ "$1" != zonas ] || exit 0
"$PY" a_hlsl.py "$obra/luz.hlsl" rayos.inc:RAYOS materia.inc camino.inc
hacer programas.inc luz.hlsl cs_6_0 exponer
"$PY" a_hlsl.py "$obra/unidad.hlsl" --rayquery rayos.inc:RAYOS materia.inc camino.inc
hacer unidad.inc unidad.hlsl cs_6_5 exponer_tarjeta
"$PY" a_hlsl.py "$obra/contraste.hlsl" --contrastar rayos.inc:RAYOS
hacer contraste.inc contraste.hlsl cs_6_5 contrastar
[ "$1" != luz ] || exit 0
"$PY" a_hlsl.py "$obra/materia.hlsl" materia.inc ../../materiales/gpu.c:PRUEBA
hacer ../../materiales/programas-materia.inc materia.hlsl cs_6_0 comparar completo sencillo de_mapa numeros
