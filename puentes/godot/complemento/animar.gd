@tool
extends RefCounted

const LIB := "Formir"
const CLIP := "Toma"
const BASE := "_formir_claves"
const BASE_RAIZ := "_formir_raiz"
var nueva := Animation.new()
var raiz: Node


func _init(r: Node, segundos: float) -> void:
	raiz = r
	nueva.length = segundos


func pista(n: Node, tipo: int, propiedad := "") -> int:
	var i := nueva.add_track(tipo)
	nueva.track_set_path(i, NodePath(str(raiz.get_path_to(n)) + propiedad))
	nueva.track_set_interpolation_loop_wrap(i, false)
	return i


func vector(v: Array) -> Vector3:
	return Vector3(v[0], v[1], v[2])


func pieza(n: Node, claves: Array) -> void:
	var p := pista(n, Animation.TYPE_POSITION_3D)
	var g := pista(n, Animation.TYPE_ROTATION_3D)
	for k in claves:
		var q: Array = k.q
		var paso := 0.0 if k.salto else 1.0
		nueva.track_insert_key(p, k.s, vector(k.p), paso)
		nueva.track_insert_key(g, k.s, Quaternion(q[0], q[1], q[2], q[3]).normalized(), paso)


static func ajustes(a: Animation, i: int) -> Array:
	if i < 0:
		return []
	return [a.track_is_enabled(i), a.track_get_interpolation_type(i), a.track_get_interpolation_loop_wrap(i)]


static func claves(a: Animation, i: int) -> Dictionary:
	var out := {}
	if i >= 0:
		for k in a.track_get_key_count(i):
			out[snappedf(a.track_get_key_time(i, k), 0.000001)] = [a.track_get_key_value(i, k), a.track_get_key_transition(i, k)]
	return out


static func raiz_de(n: AnimationPlayer, clave: String) -> Node:
	if clave == BASE_RAIZ and n.has_meta(BASE_RAIZ):
		var rp := str(n.get_meta(BASE_RAIZ))
		if rp != "":
			var r := n.get_node_or_null(NodePath(rp))
			if r:
				return r
	return n.get_node_or_null(n.root_node)


static func ruta_desde(origen: Node, destino: Node, ruta: NodePath) -> NodePath:
	if origen == null or destino == null or origen == destino:
		return ruta
	var nombres := str(ruta.get_concatenated_names())
	if nombres == "":
		return ruta
	var objetivo := origen.get_node_or_null(NodePath(nombres))
	if objetivo == null:
		return ruta
	var sub := str(ruta.get_concatenated_subnames())
	var nueva_ruta := str(destino.get_path_to(objetivo))
	return NodePath(nueva_ruta + (":" + sub if sub != "" else ""))


## Qué cambió la persona en el reproductor desde el último envío.
static func editada(n: AnimationPlayer, obra) -> String:
	for nombre in n.get_animation_library_list():
		if nombre != LIB:
			return "biblioteca " + str(nombre)
	if not n.has_animation_library(LIB):
		return ""
	var lib := n.get_animation_library(LIB)
	for nombre in lib.get_animation_list():
		if nombre != CLIP:
			return "animación " + str(nombre)
	if not lib.has_animation(CLIP):
		return ""
	var act := lib.get_animation(CLIP)
	var base := n.get_meta(BASE) as Animation if n.has_meta(BASE) else null
	if not base or act.loop_mode != base.loop_mode or not is_equal_approx(act.length, base.length) or act.get_track_count() != base.get_track_count():
		return "animación " + CLIP
	var raiz_base := raiz_de(n, BASE_RAIZ)
	var raiz_act := n.get_node_or_null(n.root_node)
	for i in base.get_track_count():
		var ruta_base := base.track_get_path(i)
		var ruta_act := ruta_desde(raiz_base, raiz_act, ruta_base)
		var tipo := base.track_get_type(i)
		var j := act.find_track(ruta_act, tipo)
		if j < 0 and ruta_act != ruta_base:
			j = act.find_track(ruta_base, tipo)
		var antes := claves(base, i)
		var ahora := claves(act, j)
		if j < 0 or antes.size() != ahora.size() or ajustes(base, i) != ajustes(act, j):
			return "animación " + CLIP
		for s in antes:
			if not ahora.has(s) or not obra.igual(antes[s][0], ahora[s][0]) or not is_equal_approx(antes[s][1], ahora[s][1]):
				return "animación " + CLIP
	return ""


