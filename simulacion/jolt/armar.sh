#!/bin/sh
# Baja Jolt de su repositorio oficial, comprueba que sea justo esa versión y deja la biblioteca en `simulacion/terceros/`.
set -e
VERSION=v5.7.0
HUELLA=cf16769bb0ede9c45d57d06068ff0689e9702f5c
AQUI="$(cd "$(dirname "$0")" && pwd)"
OBRA="${JOLT_OBRA:-$AQUI/obra}"
ruta() { if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s' "$1"; fi; }
mkdir -p "$OBRA"
[ -d "$OBRA/fuente" ] || git -c advice.detachedHead=false clone --quiet --depth 1 --branch "$VERSION" https://github.com/jrouwe/JoltPhysics "$OBRA/fuente"
[ "$(git -C "$OBRA/fuente" rev-parse HEAD)" = "$HUELLA" ] || { echo "Jolt $VERSION no es la versión esperada" >&2; exit 1; }
[ -z "$(git -C "$OBRA/fuente" status --porcelain)" ] || { echo "La copia de Jolt tiene cambios" >&2; exit 1; }
cmake -S "$(ruta "$AQUI")" -B "$(ruta "$OBRA/salida")" -DJOLT="$(ruta "$OBRA/fuente")" -DCMAKE_BUILD_TYPE=Release -DPROBAR="${PROBAR:-OFF}"
cmake --build "$(ruta "$OBRA/salida")" --config Release --parallel "${TRABAJOS:-4}"
for f in "$OBRA/salida/Release/jolt.dll" "$OBRA/salida/libjolt.so"; do if [ -f "$f" ]; then cp "$f" "$AQUI/../terceros/"; fi; done
