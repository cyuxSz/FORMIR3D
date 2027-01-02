#!/bin/sh
# Traduce los programas de la tarjeta a HLSL y los compila para Windows. Solo hace falta al cambiarlos; usa dxc 1.9 del SDK de Windows 26100.
# Uso: [DXC=/ruta/dxc.exe] sh tarjeta/gpu/generar.sh [blood|luz|imagen|variantes|ser]
# Con `blood` solo pasa los mundos y el cielo a `pantalla/orbes.blood`: hace falta al cambiar `planeta.inc` o `cielo.inc`.
set -e
cd "$(dirname "$0")"
DXC="${DXC:-/c/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64/dxc.exe}"
PY=python; "$PY" -c "" 2>/dev/null || PY=python3
"$PY" a_blood.py ../../pantalla/orbes.blood planeta.inc cielo.inc
[ "$1" != blood ] || exit 0
# El DXIL se puede regenerar aunque falten los programas de Vulkan.
"$PY" ../vulkan/huellas.py || echo "Vulkan queda pendiente de regenerar." >&2
obra="$(mktemp -d ./obra.XXXXXX)"; trap '[ -n "$GUARDA" ] || rm -rf "$obra"' EXIT
# En GitHub se compilan varios a la vez: uno por uno no caben en el tiempo de la corrida. En una PC, de uno en uno.
juntos() { if [ -n "$GITHUB_ACTIONS" ]; then "$@" & tandas="$tandas $!"; else "$@"; fi; }
esperar() { for t in $tandas; do wait "$t"; done; tandas=""; }
hacer() { # salida programa.hlsl modelo entradas...
  salida="$1"; fuente="$2"; modelo="$3"; shift 3
  pids=""
  for f in "$@"; do "$DXC" -nologo -HV 2021 -T "$modelo" -E "$f" -O3 -Wno-conversion -Qstrip_debug -Qstrip_reflect -Fo "$obra/$fuente.$f" "$obra/$fuente" >&2 & pids="$pids $!"; done
  for pid in $pids; do wait "$pid"; done
  {
    echo "// Generado por tarjeta/gpu/generar.sh. No editar."
    echo "#define GUIAS_25_${1} 1"
    for f in "$@"; do
      [ -s "$obra/$fuente.$f" ]
      echo "static const uint8_t dx_$f[] = {"
      od -An -v -tu1 -w32 "$obra/$fuente.$f" | sed 's/  */,/g; s/^,//; s/$/,/'
      echo "};"
    done
  } > "$obra/$fuente.salida"
  mv "$obra/$fuente.salida" "$salida"
}
# El amplio también sabe calcular la derivada de los materiales. El de humo es el amplio con volúmenes. El de dibujo es el sencillo con la madera y el ladrillo nuevos. Ninguno de los tres lleva parejas.
seis() { # salida modelo entrada
  juntos hacer "$obra/a.inc" sencillo.hlsl "$2" "$3"
  juntos hacer "$obra/b.inc" completo.hlsl "$2" "$3_completo"
  juntos hacer "$obra/c.inc" rapida.hlsl "$2" "$3_rapida"
  if [ "$grupo" = pareja ]; then
    esperar
    sed 's/dx_exponer/dx_pareja_exponer/g; s/GUIAS_25_exponer/GUIAS_25_pareja_exponer/' "$obra/a.inc" "$obra/b.inc" "$obra/c.inc" >> "$1"
    return
  fi
  juntos hacer "$obra/f.inc" dibujo.hlsl "$2" "$3_dibujo"
  juntos hacer "$obra/d.inc" amplio.hlsl "$2" "$3_amplio"
  juntos hacer "$obra/e.inc" humo.hlsl "$2" "$3_humo"
  esperar
  {
    cat "$obra/a.inc"
    # Los programas ya leen la tabla azul y los interruptores del muestreo.
    [ "$1" != programas.inc ] || echo "#define FORMIR_MUESTREO_GPU 1"
    [ "$1" != programas.inc ] || echo "#define FORMIR_PAREJA_GPU 1"
    [ "$1" != programas.inc ] || echo "#define FORMIR_PESO_GPU 1"
    [ "$1" != unidad.inc ] || echo "#define FORMIR_PAREJA_DXR 1"
    [ "$1" != programas.inc ] || echo "#define FORMIR_DIBUJO_GPU 1"
    [ "$1" != unidad.inc ] || echo "#define FORMIR_PESO_DXR 1"
    [ "$1" != programas.inc ] || echo "#define FORMIR_ENTORNO_GPU 1"
    [ "$1" != unidad.inc ] || echo "#define FORMIR_ENTORNO_DXR 1"
    # `chocar` ya lee las normales juntas de `normales.inc`.
    [ "$1" != programas.inc ] || echo "#define FORMIR_NORMALES_GPU 1"
    [ "$1" != unidad.inc ] || echo "#define FORMIR_NORMALES_DXR 1"
    # `consulta.hlsl` ya suma el inicio de cada instancia: con esto `luz.inc` admite FORMIR_PIEZAS.
    [ "$1" != unidad.inc ] || echo "#define DXR_INDICE_POR_INSTANCIA 1"
    # Las lámparas ya pueden ser un panel.
    [ "$1" != programas.inc ] || echo "#define FORMIR_PANEL_GPU 1"
    [ "$1" != unidad.inc ] || echo "#define FORMIR_PANEL_DXR 1"
    # El programa amplio ya recorre el árbol de luces.
    [ "$1" != programas.inc ] || echo "#define FORMIR_REPARTO_GPU 1"
    [ "$1" != unidad.inc ] || echo "#define FORMIR_REPARTO_DXR 1"
    sed 1d "$obra/b.inc"
    sed 1d "$obra/c.inc"
    sed 1d "$obra/d.inc"
    sed 1d "$obra/e.inc"
    sed 1d "$obra/f.inc"
    echo "#define HAY_${3}_amplio 1"
    echo "#define HAY_${3}_humo 1"
  } > "$1"
}
# El de imágenes y capas va en su archivo: se regenera sin repetir los demás.
con_imagen() {
  "$PY" a_hlsl.py --sin-parejas "$obra/imagen.hlsl" rayos.inc:RAYOS modo.inc:AMPLIO vuelta.inc materia.inc materia_rapida.inc brillos.inc procesos.inc cine.inc planeta.inc cielo.inc camino.inc:12
  sed -i 's/\bvoid exponer(/void exponer_imagen(/' "$obra/imagen.hlsl"
  hacer "$obra/g.inc" imagen.hlsl cs_6_0 exponer_imagen
  "$PY" a_hlsl.py --sin-parejas "$obra/imagen.hlsl" --rayquery rayos.inc:RAYOS modo.inc:AMPLIO vuelta.inc materia.inc materia_rapida.inc brillos.inc procesos.inc cine.inc planeta.inc cielo.inc camino.inc:12
  sed -i 's/#define exponer exponer_tarjeta$/#define exponer exponer_tarjeta_imagen/' "$obra/imagen.hlsl"
  hacer "$obra/h.inc" imagen.hlsl cs_6_5 exponer_tarjeta_imagen
  { cat "$obra/g.inc"; sed 1d "$obra/h.inc"; echo "#define HAY_exponer_imagen 1"; echo "#define HAY_exponer_tarjeta_imagen 1"; echo "#define FORMIR_REPARTO_IMAGEN 1"; } > "$obra/programas-imagen.inc"
  mv "$obra/programas-imagen.inc" programas-imagen.inc
}
if [ "$1" = imagen ]; then con_imagen; exit 0; fi
# La biblioteca 6.9 exige DXC de distribución 1.9.2602.16 o posterior.
if [ "$1" = ser ]; then
  for v in 0 1 2 3 4 5 6 7; do
    "$PY" a_hlsl.py --sin-parejas "$obra/ser.hlsl" --ser rayos.inc:RAYOS vuelta.inc materia.inc camino.inc:$v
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
  con_imagen
  # El programa habitual conserva su código. Solo se carga el otro si se piden parejas.
  for grupo in normal pareja; do
    opcion=--sin-parejas
    [ "$grupo" != pareja ] || opcion=""
    "$PY" a_hlsl.py $opcion "$obra/sencillo.hlsl" rayos.inc:RAYOS vuelta.inc materia.inc camino.inc
    "$PY" a_hlsl.py $opcion "$obra/completo.hlsl" rayos.inc:RAYOS modo.inc:COMPLETO vuelta.inc materia.inc brillos.inc procesos.inc cine.inc planeta.inc cielo.inc camino.inc
    sed -i 's/\bvoid exponer(/void exponer_completo(/' "$obra/completo.hlsl"
    "$PY" a_hlsl.py $opcion "$obra/rapida.hlsl" rayos.inc:RAYOS modo.inc:COMPLETO vuelta.inc materia.inc materia_rapida.inc brillos.inc procesos.inc cine.inc planeta.inc cielo.inc camino.inc:10
    sed -i 's/\bvoid exponer(/void exponer_rapida(/' "$obra/rapida.hlsl"
    "$PY" a_hlsl.py $opcion "$obra/amplio.hlsl" rayos.inc:RAYOS modo.inc:AMPLIO vuelta.inc materia.inc materia_rapida.inc brillos.inc procesos.inc cine.inc planeta.inc cielo.inc camino.inc:10
    sed -i 's/\bvoid exponer(/void exponer_amplio(/' "$obra/amplio.hlsl"
    "$PY" a_hlsl.py $opcion "$obra/humo.hlsl" rayos.inc:RAYOS modo.inc:AMPLIO vuelta.inc materia.inc humo.inc brillos.inc procesos.inc cine.inc planeta.inc cielo.inc camino.inc:11
    sed -i 's/\bvoid exponer(/void exponer_humo(/' "$obra/humo.hlsl"
    "$PY" a_hlsl.py $opcion "$obra/dibujo.hlsl" rayos.inc:RAYOS modo.inc:DIBUJO vuelta.inc materia.inc camino.inc
    sed -i 's/\bvoid exponer(/void exponer_dibujo(/' "$obra/dibujo.hlsl"
    seis programas.inc cs_6_0 exponer
    "$PY" a_hlsl.py $opcion "$obra/sencillo.hlsl" --rayquery rayos.inc:RAYOS vuelta.inc materia.inc camino.inc
    "$PY" a_hlsl.py $opcion "$obra/completo.hlsl" --rayquery rayos.inc:RAYOS modo.inc:COMPLETO vuelta.inc materia.inc brillos.inc procesos.inc cine.inc planeta.inc cielo.inc camino.inc
    sed -i 's/#define exponer exponer_tarjeta$/#define exponer exponer_tarjeta_completo/' "$obra/completo.hlsl"
    "$PY" a_hlsl.py $opcion "$obra/rapida.hlsl" --rayquery rayos.inc:RAYOS modo.inc:COMPLETO vuelta.inc materia.inc materia_rapida.inc brillos.inc procesos.inc cine.inc planeta.inc cielo.inc camino.inc:10
    sed -i 's/#define exponer exponer_tarjeta$/#define exponer exponer_tarjeta_rapida/' "$obra/rapida.hlsl"
    "$PY" a_hlsl.py $opcion "$obra/amplio.hlsl" --rayquery rayos.inc:RAYOS modo.inc:AMPLIO vuelta.inc materia.inc materia_rapida.inc brillos.inc procesos.inc cine.inc planeta.inc cielo.inc camino.inc:10
    sed -i 's/#define exponer exponer_tarjeta$/#define exponer exponer_tarjeta_amplio/' "$obra/amplio.hlsl"
    "$PY" a_hlsl.py $opcion "$obra/humo.hlsl" --rayquery rayos.inc:RAYOS modo.inc:AMPLIO vuelta.inc materia.inc humo.inc brillos.inc procesos.inc cine.inc planeta.inc cielo.inc camino.inc:11
    sed -i 's/#define exponer exponer_tarjeta$/#define exponer exponer_tarjeta_humo/' "$obra/humo.hlsl"
    "$PY" a_hlsl.py $opcion "$obra/dibujo.hlsl" --rayquery rayos.inc:RAYOS modo.inc:DIBUJO vuelta.inc materia.inc camino.inc
    sed -i 's/#define exponer exponer_tarjeta$/#define exponer exponer_tarjeta_dibujo/' "$obra/dibujo.hlsl"
    seis unidad.inc cs_6_5 exponer_tarjeta
  done
