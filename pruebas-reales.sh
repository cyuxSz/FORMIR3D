#!/bin/sh
# Pruebas de punta a punta con el programa ya compilado.
# Uso: ./pruebas-reales.sh RUTA_FORMIR [CARPETA_GLB]
set -u
AQUI="$(cd "$(dirname "$0")" && pwd)"
AYUDA="$AQUI/pruebas-reales"
if [ $# -lt 1 ]; then
  echo "Uso: $0 formir [carpeta-glb]" >&2
  exit 2
fi
FORMIR="$1"
GLBS="${2-}"
if [ -n "$GLBS" ] && [ -d "$GLBS" ]; then
  GLBS="$(cd "$GLBS" && pwd)"
fi
if [ ! -x "$FORMIR" ]; then
  echo "MAL arranque no está el programa $FORMIR" >&2
  exit 2
fi
FORMIR="$(cd "$(dirname "$FORMIR")" && pwd)/$(basename "$FORMIR")"
DIR="$(dirname "$FORMIR")"
PY=python3
"$PY" -c "" 2>/dev/null || PY=python
"$PY" -c "" 2>/dev/null || { echo "MAL arranque falta python" >&2; exit 2; }

halla() {
  nom="$1"
  exe="$2"
  if [ -x "$DIR/$exe" ]; then echo "$DIR/$exe"; return; fi
  if [ -x "$DIR/modulos/$nom/$exe" ]; then echo "$DIR/modulos/$nom/$exe"; return; fi
  echo ""
}
PANTALLA="$(halla pantalla formir-pantalla)"
SPRITES="$(halla sprites formir-sprites)"
SONIDO="$(halla sonido formir-sonido)"

RAIZ="$(mktemp -d "${TMPDIR:-/tmp}/formir-reales.XXXXXX")"
trap 'rm -rf "$RAIZ"' EXIT
TOPE=300
INICIO="$("$PY" -c "import time; print(time.time())")"

ahora() { "$PY" -c "import time; print(time.time())"; }
pasaron() { "$PY" -c "import time; print(time.time() - $INICIO)"; }

# Corre formir y deja la salida en $1. El código queda en $?.
correr() {
  dest="$1"
  shift
  "$FORMIR" "$@" >"$dest" 2>"$dest.err"
  c=$?
  if [ $c -ne 0 ]; then cat "$dest.err" >>"$dest"; fi
  return $c
}

pantalla() {
  dest="$1"
  shift
  if [ -n "$PANTALLA" ]; then
    "$PANTALLA" "$@" >"$dest" 2>"$dest.err"
  else
    "$FORMIR" pantalla "$@" >"$dest" 2>"$dest.err"
  fi
  c=$?
  if [ $c -ne 0 ]; then cat "$dest.err" >>"$dest"; fi
  return $c
}

sprites() {
  dest="$1"
  shift
  if [ -n "$SPRITES" ]; then
    "$SPRITES" "$@" >"$dest" 2>"$dest.err"
  else
    "$FORMIR" sprites "$@" >"$dest" 2>"$dest.err"
  fi
  c=$?
  if [ $c -ne 0 ]; then cat "$dest.err" >>"$dest"; fi
  return $c
}

sonido() {
  dest="$1"
  shift
  if [ -n "$SONIDO" ]; then
    "$SONIDO" "$@" >"$dest" 2>"$dest.err"
  else
    "$FORMIR" sonido "$@" >"$dest" 2>"$dest.err"
  fi
  c=$?
  if [ $c -ne 0 ]; then cat "$dest.err" >>"$dest"; fi
  return $c
}

bien() { echo "BIEN $1 $2" >"$RAIZ/$1.res"; }
mal() { echo "MAL $1 $2" >"$RAIZ/$1.res"; }
omitido() { echo "OMITIDO $1 $2" >"$RAIZ/$1.res"; }

pieza_toma() {
  d="$1"
  p="$d/p.formir"
  correr "$d/hacer.txt" hacer "$p" \
    "pieza Caja" "poner Caja caja nombre=base ancho=40 fondo=30 alto=12" \
    "nueva va 1" "camara va 0 desde=80,-120,60 hacia=0,0,6" \
    "ambiente va exterior" || return 1
}

caso_mcp() {
  d="$RAIZ/mcp"
  mkdir -p "$d"
  cd "$d" || { mal mcp "sin carpeta"; return; }
  t0="$(ahora)"
  correr "$d/base.txt" hacer "$d/p.formir" "pieza Base" "poner Base caja nombre=cuerpo ancho=20 fondo=20 alto=8" || { mal mcp "no se creó el proyecto"; return; }
  cp "$d/p.formir" "$d/antes.formir"
  if ! "$PY" "$AYUDA/mcp.py" mcp "$FORMIR" "$d/p.formir" >"$d/mcp.txt" 2>"$d/mcp.err"; then
    mal mcp "$(tr '\n' ' ' <"$d/mcp.err" | cut -c1-120)"
    return
  fi
  correr "$d/ver.txt" ver "$d/p.formir" || { mal mcp "no se pudo ver tras deshacer"; return; }
  if ! grep -q "20.00 × 20.00 × 8.00" "$d/ver.txt"; then
    mal mcp "deshacer no regresó el proyecto"
    return
  fi
  if grep -q "Caja" "$d/ver.txt"; then
    mal mcp "el proyecto no volvió atrás"
    return
  fi
  t1="$(ahora)"
  bien mcp "$("$PY" -c "print('%.2f' % ($t1 - $t0))")"
}

caso_arreglar() {
  d="$RAIZ/arreglar"
  mkdir -p "$d"
  cd "$d" || { mal arreglar "sin carpeta"; return; }
  t0="$(ahora)"
  pieza_toma "$d" || { mal arreglar "no se armó la toma"; return; }
  correr "$d/amb.txt" hacer "$d/p.formir" "ambiente va espacio" || { mal arreglar "no se puso el ambiente"; return; }
  "$PY" "$AYUDA/revisar.py" entorno "$d/p.formir" va || { mal arreglar "no se preparó el entorno"; return; }
  pantalla "$d/antes.txt" "$d/p.formir" --toma va "$d/antes" --cuadro 0 --tamano 64x36 --muestras 2 || { mal arreglar "no filmó antes"; return; }
  correr "$d/arr.txt" hacer "$d/p.formir" arreglar || { mal arreglar "arreglar falló"; return; }
  if grep -q "nada que arreglar" "$d/arr.txt"; then
    mal arreglar "arreglar no aplicó nada"
    return
  fi
  pantalla "$d/desp.txt" "$d/p.formir" --toma va "$d/despues" --cuadro 0 --tamano 64x36 --muestras 2 || { mal arreglar "no filmó después"; return; }
  if ! cmp -s "$d/antes/cuadro-0000.png" "$d/despues/cuadro-0000.png"; then
    mal arreglar "la imagen cambió"
    return
  fi
  t1="$(ahora)"
  bien arreglar "$("$PY" -c "print('%.2f' % ($t1 - $t0))")"
}

caso_mano() {
  d="$RAIZ/mano"
  mkdir -p "$d"
  cd "$d" || { mal mano "sin carpeta"; return; }
  t0="$(ahora)"
  correr "$d/hacer.txt" hacer "$d/p.formir" "pieza Caja" "poner Caja caja nombre=base ancho=40 fondo=30 alto=10" || { mal mano "no se creó la pieza"; return; }
  id="$("$PY" -c "import json,sys; p=json.load(open(sys.argv[1],encoding='utf-8')); print('#%d'%p['piezas'][0]['pasos'][0]['id'])" "$d/p.formir")"
  "$PY" "$AYUDA/revisar.py" mano "$d/p.formir" "$id" || { mal mano "no se marcó a mano"; return; }
  cp "$d/p.formir" "$d/antes.formir"
  if correr "$d/pisa.txt" hacer "$d/p.formir" "medir Caja/base ancho=80"; then
    mal mano "la orden no se rechazó"
    return
  fi
  if ! grep -q "a mano\|Caja" "$d/pisa.txt"; then
    mal mano "el rechazo no dice qué era"
    return
  fi
  if ! cmp -s "$d/antes.formir" "$d/p.formir"; then
    mal mano "el archivo cambió"
    return
  fi
  t1="$(ahora)"
  bien mano "$("$PY" -c "print('%.2f' % ($t1 - $t0))")"
}

caso_abierto() {
  d="$RAIZ/abierto"
  mkdir -p "$d"
  cd "$d" || { mal abierto "sin carpeta"; return; }
  t0="$(ahora)"
  pieza_toma "$d" || { mal abierto "no se armó la toma"; return; }
  if [ -n "$PANTALLA" ]; then
    mcp_ok=0
    "$PY" "$AYUDA/mcp.py" abierto "$PANTALLA" "$d/p.formir" uno.png dos.png 2 >"$d/tiempos.txt" 2>"$d/mcp.err" || mcp_ok=1
  else
    mcp_ok=0
    "$PY" "$AYUDA/mcp.py" abierto-modulo "$FORMIR" "$d/p.formir" uno.png dos.png 2 >"$d/tiempos.txt" 2>"$d/mcp.err" || mcp_ok=1
  fi
  if [ "$mcp_ok" -ne 0 ]; then
    mal abierto "$(tr '\n' ' ' <"$d/mcp.err" | cut -c1-120)"
    return
  fi
  pantalla "$d/sola.txt" "$d/p.formir" --toma va "$d/sola" --cuadro 0 --tamano 64x36 --muestras 2 || { mal abierto "no filmó aparte"; return; }
  if ! cmp -s "$d/dos.png" "$d/sola/cuadro-0000.png"; then
    mal abierto "la segunda no coincide con pedirla aparte"
    return
  fi
  t1="$(ahora)"
  # tiempos.txt trae lo que tardó cada imagen del proceso abierto.
  bien abierto "$("$PY" -c "print('%.2f' % ($t1 - $t0))")"
}

caso_biblioteca() {
  d="$RAIZ/biblioteca"
  mkdir -p "$d"
  cd "$d" || { mal biblioteca "sin carpeta"; return; }
  t0="$(ahora)"
  correr "$d/a.txt" hacer "$d/a.formir" "pieza Placa" "poner Placa caja nombre=base ancho=60 fondo=40 alto=5" \
    "origen Placa licencia=CC0 autor=Ana fuente=taller" || { mal biblioteca "no se armó el origen"; return; }
  correr "$d/g.txt" hacer "$d/a.formir" "biblioteca guardar Placa nombre=mia para='una placa' medidas=base.ancho" || { mal biblioteca "no se guardó"; return; }
  correr "$d/b.txt" hacer "$d/b.formir" "pieza Mesa" "poner Mesa caja nombre=tapa ancho=80 fondo=50 alto=4" || { mal biblioteca "no se armó el otro proyecto"; return; }
  correr "$d/p.txt" hacer "$d/b.formir" "biblioteca poner mia ancho=70" || { mal biblioteca "no se puso la pieza"; return; }
  correr "$d/ver.txt" ver "$d/b.formir" || { mal biblioteca "no se ve el otro proyecto"; return; }
  if ! grep -q "70.00" "$d/ver.txt"; then
    mal biblioteca "la pieza no quedó con la medida pedida"
    return
  fi
  o="$("$PY" "$AYUDA/revisar.py" origen "$d/b.formir" 2>"$d/o.err")" || { mal biblioteca "el origen no viajó"; return; }
  case "$o" in
    CC0\|Ana\|taller) ;;
    *) mal biblioteca "el origen cambió: $o"; return ;;
  esac
  t1="$(ahora)"
  bien biblioteca "$("$PY" -c "print('%.2f' % ($t1 - $t0))")"
}

