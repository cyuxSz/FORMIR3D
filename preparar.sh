#!/bin/sh
# Descarga Blood en la versión exacta que usa la app, comprueba su huella y aplica los parches de `parches/`.
# Uso: ./preparar.sh   (queda en BLOOD_DIR o, si no se indica, en blood/)
set -e
VERSION=0.0.22
COMMIT=0d07ddcf89721ce27cff19f8a346029fc0f28937
ORIGEN=https://github.com/anomalyco/blood
AQUI="$(cd "$(dirname "$0")" && pwd)"
DESTINO="${BLOOD_DIR:-$AQUI/blood}"
falla() { echo "preparar: $*" >&2; exit 1; }

case "$(uname -s)-$(uname -m)" in
  Linux-x86_64) PAQUETE=blood-$VERSION-linux-x86_64.tar.gz HUELLA=f2189452575967f00d754e8a9c67dc6a915f9d8e8110b65514dcf52547e20b7b ;;
  MINGW*-x86_64 | MSYS*-x86_64) PAQUETE=blood-$VERSION-windows-x86_64.zip HUELLA=52292dd17861f8f33edab7b8f395e52487d184c5da01c6e2392d2cb2132cfbff ;;
  *) falla "no hay un paquete fijado para $(uname -s) $(uname -m)" ;;
esac
PARCHES="$(cat "$AQUI"/parches/*.patch 2>/dev/null | sha256sum | cut -d' ' -f1)"
MARCA="$COMMIT $HUELLA $PARCHES"
[ "$(cat "$DESTINO/.preparado" 2>/dev/null)" != "$MARCA" ] || { echo "Blood $VERSION ya está listo en $DESTINO"; exit 0; }
[ ! -e "$DESTINO" ] || falla "$DESTINO ya existe y no coincide con esta versión. Muévelo o bórralo y repite."

# Todo se arma aparte y se mueve al final: si algo falla no queda un Blood a medias.
mkdir -p "$(dirname "$DESTINO")"
OBRA="$(mktemp -d "$DESTINO.XXXXXX")"
trap 'rm -rf "$OBRA"' EXIT
trap 'exit 1' HUP INT TERM
echo "Descargando Blood $VERSION..."
curl -fsSL --proto '=https' --retry 3 -o "$OBRA/$PAQUETE" "$ORIGEN/releases/download/v$VERSION/$PAQUETE"
[ "$(sha256sum "$OBRA/$PAQUETE" | cut -d' ' -f1)" = "$HUELLA" ] || falla "la huella de $PAQUETE no coincide"
git -c core.autocrlf=false -c core.eol=lf -c core.symlinks=false -c advice.detachedHead=false \
  clone -q --depth 1 --branch "v$VERSION" "$ORIGEN.git" "$OBRA/blood"
[ "$(git -C "$OBRA/blood" rev-parse HEAD)" = "$COMMIT" ] || falla "el código de v$VERSION no es el esperado"
git -C "$OBRA/blood" config core.autocrlf false
case "$PAQUETE" in
  *.zip)
    # El tar de Windows abre archivos .zip; el de Git Bash no.
    mkdir "$OBRA/paquete"
    "$(cygpath -u "$SYSTEMROOT")/System32/tar.exe" -xf "$(cygpath -m "$OBRA/$PAQUETE")" -C "$(cygpath -m "$OBRA/paquete")" bin share
    mv "$OBRA/paquete/bin/blood.exe" "$OBRA/blood/"; mv "$OBRA/paquete/share/blood/std-store" "$OBRA/blood/" ;;
  *) tar -xzf "$OBRA/$PAQUETE" -C "$OBRA/blood" blood blood-dev std-store ;;
esac
for p in "$AQUI"/parches/*.patch; do [ ! -e "$p" ] || git -C "$OBRA/blood" apply "$p"; done
printf '%s\n' "$MARCA" > "$OBRA/blood/.preparado"
mv "$OBRA/blood" "$DESTINO"
echo "Blood $VERSION listo en $DESTINO"