fi
# Las variantes quedan aparte para admitir también un árbol sin regenerar.
for v in 1 2 3 4 5 6 7 8 9; do
  "$PY" a_hlsl.py --sin-parejas "$obra/v$v.hlsl" rayos.inc:RAYOS vuelta.inc materia.inc camino.inc:$v
  juntos hacer "$obra/mano$v.inc" v$v.hlsl cs_6_0 exponer
  "$PY" a_hlsl.py --sin-parejas "$obra/w$v.hlsl" --rayquery rayos.inc:RAYOS vuelta.inc materia.inc camino.inc:$v
  juntos hacer "$obra/dxr$v.inc" w$v.hlsl cs_6_5 exponer_tarjeta
  [ $((v % 2)) = 1 ] || esperar
done
esperar
for v in 1 2 3 4 5 6 7 8 9; do sed "s/dx_exponer/dx_v$v/g; s/GUIAS_25_exponer/GUIAS_25_v$v/" "$obra/mano$v.inc" "$obra/dxr$v.inc" >> "$obra/variantes.inc"; done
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
"$PY" a_hlsl.py "$obra/video.hlsl" video.inc
hacer programas-video.inc video.hlsl cs_6_0 limpiar_video
echo '#define ESPACIAL_VIDEO 1' >> programas-video.inc
"$PY" a_hlsl.py "$obra/revelar.hlsl" revelar_gpu.inc
juntos hacer programas-revelar.inc revelar.hlsl cs_6_0 revelar_imagen
"$PY" a_hlsl.py "$obra/curvas.hlsl" curvas_gpu.inc
juntos hacer programas-curvas.inc curvas.hlsl cs_6_0 tapar_curvas
esperar
[ "$1" != luz ] || exit 0
"$PY" a_hlsl.py "$obra/materia.hlsl" modo.inc:COMPLETO vuelta.inc materia.inc materia_rapida.inc ../../materiales/gpu.c:PRUEBA
hacer ../../materiales/programas-materia.inc materia.hlsl cs_6_0 comparar completo sencillo de_mapa numeros