caso_estilo() {
  d="$RAIZ/estilo"
  mkdir -p "$d"
  cd "$d" || { mal estilo "sin carpeta"; return; }
  t0="$(ahora)"
  correr "$d/a.txt" hacer "$d/a.formir" "pieza Caja" "poner Caja caja nombre=base ancho=30 fondo=20 alto=8" \
    "estilo crear Bloques intencion='Un faro de juguete' forma.triangulos=2000 forma.rasgo=2 normales=planas" \
    "estilo guardar" || { mal estilo "no se creó o guardó"; return; }
  correr "$d/ua.txt" hacer "$d/a.formir" "estilo usar Bloques" || { mal estilo "no se usó en el primero"; return; }
  correr "$d/b.txt" hacer "$d/b.formir" "pieza Taco" "poner Taco caja nombre=cuerpo ancho=10 fondo=10 alto=10" || { mal estilo "no se armó el otro"; return; }
  if [ ! -f "$d/estilos/bloques.json" ]; then
    mal estilo "no quedó estilos/bloques.json"
    return
  fi
  correr "$d/ub.txt" hacer "$d/b.formir" "estilo usar bloques" || { mal estilo "no se reutilizó"; return; }
  correr "$d/vb.txt" ver "$d/b.formir" estilo || { mal estilo "el segundo no tiene estilo"; return; }
  if ! grep -q "Bloques\|juguete\|2000" "$d/vb.txt"; then
    mal estilo "el estilo no llegó al otro proyecto"
    return
  fi
  t1="$(ahora)"
  bien estilo "$("$PY" -c "print('%.2f' % ($t1 - $t0))")"
}

