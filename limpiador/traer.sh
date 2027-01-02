#!/bin/sh
# Baja Open Image Denoise 2.5.1 de su publicación oficial, comprueba su huella y deja lo necesario en salida/limpiador-SISTEMA.
# Uso: limpiador/traer.sh [windows|linux]   Después: ./construir.sh paquetes
set -e
cd "$(dirname "$0")/.."
SISTEMA="$1"
[ "$SISTEMA" ] || { SISTEMA=windows; [ "$(uname -s)" != Linux ] || SISTEMA=linux; }
case "$SISTEMA" in
  windows) ARCHIVO=oidn-2.5.1.x64.windows.zip; HUELLA=f11f91bc072a5e3a564515724cb72ab8fcfbc445c84a84c197ff9b16cc01396f ;;
  linux) ARCHIVO=oidn-2.5.1.x86_64.linux.tar.gz; HUELLA=743c3e2aff8c220d5d70fe6cb970fb3d36f2702d2693c61d1d148e404cf37cd6 ;;
  *) echo "Uso: limpiador/traer.sh [windows|linux]" >&2; exit 2 ;;
esac
mkdir -p salida/baja
if [ -f "salida/baja/$ARCHIVO" ] && ! echo "$HUELLA  salida/baja/$ARCHIVO" | sha256sum -c > /dev/null 2>&1; then
  rm -f "salida/baja/$ARCHIVO"
fi
if [ ! -f "salida/baja/$ARCHIVO" ]; then
  curl -fsSL -o "salida/baja/$ARCHIVO.parcial" "https://github.com/RenderKit/oidn/releases/download/v2.5.1/$ARCHIVO"
  echo "$HUELLA  salida/baja/$ARCHIVO.parcial" | sha256sum -c
  mv "salida/baja/$ARCHIVO.parcial" "salida/baja/$ARCHIVO"
fi
echo "$HUELLA  salida/baja/$ARCHIVO" | sha256sum -c
rm -rf "salida/limpiador-$SISTEMA"
"$(command -v python3 || command -v python)" limpiador/sacar.py "salida/baja/$ARCHIVO" "salida/limpiador-$SISTEMA"