## Aplica sobre la nueva las adiciones, borrados y cambios locales.
func mezclar(act: Animation, base: Animation, lote, raiz_base: Node = null) -> bool:
	var tocada := false
	if not is_equal_approx(act.length, base.length):
		nueva.length = act.length
		tocada = true
	if act.loop_mode != base.loop_mode:
		nueva.loop_mode = act.loop_mode
		tocada = true
	var emparejadas := {}
	for i in base.get_track_count():
		var ruta_base := base.track_get_path(i)
		var ruta := ruta_desde(raiz_base, raiz, ruta_base)
		var tipo := base.track_get_type(i)
		var j := act.find_track(ruta, tipo)
		if j < 0 and ruta != ruta_base:
			j = act.find_track(ruta_base, tipo)
		var h := nueva.find_track(ruta, tipo)
		if j == -1:
			if h >= 0:
				nueva.remove_track(h)
			tocada = true
			continue
		emparejadas[j] = true
		var antes := claves(base, i)
		var ahora := claves(act, j)
		if h >= 0 and ajustes(base, i) != ajustes(act, j):
			nueva.track_set_enabled(h, act.track_is_enabled(j))
			nueva.track_set_interpolation_type(h, act.track_get_interpolation_type(j))
			nueva.track_set_interpolation_loop_wrap(h, act.track_get_interpolation_loop_wrap(j))
			tocada = true
		var tiempos := antes.duplicate()
		tiempos.merge(ahora)
		for s in tiempos:
			if antes.has(s) and ahora.has(s) and lote.obra.igual(antes[s][0], ahora[s][0]) and is_equal_approx(antes[s][1], ahora[s][1]):
				continue
			tocada = true
			lote.avisos.append("%s conserva clave editada en %s s" % [ruta, s])
			if h == -1:
				act.copy_track(j, nueva)
				nueva.track_set_path(nueva.get_track_count() - 1, ruta)
				break
			var k := nueva.track_find_key(h, s, Animation.FIND_MODE_APPROX)
			if k >= 0:
				nueva.track_remove_key(h, k)
			if ahora.has(s):
				nueva.track_insert_key(h, s, ahora[s][0], ahora[s][1])
	for j in act.get_track_count():
		if emparejadas.has(j):
			continue
		var ruta := act.track_get_path(j)
		var tipo := act.track_get_type(j)
		var h := nueva.find_track(ruta, tipo)
		if h >= 0:
			nueva.remove_track(h)
			lote.avisos.append("%s conserva su pista en vez de la nueva" % ruta)
		act.copy_track(j, nueva)
		tocada = true
	return tocada


func biblioteca(n: AnimationPlayer, lib: AnimationLibrary) -> void:
	if n.has_animation_library(LIB):
		n.remove_animation_library(LIB)
	if lib:
		n.add_animation_library(LIB, lib)


func aplicar(n: AnimationPlayer, lote) -> void:
	var vieja := n.get_animation_library(LIB) if n.has_animation_library(LIB) else null
	var original := nueva.duplicate() as Animation
	var lib := AnimationLibrary.new()
	if vieja:
		for nombre in vieja.get_animation_list():
			if nombre != CLIP:
				lib.add_animation(nombre, vieja.get_animation(nombre))
	if n.has_meta(BASE) and not lote.forzar:
		if not vieja or not vieja.has_animation(CLIP):
			lote.avisos.append("Se conserva la eliminación de la toma")
			return
		if mezclar(vieja.get_animation(CLIP), n.get_meta(BASE), lote, raiz_de(n, BASE_RAIZ)):
			lote.avisos.append("Se conservan cambios de animación")
	lib.add_animation(CLIP, nueva)
	lote.obra.paso([self, "biblioteca", [n, lib]], [self, "biblioteca", [n, vieja]])
	lote.obra.recordar(n, BASE, original)
	lote.obra.recordar(n, BASE_RAIZ, str(n.get_path_to(raiz)))


func camara(lote, claves: Array) -> void:
	var c: Dictionary = claves[0]
	var datos := {"position": vector(c.p), "quaternion": Basis.looking_at(vector(c.frente), vector(c.arriba)).get_rotation_quaternion(),
		"fov": c.abertura, "keep_aspect": Camera3D.KEEP_HEIGHT}
	var n: Node = lote.poner("camara", "CamaraFormir", "Camera3D", datos)
	if not n:
		return
	var p := pista(n, Animation.TYPE_POSITION_3D)
	var g := pista(n, Animation.TYPE_ROTATION_3D)
	var f := pista(n, Animation.TYPE_VALUE, ":fov")
	for k in claves:
		var paso := 0.0 if k.salto else 1.0
		nueva.track_insert_key(p, k.s, vector(k.p), paso)
		nueva.track_insert_key(g, k.s, Basis.looking_at(vector(k.frente), vector(k.arriba)).get_rotation_quaternion(), paso)
		nueva.track_insert_key(f, k.s, k.abertura, paso)


func luces(lote, lista: Array) -> void:
	for i in lista.size():
		var l: Dictionary = lista[i]
		var tipo := "DirectionalLight3D" if l.sol else ("SpotLight3D" if l.cono > 0 else "OmniLight3D")
		var datos := {"position": vector(l.lugar), "light_color": Color.hex((int(l.color) << 8) | 255), "light_energy": l.fuerza}
		if l.sol or l.cono > 0:
			var d := vector(l.frente)
			datos.quaternion = Basis.looking_at(d, Vector3.UP if absf(d.y) < 0.999 else Vector3.RIGHT).get_rotation_quaternion()
		if l.sol:
			datos.light_angular_distance = l.tamano
		else:
			datos.light_size = l.tamano
		if l.cono > 0:
			datos.spot_angle = l.cono
		var nombre := tipo + "_" + str(i + 1)
		var n: Node = lote.poner("luz/" + nombre, nombre, tipo, datos)
		if n and not l.claves.is_empty():
			var energia := pista(n, Animation.TYPE_VALUE, ":light_energy")
			for k in l.claves:
				nueva.track_insert_key(energia, k.s, k.fuerza, 0.0 if k.salto else 1.0)