caso_boceto() {
  d="$RAIZ/boceto"
  mkdir -p "$d"
  cd "$d" || { mal boceto "sin carpeta"; return; }
  t0="$(ahora)"
  correr "$d/h.txt" hacer "$d/p.formir" \
    "pieza Disco" "poner Disco boceto nombre=base plano=xy hacer=estirar alto=3" \
    "boceto Disco/base punto 0,0" "boceto Disco/base circulo 1 12" \
    "regla Disco/base radio trazo1 12" || { mal boceto "no se armó el boceto"; return; }
  correr "$d/v1.txt" ver "$d/p.formir" Disco || { mal boceto "no se midió"; return; }
  correr "$d/m.txt" hacer "$d/p.formir" "medir Disco/base regla1=20" || { mal boceto "no cambió la regla"; return; }
  correr "$d/v2.txt" ver "$d/p.formir" Disco || { mal boceto "no se midió después"; return; }
  if ! grep -q "24.00 × 24.00" "$d/v1.txt"; then
    mal boceto "la medida inicial no es 24 mm"
    return
  fi
  if ! grep -q "40.00 × 40.00" "$d/v2.txt"; then
    mal boceto "la medida no cambió con la regla"
    return
  fi
  t1="$(ahora)"
  bien boceto "$("$PY" -c "print('%.2f' % ($t1 - $t0))")"
}

