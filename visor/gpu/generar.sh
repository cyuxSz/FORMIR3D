#!/bin/sh
# Vuelve a compilar vista.hlsl en sombras.inc. Solo hace falta al cambiar los shaders; usa dxc 1.9 del SDK de Windows 26100.
# Uso: DXC=/ruta/a/dxc.exe sh visor/gpu/generar.sh
set -e
cd "$(dirname "$0")"
DXC="${DXC:-/c/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64/dxc.exe}"
obra="$(mktemp -d ./obra.XXXXXX)"; trap 'rm -rf "$obra"' EXIT
for f in cara_vs cara_ps linea_vs linea_ps suelo_vs suelo_ps tapa_ps vidrio_ps hilo_ps capas_ps; do
  "$DXC" -nologo -T "${f##*_}_6_0" -E "$f" -O3 -WX -Qstrip_debug -Qstrip_reflect -Fo "$obra/$f" vista.hlsl >&2 &
done
wait
{
  echo "// Generado por generar.sh a partir de vista.hlsl. No editar."
  echo "#define VISTA_TAMANOS 1 // La luz de una copia no depende de su tamaño."
  echo "// SHA-256 de vista.hlsl: $(tr -d '\r' < vista.hlsl | sha256sum | cut -d' ' -f1)"
  for f in cara_vs cara_ps linea_vs linea_ps suelo_vs suelo_ps tapa_ps vidrio_ps hilo_ps capas_ps; do
    [ -s "$obra/$f" ]
    echo "static const uint8_t $f[] = {"
    od -An -v -tu1 -w32 "$obra/$f" | sed 's/  */,/g; s/^,//; s/$/,/'
    echo "};"
  done
} > "$obra/sombras.inc"
mv "$obra/sombras.inc" sombras.inc
