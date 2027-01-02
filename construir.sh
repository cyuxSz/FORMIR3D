#!/bin/sh
# Copia el código al árbol de Blood y lo revisa, prueba o compila. La primera vez prepara Blood.
# Uso: ./construir.sh [revisar|probar|compilar|orden|pantalla|sprites|estilos|puente|sonido|estudio|paquetes|ventana|fisica]   (BLOOD_DIR es opcional: usa otro Blood 0.0.28)
set -e
AQUI="$(cd "$(dirname "$0")" && pwd)"
case "$1" in revisar | probar | compilar | orden | pantalla | sprites | estilos | puente | sonido | estudio | paquetes | ventana | fisica) ;; *) echo "Uso: ./construir.sh [revisar|probar|compilar|orden|pantalla|sprites|estilos|puente|sonido|estudio|paquetes|ventana|fisica]" >&2; exit 2 ;; esac
if [ "$1" = revisar ]; then
  # Estos paquetes se usan sin ventana. Conserva las cadenas al quitar los comentarios.
  (cd "$AQUI" && find agua fisica sonido espacio biblioteca brillos corto estilos servidor filtro modulos orden escena esqueleto escultura jaula particulas terreno pantalla sprites procesos proyecto puente revisor tarjeta trazo vara -name '*.blood' -type f -exec awk '
    /\/\// {
      pos = 1
      while (match(substr($0, pos), /"([^"\\]|\\.)*"|\/\//)) {
        pos += RSTART - 1
        if (substr($0, pos, 2) == "//") { $0 = substr($0, 1, pos - 1); break }
        pos += RLENGTH
      }
    }
    /(^|[^[:alnum:]_])(ui|visor)[[:space:]]*\./ || (FILENAME ~ /package\.blood$/ && /"(ui|visor)"/) || (FILENAME !~ /^tarjeta\// && tolower($0) ~ /d3d12|direct3d[[:space:]]*12/) {
      print FILENAME ":" FNR ": dependencia de la ventana: " $0
      fallo = 1
    }
    END { if (fallo) exit 1 }
  ' {} +) >&2