caso_malla() {
  d="$RAIZ/malla"
  mkdir -p "$d"
  cd "$d" || { mal malla "sin carpeta"; return; }
  t0="$(ahora)"
  correr "$d/h.txt" hacer "$d/p.formir" \
    "pieza Cuerpo" "poner Cuerpo caja nombre=a ancho=20 fondo=20 alto=10" \
    "poner Cuerpo caja nombre=b ancho=12 fondo=12 alto=16 modo=unir" \
    "pieza Pata" "poner Pata cilindro nombre=eje diametro=6 alto=16" \
    "colocar Pata circulo=4 radio=40" \
    "pieza Asa" "poner Asa barrido nombre=asa guia=0,0,0;40,0,30;0,0,60 seccion=circulo,6" \
    || { mal malla "no se unió, colocó o barrió"; return; }
  correr "$d/e.txt" "$d/p.formir" "$d/p.stl" || { mal malla "no exportó STL"; return; }
  correr "$d/r.txt" "$d/p.formir" --revisar || { mal malla "la revisión falló"; return; }
  if grep -q "superficie abierta" "$d/r.txt"; then
    mal malla "la malla no cierra"
    return
  fi
  if ! grep -q "cerrada" "$d/r.txt"; then
    mal malla "no dice si cierra"
    return
  fi
  t1="$(ahora)"
  bien malla "$("$PY" -c "print('%.2f' % ($t1 - $t0))")"
}

caso_sprites() {
  d="$RAIZ/sprites"
  mkdir -p "$d"
  cd "$d" || { mal sprites "sin carpeta"; return; }
  t0="$(ahora)"
  correr "$d/h.txt" hacer "$d/p.formir" "pieza Caja" "poner Caja caja nombre=base ancho=30 fondo=20 alto=12" \
    "material Caja color=#3e7cb1" || { mal sprites "no se armó la pieza"; return; }
  sprites "$d/s.txt" "$d/p.formir" "$d/hoja.png" --tamano 32x32 --sobre 1 --muestras 1 --direcciones 1 \
    --paleta auto:8 --contorno fuera --contorno-color "#141820" --sin-relieve \
    || { mal sprites "no salió la hoja"; return; }
  if [ ! -f "$d/hoja.png" ] || [ ! -f "$d/hoja.json" ]; then
    mal sprites "faltan PNG o JSON"
    return
  fi
  "$PY" "$AYUDA/revisar.py" sprites "$d/hoja.png" "$d/hoja.json" || { mal sprites "la hoja no lleva contorno o paleta"; return; }
  t1="$(ahora)"
  bien sprites "$("$PY" -c "print('%.2f' % ($t1 - $t0))")"
}

