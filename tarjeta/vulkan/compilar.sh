#!/bin/sh
# Compila con dxc a SPIR-V los programas de luz con rayos que usa Windows y los valida con spirv-val.
# También compila tarjeta/vulkan/probar.hlsl a tarjeta/vulkan/probar.spv para ejecutar probar.c.
# Uso: [DXC=/ruta/dxc] [SPIRV_VAL=/ruta/spirv-val] [GUARDA=1] sh tarjeta/vulkan/compilar.sh

DXC="${DXC:-dxc}"
if ! command -v "$DXC" >/dev/null 2>&1 && [ ! -x "$DXC" ]; then
  echo "Error: falta dxc. Instálalo (p. ej. Vulkan SDK) o indica DXC=/ruta/dxc; este guion no lo descarga." >&2
  exit 1
fi

SPIRV_VAL="${SPIRV_VAL:-spirv-val}"
if ! command -v "$SPIRV_VAL" >/dev/null 2>&1 && [ ! -x "$SPIRV_VAL" ]; then
  echo "Error: falta spirv-val (spirv-tools o Vulkan SDK). Indícalo en PATH o con SPIRV_VAL=/ruta/spirv-val; este guion no lo descarga." >&2
  exit 1
fi

PY="${PY:-python3}"
if ! command -v "$PY" >/dev/null 2>&1; then
  PY=python
  if ! command -v "$PY" >/dev/null 2>&1; then
    echo "Error: falta python3 o python para ejecutar tarjeta/gpu/a_hlsl.py." >&2
    exit 1
  fi
fi

AQUI="$(cd "$(dirname "$0")" && pwd)"
GPU="$(cd "$AQUI/../gpu" && pwd)"
origen="$("$PY" "$AQUI/huellas.py" --fuentes)" || exit 1
PROBAR_SPV="${PROBAR_SPV:-$AQUI/probar.spv}"

obra="$(mktemp -d "${TMPDIR:-/tmp}/formir-vulkan.XXXXXX")" || exit 1
trap '[ -n "$GUARDA" ] || rm -rf "$obra"' EXIT

total=0
pasaron=0
fallaron=0
tabla="$obra/tabla.txt"
errores="$obra/errores.txt"
: > "$tabla"
: > "$errores"

compilar_uno() {
  nombre="$1"
  hlsl="$2"
  entrada="$3"
  destino="$4"
  total=$((total + 1))
  spv="$obra/$nombre.spv"
  err="$obra/$nombre.err"

  if ! "$DXC" -nologo -HV 2021 -T cs_6_5 -E "$entrada" -O3 -Wno-conversion \
       -spirv -fspv-target-env=vulkan1.3 -fspv-extension=SPV_KHR_ray_query -fvk-use-scalar-layout \
       -Fo "$spv" "$hlsl" >"$err" 2>&1; then
    fallaron=$((fallaron + 1))
    printf '%-20s %-26s %-16s %s\n' "$nombre" "$entrada" "FALLO dxc" "-" >> "$tabla"
    {
      printf '\n=== %s (%s) [dxc] ===\n' "$nombre" "$entrada"
      cat "$err"
    } >> "$errores"
    return 0
  fi

  if ! "$SPIRV_VAL" --target-env vulkan1.3 --scalar-block-layout "$spv" >"$err" 2>&1; then
    fallaron=$((fallaron + 1))
    printf '%-20s %-26s %-16s %s\n' "$nombre" "$entrada" "FALLO spirv-val" "-" >> "$tabla"
    {
      printf '\n=== %s (%s) [spirv-val] ===\n' "$nombre" "$entrada"
      cat "$err"
    } >> "$errores"
    return 0
  fi

  bytes="$(wc -c < "$spv" | tr -d '[:space:]')"
  pasaron=$((pasaron + 1))
  printf '%-20s %-26s %-16s %s\n' "$nombre" "$entrada" "OK" "$bytes" >> "$tabla"
  if [ -n "$destino" ]; then
    cp "$spv" "$destino" || exit 1
  fi
}

# Ojo: a_hlsl.py toma --sin-parejas primero y luego la ruta de salida.
generar_rayquery() {
  nombre="$1"
  entrada="$2"
  renombrar="$3"
  pareja="$4"
  shift 4
  hlsl="$obra/$nombre.hlsl"
  err="$obra/$nombre.err"

  if [ "$pareja" = "si" ]; then
    gen_ok=0
    (cd "$GPU" && "$PY" a_hlsl.py --spirv "$hlsl" --rayquery "$@") >"$err" 2>&1 && gen_ok=1
  else
    gen_ok=0
    (cd "$GPU" && "$PY" a_hlsl.py --spirv --sin-parejas "$hlsl" --rayquery "$@") >"$err" 2>&1 && gen_ok=1
  fi

  if [ "$gen_ok" -ne 1 ]; then
    total=$((total + 1))
    fallaron=$((fallaron + 1))
    printf '%-20s %-26s %-16s %s\n' "$nombre" "$entrada" "FALLO a_hlsl" "-" >> "$tabla"
    {
      printf '\n=== %s (%s) [a_hlsl.py] ===\n' "$nombre" "$entrada"
      cat "$err"
    } >> "$errores"
    return 0
  fi

  if [ -n "$renombrar" ]; then
    sed "s/#define exponer exponer_tarjeta$/#define exponer $renombrar/" "$hlsl" > "$hlsl.tmp" && mv "$hlsl.tmp" "$hlsl" || exit 1
  fi

  compilar_uno "$nombre" "$hlsl" "$entrada" ""
}