fi
PAQUETES_BASE="servidor motor esqueleto escultura jaula agua trazo tarjeta visor versiones proyecto biblioteca revisor modulos orden fisica escena corto filtro procesos vara brillos particulas terreno pantalla sprites estilos puente sonido espacio estudio"
if [ -z "$BLOOD_DIR" ]; then "$AQUI/preparar.sh"; BLOOD_DIR="$AQUI/blood"; for p in $PAQUETES_BASE simulacion; do rm -rf "$BLOOD_DIR/apps/$p"; done; fi
BLOOD_DIR="$(cd "$BLOOD_DIR" && pwd)"
ruta() { if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s' "$1"; fi; }
BLOOD="$BLOOD_DIR/blood"; [ -x "$BLOOD.exe" ] && BLOOD="$BLOOD.exe"
# Usa este compilador y no otro que haya instalado en la cuenta.
export BLOOD_TOOLCHAIN=local BLOOD_TOOLCHAIN_AUTO=0
if [ -d "$BLOOD_DIR/std-store" ]; then BLOOD_STD_STORE="$(ruta "$BLOOD_DIR/std-store")"; export BLOOD_STD_STORE; fi
for p in $PAQUETES_BASE; do mkdir -p "$BLOOD_DIR/apps/$p"; cp "$AQUI/$p"/*.blood "$BLOOD_DIR/apps/$p/"; done
# Lo que se guarda ya hecho solo vale para el mismo código de modelado: esta cuenta cambia si cambia cualquiera de estos archivos.
SELLO="$(cat "$AQUI/preparar.sh" "$AQUI"/motor/*.blood "$AQUI"/escultura/*.blood "$AQUI"/jaula/*.blood "$AQUI"/esqueleto/*.blood "$AQUI"/proyecto/*.blood | cksum | tr ' ' '-')"
sed "s/SELLO: str = \"\"/SELLO: str = \"$SELLO\"/" "$AQUI/proyecto/sello.blood" > "$BLOOD_DIR/apps/proyecto/sello.blood"
# El `main` de estos va en un paquete aparte: Blood no acepta que un paquete del que otros dependen reparta servicios.
PROGRAMAS="motor esqueleto estilos orden pantalla sonido tarjeta"
# Van junto a los demás y no dentro: Blood solo reconoce los paquetes que están directo en `apps`.
for p in $PROGRAMAS; do mkdir -p "$BLOOD_DIR/apps/$p-programa"; cp "$AQUI/$p/programa"/*.blood "$BLOOD_DIR/apps/$p-programa/"; done
rm -rf "$BLOOD_DIR/apps/estilos/ejemplos"
cp -r "$AQUI/ejemplos/estilos" "$BLOOD_DIR/apps/estilos/ejemplos"
cp -r "$AQUI/estudio/oye" "$BLOOD_DIR/apps/estudio/"
cp -r "$AQUI/visor/gpu" "$AQUI/visor/recursos/letras" "$BLOOD_DIR/apps/visor/"
cp -r "$AQUI/tarjeta/gpu" "$BLOOD_DIR/apps/tarjeta/"
cp -r "$AQUI/motor/c" "$BLOOD_DIR/apps/motor/"
# Una prueba de pantalla dibuja este ejemplo con sus imágenes.
mkdir -p "$BLOOD_DIR/apps/pantalla/ejemplos"
cp -r "$AQUI/ejemplos/materiales.formir" "$AQUI/ejemplos/texturas" "$BLOOD_DIR/apps/pantalla/ejemplos/"
mkdir -p "$BLOOD_DIR/apps/tarjeta/vulkan"
cp "$AQUI"/tarjeta/vulkan/*.inc "$BLOOD_DIR/apps/tarjeta/vulkan/"
# Windows trae un python3 falso que abre la tienda: se prueba antes de usarlo.
PY=python3; "$PY" -c "" 2>/dev/null || PY=python
# No incorporar huellas viejas de una compilación anterior.
if [ -f "$BLOOD_DIR/apps/tarjeta/vulkan/huellas.inc" ]; then
  "$PY" -c "" 2>/dev/null || { echo "Falta Python para comprobar los programas de Vulkan." >&2; exit 1; }
  "$PY" "$AQUI/tarjeta/vulkan/huellas.py" ||
    rm -f "$BLOOD_DIR/apps/tarjeta/vulkan/huellas.inc"
fi
# Blood no mira CPATH ni deja salir del paquete: las cabeceras de Vulkan se copian al árbol de Blood.
rm -rf "$BLOOD_DIR/apps/tarjeta/cabeceras"
if [ -n "$FORMIR_VULKAN_INCLUDE" ]; then
  [ -f "$FORMIR_VULKAN_INCLUDE/vulkan/vulkan.h" ] || { echo "No hay vulkan/vulkan.h en $FORMIR_VULKAN_INCLUDE" >&2; exit 2; }
  for d in vulkan vk_video; do mkdir -p "$BLOOD_DIR/apps/tarjeta/cabeceras/$d"; cp "$FORMIR_VULKAN_INCLUDE/$d"/*.h "$BLOOD_DIR/apps/tarjeta/cabeceras/$d/"; done
  sed 's|"-Wextra"|"-Wextra", "-Icabeceras"|' "$AQUI/tarjeta/package.blood" > "$BLOOD_DIR/apps/tarjeta/package.blood"
fi
# Los programas buscan las letras en una carpeta junto a ellos.
letras() { mkdir -p "$AQUI/salida/letras"; cp "$AQUI"/visor/recursos/letras/* "$AQUI/salida/letras/"; }
copiar_simulacion() {
    mkdir -p "$BLOOD_DIR/apps/simulacion"
    cp -r "$AQUI"/simulacion/*.blood "$AQUI/simulacion/c" "$AQUI/simulacion/terceros" "$BLOOD_DIR/apps/simulacion/"
}
cd "$BLOOD_DIR"
case "$1" in
  revisar | probar)
    seleccion="$PAQUETES_BASE materiales simulacion"
    if [ "$1" = probar ]; then
      if [ "$(uname -s)" = Linux ]; then
        (
          prueba="$(mktemp)"
          salida="$(mktemp)"
          trap 'rm -f "$prueba" "$salida"' EXIT
          cc -std=gnu17 -Wall -Wextra -Werror -pthread "$AQUI/tarjeta/probar-calor.c" -o "$prueba"
          timeout 10 "$prueba"
          cc -std=gnu17 -O2 -Wall -Wextra -Werror "$AQUI/tarjeta/probar-normales.c" -o "$prueba"
          timeout 60 "$prueba" > "$salida" || { cat "$salida"; exit 1; }
          tail -1 "$salida"
          rm -f "$salida"
        )
      fi
      cp -r "$AQUI/biblioteca/entradas" apps/biblioteca/
      seleccion="${PAQUETES:-$seleccion}"
      # Esta prueba de Blood solo vale si ningún otro paquete usa ui.app, y aquí la ventana lo usa.
      rm -f pkg/ui/app/guide_tests.blood
      set -- test
    else
      set -- check --all-errors
    fi
    for p in $seleccion; do
      case " $PROGRAMAS " in *" $p "*) set -- "$@" "apps/$p-programa/" ;; esac
      case "$p" in
        tarjeta) if [ "$1" = test ]; then
          "$PY" -B "$AQUI/tarjeta/test_vulkan.py"
          "$PY" -B "$AQUI/tarjeta/test_copias.py"
        fi ;;
        materiales) sh "$AQUI/materiales/armar.sh" "$BLOOD_DIR" ;;
        simulacion) copiar_simulacion ;;
      esac
      set -- "$@" "apps/$p/"
    done
    "$BLOOD" "$@"
    # Blood calla lo que dice una prueba que pasa: aquí se ve cuál no comprobó nada por falta de tarjeta.
    if [ "$1" = test ]; then
      case " $seleccion " in *" pantalla "*)
        BLOOD_NO_VERDICT_CACHE=1 "$BLOOD" test --tag tarjeta --show-output apps/pantalla/ 2>&1 | grep -a OMITIDA || : ;;
      esac
    fi ;;
  compilar) mkdir -p "$AQUI/salida"; "$BLOOD" build --release motor.programa.main -o "$(ruta "$AQUI")/salida/motor$(case "$BLOOD" in *.exe) echo .exe ;; esac)" ;;
  orden) letras; mkdir -p "$AQUI/salida/biblioteca"; cp -r "$AQUI"/biblioteca/entradas/* "$AQUI/salida/biblioteca/"; "$BLOOD" build --release orden.programa.main -o "$(ruta "$AQUI")/salida/formir$(case "$BLOOD" in *.exe) echo .exe ;; esac)" ;;
  pantalla) letras; "$BLOOD" build --release pantalla.programa.main -o "$(ruta "$AQUI")/salida/formir-pantalla$(case "$BLOOD" in *.exe) echo .exe ;; esac)" ;;
  sprites) letras; "$BLOOD" build --release sprites.main -o "$(ruta "$AQUI")/salida/formir-sprites$(case "$BLOOD" in *.exe) echo .exe ;; esac)" ;;
  estilos) letras; "$BLOOD" build --release estilos.programa.main -o "$(ruta "$AQUI")/salida/formir-estilos$(case "$BLOOD" in *.exe) echo .exe ;; esac)" ;;
  sonido) mkdir -p "$AQUI/salida"; "$BLOOD" build --release sonido.programa.main -o "$(ruta "$AQUI")/salida/formir-sonido$(case "$BLOOD" in *.exe) echo .exe ;; esac)" ;;
  estudio)
    letras; SALIDA="$(ruta "$AQUI")/salida/formir-estudio$(case "$BLOOD" in *.exe) echo .exe ;; esac)"; "$BLOOD" build --release estudio.main -o "$SALIDA"
    case "$BLOOD" in *.exe) python "$(ruta "$AQUI")/visor/sin_consola.py" "$SALIDA" "$(ruta "$AQUI")/visor/recursos/formir3d.ico" ;; esac ;;
  puente) letras; mkdir -p "$AQUI/salida"; "$BLOOD" build --release puente.main -o "$(ruta "$AQUI")/salida/formir-puente$(case "$BLOOD" in *.exe) echo .exe ;; esac)" ;;
  paquetes)
    # Empaca los módulos que ya se compilaron. Los deja junto a `formir`, listos para `formir modulos instalar`.
    cd "$AQUI"; EXE="$(case "$BLOOD" in *.exe) echo .exe ;; esac)";
    SISTEMA="$(case "$(uname -s)" in Darwin) echo macos ;; Linux) echo linux ;; *) echo windows ;; esac)"
    if [ -f "salida/formir-pantalla$EXE" ]; then
      "$PY" modulos/empacar.py pantalla/modulo.json "$SISTEMA" salida/paquetes "salida/formir-pantalla$EXE=formir-pantalla$EXE" \
        visor/recursos/letras/Barlow-SemiBold.ttf=letras/Barlow-SemiBold.ttf visor/recursos/letras/Barlow-OFL.txt=letras/Barlow-OFL.txt AVISOS.md=AVISOS.md
    fi
    if [ -f "salida/formir-sprites$EXE" ]; then
      "$PY" modulos/empacar.py sprites/modulo.json "$SISTEMA" salida/paquetes "salida/formir-sprites$EXE=formir-sprites$EXE" \
        visor/recursos/letras/Barlow-SemiBold.ttf=letras/Barlow-SemiBold.ttf visor/recursos/letras/Barlow-OFL.txt=letras/Barlow-OFL.txt AVISOS.md=AVISOS.md
    fi
    # Lo deja listo limpiador/traer.sh; sin él no hay paquete.
    if [ -f "salida/limpiador-$SISTEMA/LICENSE.txt" ]; then
      set --; for f in "salida/limpiador-$SISTEMA"/*; do set -- "$@" "$f=$(basename "$f")"; done
      "$PY" modulos/empacar.py limpiador/modulo.json "$SISTEMA" salida/paquetes "$@"
    fi
    if [ -f "salida/formir-estilos$EXE" ]; then
      "$PY" modulos/empacar.py estilos/modulo.json "$SISTEMA" salida/paquetes "salida/formir-estilos$EXE=formir-estilos$EXE" \
        visor/recursos/letras/Barlow-SemiBold.ttf=letras/Barlow-SemiBold.ttf visor/recursos/letras/Barlow-OFL.txt=letras/Barlow-OFL.txt AVISOS.md=AVISOS.md
    fi
    if [ -f "salida/formir-sonido$EXE" ]; then
      "$PY" modulos/empacar.py sonido/modulo.json "$SISTEMA" salida/paquetes "salida/formir-sonido$EXE=formir-sonido$EXE" AVISOS.md=AVISOS.md
    fi
    if [ -f "salida/formir-estudio$EXE" ]; then
      set -- "salida/formir-estudio$EXE=formir-estudio$EXE" AVISOS.md=AVISOS.md
      for f in visor/recursos/letras/*; do set -- "$@" "$f=letras/$(basename "$f")"; done
      "$PY" modulos/empacar.py estudio/modulo.json "$SISTEMA" salida/paquetes "$@"
    fi
    if [ -f "salida/formir-fisica$EXE" ]; then
      MOTOR=libmujoco.so; OTRO=libjolt.so; [ "$EXE" ] && MOTOR=mujoco.dll && OTRO=jolt.dll
      set --; [ -f "simulacion/terceros/$OTRO" ] && set -- "simulacion/terceros/$OTRO=$OTRO"
      "$PY" modulos/empacar.py simulacion/modulo.json "$SISTEMA" salida/paquetes "salida/formir-fisica$EXE=formir-fisica$EXE" \
        "simulacion/terceros/$MOTOR=$MOTOR" "$@" simulacion/terceros/LICENSE=LICENSE-MuJoCo simulacion/terceros/LICENSES_THIRD_PARTY.md=LICENSES-MuJoCo.md \
        visor/recursos/letras/Barlow-SemiBold.ttf=letras/Barlow-SemiBold.ttf visor/recursos/letras/Barlow-OFL.txt=letras/Barlow-OFL.txt AVISOS.md=AVISOS.md
    fi
    if [ -f "salida/formir-puente$EXE" ]; then
      set -- "salida/formir-puente$EXE=formir-puente$EXE" puentes/godot/puente.json=puente.json \
        visor/recursos/letras/Barlow-SemiBold.ttf=letras/Barlow-SemiBold.ttf visor/recursos/letras/Barlow-OFL.txt=letras/Barlow-OFL.txt AVISOS.md=AVISOS.md
      for f in puentes/godot/complemento/*; do set -- "$@" "$f=complemento/$(basename "$f")"; done
      "$PY" modulos/empacar.py puentes/godot/modulo.json "$SISTEMA" salida/paquetes "$@"
    fi ;;
  ventana)
    SALIDA="$(ruta "$AQUI")/salida/formir3d$(case "$BLOOD" in *.exe) echo .exe ;; esac)"
    mkdir -p "$AQUI/salida"; "$BLOOD" build --release visor.main -o "$SALIDA"
    letras
    case "$BLOOD" in *.exe) python "$(ruta "$AQUI")/visor/sin_consola.py" "$SALIDA" "$(ruta "$AQUI")/visor/recursos/formir3d.ico" ;; esac ;;
  fisica)
    copiar_simulacion
    "$BLOOD" test apps/simulacion/
    letras; EXE="$(case "$BLOOD" in *.exe) echo .exe ;; esac)"
    "$BLOOD" build --release simulacion.main -o "$(ruta "$AQUI")/salida/formir-fisica$EXE"
    for f in mujoco.dll libmujoco.so jolt.dll libjolt.so; do if [ -f "$AQUI/simulacion/terceros/$f" ]; then cp "$AQUI/simulacion/terceros/$f" "$AQUI/salida/"; fi; done ;;
esac