caso_exr() {
  d="$RAIZ/exr"
  mkdir -p "$d"
  cd "$d" || { mal exr "sin carpeta"; return; }
  t0="$(ahora)"
  pieza_toma "$d" || { mal exr "no se armó la toma"; return; }
  pantalla "$d/f.txt" "$d/p.formir" --toma va "$d/cuadros" --cuadro 0 --tamano 64x36 --muestras 2 --exr || { mal exr "no filmó"; return; }
  if [ ! -f "$d/cuadros/cuadro-0000.exr" ]; then
    mal exr "no se escribió el EXR"
    return
  fi
  "$PY" "$AYUDA/revisar.py" exr "$d/cuadros/cuadro-0000.exr" 64 36 || { mal exr "cabecera incorrecta"; return; }
  t1="$(ahora)"
  bien exr "$("$PY" -c "print('%.2f' % ($t1 - $t0))")"
}

caso_calidad() {
  d="$RAIZ/calidad"
  mkdir -p "$d"
  cd "$d" || { mal calidad "sin carpeta"; return; }
  t0="$(ahora)"
  pieza_toma "$d" || { mal calidad "no se armó la toma"; return; }
  correr "$d/b.txt" hacer "$d/p.formir" "efecto va calidad borrador" || { mal calidad "no puso borrador"; return; }
  n="$("$PY" "$AYUDA/revisar.py" muestras "$d/p.formir" va 2>"$d/nb.err")" || { mal calidad "no informa muestras de borrador"; return; }
  if [ "$n" != 64 ]; then
    mal calidad "borrador informa $n"
    return
  fi
  pantalla "$d/fb.txt" "$d/p.formir" --toma va "$d/borrador" --cuadro 0 --tamano 64x36 --calidad borrador || { mal calidad "no filmó el borrador"; return; }
  correr "$d/f.txt" hacer "$d/p.formir" "efecto va calidad final" || { mal calidad "no puso final"; return; }
  n="$("$PY" "$AYUDA/revisar.py" muestras "$d/p.formir" va 2>"$d/nf.err")" || { mal calidad "no informa muestras de final"; return; }
  if [ "$n" != 512 ]; then
    mal calidad "final informa $n"
    return
  fi
  pantalla "$d/ff.txt" "$d/p.formir" --toma va "$d/final" --cuadro 0 --tamano 64x36 --calidad final || { mal calidad "no filmó el final"; return; }
  t1="$(ahora)"
  bien calidad "$("$PY" -c "print('%.2f' % ($t1 - $t0))")"
}

caso_montaje() {
  d="$RAIZ/montaje"
  mkdir -p "$d"
  cd "$d" || { mal montaje "sin carpeta"; return; }
  t0="$(ahora)"
  correr "$d/h.txt" hacer "$d/p.formir" \
    "pieza Caja" "poner Caja caja nombre=base ancho=40 fondo=30 alto=10" \
    "nueva una 0.5" "camara una 0 desde=80,-120,60 hacia=0,0,5" "ambiente una exterior" \
    "nueva dos 0.5" "camara dos 0 desde=-90,-80,50 hacia=0,0,5" "ambiente dos exterior" \
    || { mal montaje "no se armaron las tomas"; return; }
  correr "$d/c.txt" corto "$d/v.corto" "corto ancho=64 alto=36 cps=4" \
    "plano p.formir una dura=0.5s" "plano p.formir dos dura=0.5s" \
    || { mal montaje "no se armó el corto"; return; }
  pantalla "$d/todo.txt" "$d/v.corto" "$d/corrido" --tamano 64x36 --muestras 1 || { mal montaje "no filmó de corrido"; return; }
  pantalla "$d/mitad.txt" "$d/v.corto" "$d/corte" --tamano 64x36 --muestras 1 --hasta 1 || { mal montaje "no cortó a la mitad"; return; }
  pantalla "$d/sigue.txt" "$d/v.corto" "$d/corte" --tamano 64x36 --muestras 1 || { mal montaje "no continuó"; return; }
  "$PY" "$AYUDA/revisar.py" cuadros "$d/corrido" "$d/corte" || { mal montaje "el corte no iguala lo corrido"; return; }
  t1="$(ahora)"
  bien montaje "$("$PY" -c "print('%.2f' % ($t1 - $t0))")"
}