# Programas principales de unidad.inc (sin parejas)
generar_rayquery sencillo exponer_tarjeta "" no rayos.inc:RAYOS vuelta.inc materia.inc camino.inc
generar_rayquery completo exponer_tarjeta_completo exponer_tarjeta_completo no rayos.inc:RAYOS modo.inc:COMPLETO vuelta.inc materia.inc brillos.inc procesos.inc cine.inc planeta.inc cielo.inc camino.inc
generar_rayquery rapida exponer_tarjeta_rapida exponer_tarjeta_rapida no rayos.inc:RAYOS modo.inc:COMPLETO vuelta.inc materia.inc materia_rapida.inc brillos.inc procesos.inc cine.inc planeta.inc cielo.inc camino.inc:10
generar_rayquery amplio exponer_tarjeta_amplio exponer_tarjeta_amplio no rayos.inc:RAYOS modo.inc:AMPLIO vuelta.inc materia.inc materia_rapida.inc brillos.inc procesos.inc cine.inc planeta.inc cielo.inc camino.inc:10
generar_rayquery imagen exponer_tarjeta_imagen exponer_tarjeta_imagen no rayos.inc:RAYOS modo.inc:AMPLIO vuelta.inc materia.inc materia_rapida.inc brillos.inc procesos.inc cine.inc planeta.inc cielo.inc camino.inc:12

# Programas principales de unidad.inc (con parejas)
generar_rayquery pareja_sencillo exponer_tarjeta "" si rayos.inc:RAYOS vuelta.inc materia.inc camino.inc
generar_rayquery pareja_completo exponer_tarjeta_completo exponer_tarjeta_completo si rayos.inc:RAYOS modo.inc:COMPLETO vuelta.inc materia.inc brillos.inc procesos.inc cine.inc planeta.inc cielo.inc camino.inc
generar_rayquery pareja_rapida exponer_tarjeta_rapida exponer_tarjeta_rapida si rayos.inc:RAYOS modo.inc:COMPLETO vuelta.inc materia.inc materia_rapida.inc brillos.inc procesos.inc cine.inc planeta.inc cielo.inc camino.inc:10

# Variantes de rayos de variantes.inc
for v in 1 2 3 4 5 6 7 8 9; do
  generar_rayquery "variante_$v" exponer_tarjeta "" no rayos.inc:RAYOS vuelta.inc materia.inc "camino.inc:$v"
done

# Programa de contraste mano vs tarjeta de contraste.inc
hlsl_contraste="$obra/contraste.hlsl"
if (cd "$GPU" && "$PY" a_hlsl.py --spirv "$hlsl_contraste" --contrastar rayos.inc:RAYOS) >"$obra/contraste.err" 2>&1; then
  compilar_uno contraste "$hlsl_contraste" contrastar ""
else
  total=$((total + 1))
  fallaron=$((fallaron + 1))
  printf '%-20s %-26s %-16s %s\n' "contraste" "contrastar" "FALLO a_hlsl" "-" >> "$tabla"
  {
    printf '\n=== contraste (contrastar) [a_hlsl.py] ===\n'
    cat "$obra/contraste.err"
  } >> "$errores"
fi

# Sombreador mínimo propio para probar.c
compilar_uno probar "$AQUI/probar.hlsl" main "$PROBAR_SPV"

printf '%-20s %-26s %-16s %s\n' "Programa" "Entrada" "Estado" "Bytes"
printf '%s\n' "------------------------------------------------------------------------"
cat "$tabla"
printf '%s\n' "------------------------------------------------------------------------"
printf 'Resumen: %d/%d pasaron (%d fallaron)\n' "$pasaron" "$total" "$fallaron"

if [ -n "$GUARDA" ]; then
  printf 'Archivos intermedios guardados en: %s\n' "$obra"
fi

if [ "$fallaron" -gt 0 ]; then
  printf '\nErrores exactos:\n'
  cat "$errores"
  exit 1
fi
# Publicar el juego de luz solo si pasó la validación completa.
"$PY" "$AQUI/huellas.py" --guardar "$obra" "$origen" || exit 1
for nombre in sencillo completo amplio rapida imagen; do
  cp "$obra/$nombre.spv" "$AQUI/$nombre.spv" || exit 1
done
cp "$obra/huellas.inc" "$AQUI/huellas.inc" || exit 1
"$PY" "$AQUI/huellas.py"
