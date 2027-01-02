#!/usr/bin/env bash
# Prueba el puente con un Godot de verdad y una pantalla que nadie ve. Uso: probar.sh godot formir caja.glb otra.glb
set -euo pipefail
export PYTHONUTF8=1
PY="$(command -v python || command -v python3)"
DIR="$(cd "$(dirname "$0")" && pwd)"
EXE=""; if command -v cygpath >/dev/null; then EXE=.exe; fi
GODOT="$1"; FORMIR="$(realpath "$2$EXE")"; CAJA="$(realpath "$3")"; OTRA="$(realpath "$4")"
T="$(mktemp -d)"; J="$T/mi juego cañón"; mkdir -p "$J"
cat > "$J/project.godot" <<'P'
config_version=5
[application]
config/name="Prueba"
[editor_plugins]
enabled=PackedStringArray("res://addons/formir/plugin.cfg")
[rendering]
renderer/rendering_method="gl_compatibility"
P
cat > "$J/falla.gd" <<'P'
extends Node3D
func _ready() -> void:
	push_warning("aviso a propósito")
	var nada: Node = null
	nada.queue_free()
P
puente() { "$FORMIR" puente-godot "$J" "$@"; }
tope() { "$PY" -c 'import subprocess,sys
try:
    r = subprocess.run(sys.argv[1:], timeout=120)
except subprocess.TimeoutExpired:
    sys.exit(124)
sys.exit(r.returncode)' "$@"; }
# La orden debe fallar y decir esto.
no() { local dice="$1"; shift; if puente "$@" > "$T/no.txt" 2>&1; then echo "No falló: $*"; exit 1; fi; grep -qF "$dice" "$T/no.txt" || { echo "Esperaba «$dice» y dijo:"; cat "$T/no.txt"; exit 1; }; }
tiene() { puente ver > "$T/ver.txt"; grep -qF -- "$1" "$T/ver.txt" || { echo "Falta «$1» en:"; cat "$T/ver.txt"; exit 1; }; }
falta() { puente ver > "$T/ver.txt"; if grep -qF -- "$1" "$T/ver.txt"; then echo "Sobra «$1» en:"; cat "$T/ver.txt"; exit 1; fi; }

# Lo que Godot dijo del complemento. Sin pantalla no puede hacer la miniatura al guardar, y ese error es de Godot.
quejas() { awk '/^[A-Z ]*(ERROR|WARNING):/ {suyo=0} /servers\/rendering\/dummy/ {suyo=1} /res:\/\/addons\/formir/ && !suyo {print; n=1} END {exit !n}' "$T/godot.txt"; }

"$FORMIR" puente-godot conectar "$J"
grep -q "MIT License" "$J/addons/formir/LICENSE"
no "no está abierto" ver
S="$J/.godot/formir/sesion.json"
EDITOR=""
parar() {
  if [ -n "$EDITOR" ]; then
    touch "$T/salir"
    wait "$EDITOR" || true
    EDITOR=""
  fi
}
cerrar() { r=$?; parar; if [ $r != 0 ]; then echo "--- Godot dijo:"; tail -60 "$T/godot.txt"; fi; exit "$r"; }
trap cerrar EXIT
iniciar() {
  rm -f "$T/salir"
  # El proceso padre conserva el identificador nativo, también desde Git Bash.
  "$PY" - "$T/salir" "$GODOT" --editor --path "$J" "$@" >> "$T/godot.txt" 2>&1 <<'PY' &
import pathlib, subprocess, sys, time
with subprocess.Popen(sys.argv[2:]) as proceso:
    fin = time.monotonic() + 240
    while proceso.poll() is None and not pathlib.Path(sys.argv[1]).exists() and time.monotonic() < fin:
        time.sleep(0.1)
    if proceso.poll() is None:
        proceso.terminate()
        try: proceso.wait(timeout=5)
        except subprocess.TimeoutExpired: proceso.kill()
PY
  EDITOR=$!
  for _ in {1..150}; do
    if [ -s "$S" ] && { [ ! -f "$T/anterior" ] || ! cmp -s "$T/anterior" "$S"; }; then
      if puente ver > "$T/ver.txt" 2>&1 || grep -q "no hay una escena" "$T/ver.txt"; then return 0; fi
    fi
    kill -0 "$EDITOR" 2>/dev/null || break
    sleep 0.2
  done
  return 1
}
cp "$DIR/giro.formir" "$T/día uno.formir"
ORIGEN="$T/día uno.formir"
if [ -n "$EXE" ]; then
  ORIGEN="$(cygpath -w "$ORIGEN")"
  CAJA="$(cygpath -w "$CAJA")"
  OTRA="$(cygpath -w "$OTRA")"
fi
puente "avisar '$ORIGEN' toma=Vuelta" > "$T/avisos"
grep -q "máximo muestreado" "$T/avisos"
iniciar --headless

echo "== Solo local y con clave"
P="$("$PY" -c 'import json,sys; print(json.load(open(sys.argv[1]))["puerto"])' "$S")"

"$PY" - "$P" "$S" <<'PY'
import json, socket, sys, os, stat
if os.name != "nt":
    assert stat.S_IMODE(os.stat(sys.argv[2]).st_mode) == 0o600
    assert stat.S_IMODE(os.stat(os.path.dirname(sys.argv[2])).st_mode) == 0o700
# El puerto debe estar libre en las demás interfaces.
for host in set(socket.gethostbyname_ex(socket.gethostname())[2]) - {"127.0.0.1"}:
    with socket.socket() as sock:
        sock.settimeout(1)
        assert sock.connect_ex((host, int(sys.argv[1]))) != 0
def di(datos):
    s = socket.create_connection(("127.0.0.1", int(sys.argv[1])), 5); s.settimeout(15); s.sendall(datos)
    todo = b""
    while (x := s.recv(4096)): todo += x
    return todo.decode()
orden = [{"que": "nueva", "nombre": "robada.tscn", "dato": "", "valores": []}]
for clave in ("", "0" * 64):
    r = json.loads(di(json.dumps({"puente": 1, "clave": clave, "ordenes": orden}).encode() + b"\n"))
    assert not r["bien"] and "clave" in r["texto"], r
assert not json.loads(di(b"POST / HTTP/1.1\r\n\r\n"))["bien"]
assert di(b"sin terminar") == ""
clave = json.load(open(sys.argv[2]))["clave"]
for mala in ("ver", {"que": "ver"}, {"que": "poner", "nombre": "X", "dato": "luz", "valores": [1]}):
    for _ in range(2):
        r = json.loads(di(json.dumps({"puente": 1, "clave": clave, "ordenes": [mala]}).encode() + b"\n"))
        assert not r["bien"] and "otra versión" in r["texto"], r
PY
test ! -e "$J/robada.tscn"

echo "== Armar"
puente "nueva cuarto.tscn" "pieza Caja '$CAJA' posicion=0,0.02,0" "poner Sol sol giro=-50,30,0 shadow_enabled=si" "poner Piso malla mesh=PlaneMesh mesh:size=0.3,0.3" guardar
tiene "Caja pieza 0,0.02,0"; tiene "Sol DirectionalLight3D"
grep -q "Caja-.*\.glb" "$J/cuarto.tscn"; grep -q "PlaneMesh" "$J/cuarto.tscn"; grep -q "shadow_enabled = true" "$J/cuarto.tscn"
cp "$J/cuarto.tscn" "$T/antes.tscn"

echo "== Todo o nada"
no "No entró ninguno" "poner Extra luz" "cambiar Caja posicion=9,9,9" "cambiar Nadie visible=no"
falta Extra; tiene "Caja pieza 0,0.02,0"
no "no sirve para position" "cambiar Caja posicion=arriba"
no "se cambia completo: position=" "poner Extra luz" "cambiar Caja position:x=3"; falta Extra
no "no tiene una propiedad" "cambiar Caja nada=1"
no "ya hay un" "poner Sol sol"
no "no conozco el tipo" "poner X Inventado"
no "ya existe" "nueva cuarto.tscn"
no "no hay nada que rehacer" rehacer
puente guardar; cmp "$T/antes.tscn" "$J/cuarto.tscn"

echo "== Actualizar una pieza, quitar y deshacer"
puente "pieza Caja '$OTRA'" "quitar Piso" "cambiar Sol light_energy=2.5" guardar
tiene "Caja pieza 0,0.02,0"; falta Piso
if cmp -s "$T/antes.tscn" "$J/cuarto.tscn"; then exit 1; fi; cp "$J/cuarto.tscn" "$T/despues.tscn"
puente deshacer guardar; tiene Piso; cmp "$T/antes.tscn" "$J/cuarto.tscn"
puente rehacer guardar; falta Piso; cmp "$T/despues.tscn" "$J/cuarto.tscn"
puente deshacer guardar; cmp "$T/antes.tscn" "$J/cuarto.tscn"

echo "== Por MCP"
"$PY" - "$(dirname "$FORMIR")/modulos/puente-godot/formir-puente$EXE" "$J" <<'PY'
import json, subprocess, sys
p = subprocess.Popen([sys.argv[1], sys.argv[2], "--mcp"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="utf-8")
def pide(id, que, datos):
    p.stdin.write(json.dumps({"jsonrpc": "2.0", "id": id, "method": que, "params": datos}) + "\n"); p.stdin.flush()
    return json.loads(p.stdout.readline())
pide(1, "initialize", {"protocolVersion": "2025-11-25", "capabilities": {}, "clientInfo": {"name": "prueba", "version": "1"}})
p.stdin.write('{"jsonrpc":"2.0","method":"notifications/initialized"}\n'); p.stdin.flush()
lista = pide(2, "tools/list", {})["result"]["tools"]
print("Lo que carga una IA:", len(json.dumps(lista, ensure_ascii=False)), "caracteres")
assert [t["name"] for t in lista] == ["ordenes"]
r = pide(3, "tools/call", {"name": "ordenes", "arguments": {"ordenes": ["ver Caja"]}})["result"]
assert not r.get("isError") and "Caja pieza" in r["content"][0]["text"], r
r = pide(4, "tools/call", {"name": "ordenes", "arguments": {"ordenes": ["volar"]}})["result"]
assert r["isError"] and "no conozco" in r["content"][0]["text"], r
p.stdin.close(); assert p.wait(10) == 0
PY

echo "== Proyecto, actualización y persistencia"
LLEVAR="llevar '$ORIGEN' toma=Vuelta"
puente "nueva giro.tscn" "$LLEVAR" guardar
puente "cambiar Pala posicion=9,8,7" "poner Choque choque en=Pala" guardar
puente "$LLEVAR" guardar > "$T/conflicto"
grep -q "conserva position" "$T/conflicto"
tiene "Pala pieza 9,8,7"; tiene "Choque CollisionShape3D"
puente "$LLEVAR forzar=si" guardar
tiene "Pala pieza 0.121,0,0"
puente deshacer guardar; tiene "Pala pieza 9,8,7"
puente rehacer guardar; tiene "Pala pieza 0.121,0,0"
cp "$S" "$T/anterior"; parar
tope "$GODOT" --headless --path "$J" --script "$DIR/comprobar.gd" > "$T/medida"
cat "$T/medida"; grep -q "Escena comprobada" "$T/medida"
iniciar --headless
puente "abrir giro.tscn" "$LLEVAR" guardar > "$T/dicho"
# Guardar y reabrir no es editar la malla.
if grep -q "mesh editado" "$T/dicho"; then cat "$T/dicho"; exit 1; fi
tiene "Choque CollisionShape3D"
no "ya hay un «Pala»" "pieza Pala '$CAJA'"

echo "== Lo que editó la persona no se pierde"
# Cambia el proyecto: «movida» le da claves a Base y otro giro inicial a Pala; «sin» quita Base.
proyecto() {
  "$PY" - "$DIR/giro.formir" "$ORIGEN" "$1" <<'PY'
import json, sys
p = json.load(open(sys.argv[1], encoding="utf-8"))
piezas = p["modulos"][1]["datos"]["tomas"][0]["piezas"]
piezas["Pala"][0]["gira"] = 270
if sys.argv[3] == "movida": piezas["Base"] = [{"segundo": 0}, {"segundo": 2, "mueve": [0, 0, 50]}]
else: p["piezas"] = [x for x in p["piezas"] if x["nombre"] != "Base"]
json.dump(p, open(sys.argv[2], "w", encoding="utf-8"), ensure_ascii=False)
PY
}
editar() { cp "$S" "$T/anterior"; parar; tope "$GODOT" --headless --path "$J" --script "$DIR/editar.gd" "$@" > "$T/edicion" 2>&1 || { cat "$T/edicion"; exit 1; }; grep -q "Edición en su lugar" "$T/edicion" || { cat "$T/edicion"; exit 1; }; iniciar --headless; }
puente "cambiar Base escala=2,2,2" guardar
editar
proyecto movida
puente "abrir giro.tscn" "$LLEVAR" guardar > "$T/dicho"
grep -q "Base conserva su pista" "$T/dicho" || { cat "$T/dicho"; exit 1; }
editar -- revisar
proyecto sin
puente "abrir giro.tscn" "$LLEVAR" guardar > "$T/dicho"
grep -q "Base ya no viene, se conserva por scale" "$T/dicho" || { cat "$T/dicho"; exit 1; }
# Al reabrir, el mismo giro puede volver con el signo cambiado.
if grep -q "conserva quaternion" "$T/dicho"; then cat "$T/dicho"; exit 1; fi
puente "llevar '$ORIGEN'" guardar > "$T/dicho"
grep -q "AnimacionFormir ya no viene, se conserva por animación" "$T/dicho" || { cat "$T/dicho"; exit 1; }
tiene "AnimacionFormir AnimationPlayer"; falta CamaraFormir

echo "== La ventana siempre recibe respuesta"
cp -r "$(dirname "$FORMIR")/modulos/puente-godot" "$T/roto"; rm "$T/roto/puente.json"
if "$T/roto/formir-puente$EXE" "$J" --ventana "$ORIGEN" Vuelta "$T/respuesta"; then exit 1; fi
test -s "$T/respuesta"
cp "$S" "$T/anterior"; parar

echo "== El complemento no se quejó"
quejas && { echo "El complemento falló"; exit 1; } || true
driver=opengl3
if [ -n "$EXE" ]; then driver=opengl3_angle; fi
if ! iniciar --rendering-driver "$driver"; then
  if [ -n "$EXE" ] && ! quejas > /dev/null; then
    tail -30 "$T/godot.txt"
    echo "::warning::Sin pantalla ANGLE en Windows. Captura y juego NO comprobados."
    exit 0
  fi
  exit 1
fi
puente "abrir cuarto.tscn"
echo "== Captura, juego y errores"
puente "captura captura-godot-escena.png"
puente "poner Ojo camara posicion=0.12,0.14,0.17 giro=-34,35,0" guardar jugar > "$T/jugar.txt"; cat "$T/jugar.txt"; grep -q "Sin errores" "$T/jugar.txt"
no "ya está corriendo" jugar
puente "captura captura-godot-juego.png" detener
no "no está corriendo" detener
cat > "$J/mala.tscn" <<'P'
[gd_scene load_steps=2 format=3]
[ext_resource type="Script" path="res://falla.gd" id="1"]
[node name="Mala" type="Node3D"]
script = ExtResource("1")
P
no "en pausa por un error" "jugar mala.tscn"; cat "$T/no.txt"
grep -q "Aviso: aviso a propósito (res://falla.gd:3)" "$T/no.txt"; grep -q "Error: .*falla.gd:5" "$T/no.txt"
puente errores | grep -q "falla.gd:5"
no "en pausa" "captura no.png"
puente detener

parar
quejas && { echo "El complemento falló"; exit 1; } || true
echo Bien