caso_textos() {
  d="$RAIZ/textos"
  mkdir -p "$d"
  cd "$d" || { mal textos "sin carpeta"; return; }
  t0="$(ahora)"
  pieza_toma "$d" || { mal textos "no se armó la toma"; return; }
  correr "$d/c0.txt" corto "$d/sin.corto" "corto ancho=64 alto=36 cps=4" "plano p.formir va dura=0.25s" || { mal textos "no se armó el corto"; return; }
  cp "$d/sin.corto" "$d/con.corto"
  correr "$d/c1.txt" corto "$d/con.corto" "texto va 'HOLA' x=0.15 y=0.75 alto=0.2 color=#ffffff aparece=nada" || { mal textos "no puso el texto"; return; }
  pantalla "$d/f0.txt" "$d/sin.corto" "$d/sin" --tamano 64x36 --muestras 1 || { mal textos "no filmó sin texto"; return; }
  pantalla "$d/f1.txt" "$d/con.corto" "$d/con" --tamano 64x36 --muestras 1 || { mal textos "no filmó con texto"; return; }
  "$PY" "$AYUDA/revisar.py" textos "$d/sin/cuadro-0000.png" "$d/con/cuadro-0000.png" || { mal textos "el texto cambió fuera de su sitio"; return; }
  t1="$(ahora)"
  bien textos "$("$PY" -c "print('%.2f' % ($t1 - $t0))")"
}

caso_sonido() {
  d="$RAIZ/sonido"
  mkdir -p "$d"
  cd "$d" || { mal sonido "sin carpeta"; return; }
  t0="$(ahora)"
  sonido "$d/g.txt" hacer "golpe acero 45x8x6 madera 1200x600x30 choca=2" "$d/golpe.wav" || { mal sonido "no salió el golpe"; return; }
  "$PY" "$AYUDA/revisar.py" wav "$d/golpe.wav" || { mal sonido "el golpe no vale"; return; }
  printf '%s\n' "musica tempo=60 dura=2 sala=0 semilla=5" "voz v de=sinte-lluvia" "toca v notas=la3:2 fuerza=70" >"$d/lluvia.musica"
  sonido "$d/clima.txt" hacer "musica lluvia.musica" "$d/clima.wav" || { mal sonido "no salió la lluvia"; return; }
  "$PY" "$AYUDA/revisar.py" wav "$d/clima.wav" 2 || { mal sonido "la lluvia no vale"; return; }
  printf '%s\n' "musica tempo=60 dura=1 sala=0 semilla=3" "voz a de=sinte-bateria florece=si" "toca a notas=gong:8 fuerza=64" >"$d/gong.musica"
  sonido "$d/go.txt" hacer "musica gong.musica" "$d/gong.wav" || { mal sonido "no salió el gong"; return; }
  "$PY" "$AYUDA/revisar.py" wav "$d/gong.wav" 1 || { mal sonido "el gong no vale"; return; }
  sonido "$d/ab.txt" abrir "choque" "$d/choque.capas" || { mal sonido "no abrió las capas"; return; }
  # Las capas usan grabaciones que no van con el programa: sin ellas debe decir cuál falta.
  if ! sonido "$d/ar.txt" hacer "armado choque.capas" "$d/capas.wav"; then
    grep -q "no hay banco de grabaciones" "$d/ar.txt" "$d/ar.txt.err" || { mal sonido "no armó las capas"; return; }
    sonido "$d/ar.txt" hacer "choque con=codigo" "$d/capas.wav" || { mal sonido "no salió el choque por código"; return; }
  fi
  "$PY" "$AYUDA/revisar.py" wav "$d/capas.wav" || { mal sonido "las capas no valen"; return; }
  t1="$(ahora)"
  bien sonido "$("$PY" -c "print('%.2f' % ($t1 - $t0))")"
}

