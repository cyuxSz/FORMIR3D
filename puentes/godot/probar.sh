#!/usr/bin/env bash
# Prueba el puente con un Godot de verdad y una pantalla que nadie ve. Uso: probar.sh godot formir caja.glb otra.glb
set -eu
GODOT="$1"; FORMIR="$(realpath "$2")"; CAJA="$(realpath "$3")"; OTRA="$(realpath "$4")"
T="$(mktemp -d)"; J="$T/mi juego"; mkdir -p "$J"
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
# La orden debe fallar y decir esto.
no() { local dice="$1"; shift; if puente "$@" > "$T/no.txt" 2>&1; then echo "No falló: $*"; exit 1; fi; grep -qF "$dice" "$T/no.txt" || { echo "Esperaba «$dice» y dijo:"; cat "$T/no.txt"; exit 1; }; }
tiene() { puente ver > "$T/ver.txt"; grep -qF -- "$1" "$T/ver.txt" || { echo "Falta «$1» en:"; cat "$T/ver.txt"; exit 1; }; }
falta() { puente ver > "$T/ver.txt"; if grep -qF -- "$1" "$T/ver.txt"; then echo "Sobra «$1» en:"; cat "$T/ver.txt"; exit 1; fi; }

"$FORMIR" puente-godot conectar "$J"
grep -q "MIT License" "$J/addons/formir/LICENSE"
no "no está abierto" ver
xvfb-run -a -s "-screen 0 1600x900x24" "$GODOT" --editor --path "$J" --rendering-driver opengl3 > "$T/godot.txt" 2>&1 &
cerrar() { r=$?; if [ $r != 0 ]; then echo "--- Godot dijo:"; tail -60 "$T/godot.txt"; fi; pkill -f -- "--path $J" || true; exit $r; }
trap cerrar EXIT
S="$J/.godot/formir/sesion.json"
for _ in $(seq 120); do [ -s "$S" ] && break; sleep 1; done
test "$(stat -c %a "$S")" = 600
for _ in $(seq 60); do puente ver > "$T/ver.txt" 2>&1 || true; grep -q "no hay una escena" "$T/ver.txt" && break; sleep 1; done

echo "== Solo local y con clave"
P="$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["puerto"])' "$S")"
ss -ltnH "sport = :$P" | grep -q "127.0.0.1:$P"
python3 - "$P" "$S" <<'PY'
import json, socket, sys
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

echo "== Por MCP"
python3 - "$(dirname "$FORMIR")/modulos/puente-godot/formir-puente" "$J" <<'PY'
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

echo "== El complemento no se quejó"
grep "res://addons/formir" "$T/godot.txt" && { echo "El complemento falló"; exit 1; } || true
echo Bien
