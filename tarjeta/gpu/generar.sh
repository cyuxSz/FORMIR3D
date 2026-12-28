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
# De cada programa de luz salen dos: el sencillo y el completo.
dos() { # salida modelo entrada
  { hacer "$obra/a.inc" sencillo.hlsl "$2" "$3"; hacer "$obra/b.inc" completo.hlsl "$2" "$3_completo"; }
  { cat "$obra/a.inc"; sed 1d "$obra/b.inc"; } > "$1"
}
"$PY" a_hlsl.py "$obra/sencillo.hlsl" rayos.inc:RAYOS materia.inc camino.inc
"$PY" a_hlsl.py "$obra/completo.hlsl" rayos.inc:RAYOS modo.inc:COMPLETO materia.inc brillos.inc procesos.inc cielo.inc planeta.inc camino.inc
sed -i 's/\bvoid exponer(/void exponer_completo(/' "$obra/completo.hlsl"
dos programas.inc cs_6_0 exponer
extra() { # sufijo fuentes...
  sufijo="$1"; shift
  for modo in mano unidad; do
    opcion=
    if [ "$modo" = unidad ]; then opcion=--rayquery; fi
    "$PY" a_hlsl.py "$obra/extra.hlsl" $opcion rayos.inc:RAYOS modo.inc:COMPLETO materia.inc brillos.inc procesos.inc cielo.inc planeta.inc "$@" camino.inc
    if [ "$modo" = unidad ]; then
      sed -i "s/#define exponer exponer_tarjeta$/#define exponer exponer_tarjeta_$sufijo/" "$obra/extra.hlsl"
      hacer "$obra/mas.inc" extra.hlsl cs_6_5 "exponer_tarjeta_$sufijo"
      sed 1d "$obra/mas.inc" >> unidad.inc
    else
      sed -i "s/void exponer(/void exponer_$sufijo(/" "$obra/extra.hlsl"
      hacer "$obra/mas.inc" extra.hlsl cs_6_0 "exponer_$sufijo"
      sed 1d "$obra/mas.inc" >> programas.inc
    fi
  done
}
"$PY" a_hlsl.py "$obra/sencillo.hlsl" --rayquery rayos.inc:RAYOS materia.inc camino.inc
"$PY" a_hlsl.py "$obra/completo.hlsl" --rayquery rayos.inc:RAYOS modo.inc:COMPLETO materia.inc brillos.inc procesos.inc cielo.inc planeta.inc camino.inc
sed -i 's/#define exponer exponer_tarjeta$/#define exponer exponer_tarjeta_completo/' "$obra/completo.hlsl"
dos unidad.inc cs_6_5 exponer_tarjeta
extra capas capas.inc
"$PY" a_hlsl.py "$obra/contraste.hlsl" --contrastar rayos.inc:RAYOS
hacer contraste.inc contraste.hlsl cs_6_5 contrastar
[ "$1" != luz ] || exit 0
"$PY" a_hlsl.py "$obra/materia.hlsl" modo.inc:COMPLETO materia.inc ../../materiales/gpu.c:PRUEBA
hacer ../../materiales/programas-materia.inc materia.hlsl cs_6_0 comparar completo sencillo de_mapa numeros