caso_glb() {
  d="$RAIZ/glb"
  mkdir -p "$d"
  cd "$d" || { mal glb "sin carpeta"; return; }
  t0="$(ahora)"
  if [ -z "$GLBS" ]; then
    omitido glb "sin carpeta"
    return
  fi
  if [ ! -d "$GLBS" ]; then
    mal glb "falta la carpeta de GLB"
    return
  fi
  n=0
  for f in "$GLBS"/*.glb "$GLBS"/*.GLB; do
    [ -f "$f" ] || continue
    n=$((n + 1))
    nom="m$n"
    cp "$f" "$d/$nom.glb"
    antes="$("$PY" "$AYUDA/revisar.py" glb "$d/$nom.glb" 2>"$d/ga.err")" || { mal glb "$(basename "$f"): no se leen triángulos"; return; }
    if ! correr "$d/i$n.txt" hacer "$d/$nom.formir" "escultura importar Pieza archivo=$nom.glb mide=real licencia=CC0"; then
      mal glb "$(basename "$f"): no se importó"
      return
    fi
    if ! grep -q "quitados" "$d/i$n.txt"; then
      mal glb "$(basename "$f"): no dice trozos quitados"
      return
    fi
    correr "$d/e$n.txt" "$d/$nom.formir" "$d/$nom.stl" || { mal glb "$(basename "$f"): no exportó"; return; }
    despues="$("$PY" "$AYUDA/revisar.py" stl "$d/$nom.stl" 2>"$d/gs.err")" || { mal glb "$(basename "$f"): STL ilegible"; return; }
    if [ "$despues" -lt 1 ] || [ "$antes" -lt 1 ]; then
      mal glb "$(basename "$f"): triángulos $antes -> $despues"
      return
    fi
    correr "$d/r$n.txt" "$d/$nom.formir" --revisar || { mal glb "$(basename "$f"): revisión"; return; }
    if grep -q "superficie abierta" "$d/r$n.txt" || ! grep -q "cerrada" "$d/r$n.txt"; then
      mal glb "$(basename "$f"): la malla no cierra"
      return
    fi
  done
  if [ "$n" -eq 0 ]; then
    mal glb "la carpeta no tiene .glb"
    return
  fi
  t1="$(ahora)"
  bien glb "$("$PY" -c "print('%.2f' % ($t1 - $t0))")"
}

hijos_de() {
  local padre="$1" st linea pid resto
  if [ -d /proc ]; then
    for st in /proc/[0-9]*/stat; do
      [ -r "$st" ] || continue
      linea="$(cat "$st" 2>/dev/null)" || continue
      pid="${linea%% *}"
      resto="${linea#*)}"
      set -- $resto
      [ "$2" = "$padre" ] && echo "$pid"
    done
  fi
  ps 2>/dev/null | awk -v p="$padre" 'NR > 1 && $2 == p { print $1 }'
}

matar_arbol() {
  local raiz="$1" h
  for h in $(hijos_de "$raiz"); do
    matar_arbol "$h"
  done
  kill "$raiz" 2>/dev/null || true
}

lanzar() {
  nombre="$1"
  (
    "caso_$nombre"
  ) &
  hijo=$!
  (
    while kill -0 "$hijo" 2>/dev/null; do
      if [ "$("$PY" -c "print(1 if $(pasaron) > $TOPE else 0)")" = 1 ]; then
        matar_arbol "$hijo"
        mal "$nombre" "se pasó de cinco minutos"
        break
      fi
      sleep 1
    done
  ) &
}

# Como máximo 4 a la vez. Un caso que falla no detiene a los demás.
vivos=0
for nombre in mcp arreglar mano abierto biblioteca estilo boceto malla sprites exr calidad montaje textos sonido glb; do
  while [ "$vivos" -ge 4 ]; do
    wait
    vivos=0
    # wait sin lista espera a todos; se relanza el recuento al terminar el lote.
    break
  done
  lanzar "$nombre"
  vivos=$((vivos + 1))
  if [ "$vivos" -ge 4 ]; then
    wait
    vivos=0
  fi
done
wait

bien_n=0
mal_n=0
omit_n=0
for nombre in mcp arreglar mano abierto biblioteca estilo boceto malla sprites exr calidad montaje textos sonido glb; do
  if [ -f "$RAIZ/$nombre.res" ]; then
    cat "$RAIZ/$nombre.res"
    case "$(cat "$RAIZ/$nombre.res")" in
      BIEN*) bien_n=$((bien_n + 1)) ;;
      OMITIDO*) omit_n=$((omit_n + 1)) ;;
      *) mal_n=$((mal_n + 1)) ;;
    esac
  else
    echo "MAL $nombre no terminó"
    mal_n=$((mal_n + 1))
  fi
done
echo "total $bien_n bien, $mal_n mal, $omit_n omitido"
if [ "$mal_n" -gt 0 ]; then exit 1; fi
