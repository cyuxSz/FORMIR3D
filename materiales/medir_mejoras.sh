#!/bin/sh
# Uso desde la raíz: PANTALLA_BASE=ruta/al/binario-de-a1ac11e sh materiales/medir_mejoras.sh [escena.formir:toma ...]
# Regenerar primero con sh tarjeta/gpu/generar.sh y reconstruir pantalla y el banco.
set -eu
PY=python
"$PY" -c "" 2>/dev/null || PY=python3
exec "$PY" "$(dirname "$0")/medir_mejoras.py" "$@"
