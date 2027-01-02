@tool
extends RefCounted
## Una marca por origen y por objeto. Solo se reemplazan propiedades que siguen como se dejaron.

var obra
var fuente: String
var forzar: bool
var avisos: PackedStringArray
var anteriores := {}
var presentes := {}
var falla := ""
var completo := false


func _init(o, desde: String, gana: bool, dicho: PackedStringArray) -> void:
	obra = o
	fuente = desde
	forzar = gana
	avisos = dicho
	for n in obra.raiz().find_children("*", "", true, true):
		if n.owner == obra.raiz() and n.get_meta(obra.ORIGEN, "") == fuente:
			var id: String = n.get_meta("_formir_id", "")
			if anteriores.has(id):
				falla = "marca duplicada: " + id
			anteriores[id] = n


func firma(v: Variant) -> Variant:
	if typeof(v) == TYPE_OBJECT and v == null:
		return ""
	if v is Resource:
		# Lo que va dentro de otro archivo cambia de ruta cuando Godot guarda la escena: ahí cuenta lo que contiene.
		if v.resource_path != "" and not v.resource_path.contains("::"):
			return v.resource_path
		return dibujo(v) if v is Mesh else v.get_class()
	return v


func dibujo(m: Mesh) -> String:
	var partes := []
	for i in m.get_surface_count():
		partes.append(hash(m.surface_get_arrays(i)))
		var tinta := m.surface_get_material(i) as BaseMaterial3D
		if tinta:
			partes.append("%s %.3f %.3f" % [tinta.albedo_color.to_html(), tinta.metallic, tinta.roughness])
	return "%s %s" % [m.get_class(), partes]


func materiales(n: MeshInstance3D) -> Array:
	var out := []
	for i in n.get_surface_override_material_count():
		out.append(n.get_surface_override_material(i))
	return out


func con_material(n: MeshInstance3D) -> bool:
	return n.material_override != null or n.material_overlay != null or materiales(n).any(func(m): return m != null)


func malla(n: MeshInstance3D, nueva: Mesh, viejos: Array) -> void:
	n.mesh = nueva
	for i in n.get_surface_override_material_count():
		n.set_surface_override_material(i, viejos[i] if i < viejos.size() else null)


func cambiar_malla(n: MeshInstance3D, nueva: Mesh) -> bool:
	var viejos := materiales(n)
	if con_material(n) and not forzar:
		avisos.append("%s conserva sus materiales" % n.name)
		for i in range(nueva.get_surface_count(), viejos.size()):
			if viejos[i] != null:
				avisos.append("%s conserva la malla porque desaparece la superficie %d" % [n.name, i])
				return false
	if forzar:
		for k in ["material_override", "material_overlay"]:
			obra.paso([n, "set", [k, null]], [n, "set", [k, n.get(k)]])
	obra.paso([self, "malla", [n, nueva, [] if forzar else viejos]], [self, "malla", [n, n.mesh, viejos]])
	return true


func cambiado(n: Node, antes: Dictionary) -> String:
	if n is MeshInstance3D and con_material(n):
		return "materiales"
	var extra: String = obra.extras(n)
	if extra != "":
		return extra
	if n.get_parent() != obra.raiz():
		return "padre"
	if n is AnimationPlayer:
		var tocada: String = preload("animar.gd").editada(n, obra)
		if tocada != "":
			return tocada
	for k in antes:
		if not obra.igual(firma(n.get(k)), antes[k]):
			return k
	return ""


func poner(id: String, nombre: String, tipo: String, datos: Dictionary) -> Node:
	if falla != "":
		return null
	if presentes.has(id):
		falla = "se repite " + id
		return null
	var n: Node = anteriores.get(id)
	if n == null:
		n = ClassDB.instantiate(tipo)
		n.name = nombre.validate_node_name()
		n.set_meta(obra.ORIGEN, fuente)
		n.set_meta("_formir_id", id)
		if n is MeshInstance3D:
			n.set_meta(obra.MARCA, nombre)
		falla = obra.colgar(obra.raiz(), n)
		if falla != "":
			return null
	elif n.get_class() != tipo:
		falla = "%s cambió de tipo" % nombre
		return null
	presentes[id] = n
	var antes: Dictionary = n.get_meta(obra.ULTIMO, {}).duplicate()
	if antes.is_empty():
		antes.name = n.name
		for p in n.get_property_list():
			if p.usage & PROPERTY_USAGE_STORAGE and not str(p.name).begins_with("metadata/") and p.name != "transform":
				var valor: Variant = n.get(p.name)
				if typeof(valor) not in [TYPE_ARRAY, TYPE_DICTIONARY]:
					antes[str(p.name)] = firma(valor)
		# Godot los guarda juntos en «transform».
		if n is Node3D:
			antes.scale = n.scale
			antes.quaternion = n.quaternion
	else:
		var extra: String = obra.extras(n)
		if extra != "":
			avisos.append("%s conserva %s" % [n.name, extra])
		if n.name != antes.name:
			avisos.append("%s conserva su nombre %s" % [nombre, n.name])
	for k in datos:
		var actual: Variant = n.get(k)
		if not forzar and antes.has(k) and not obra.igual(firma(actual), antes[k]):
			avisos.append("%s conserva %s editado" % [n.name, k])
			continue
		if k == "mesh":
			if not cambiar_malla(n, datos[k]):
				continue
		else:
			obra.paso([n, "set", [k, datos[k]]], [n, "set", [k, actual]])
		antes[k] = firma(n.get(k))
	obra.recordar(n, obra.ULTIMO, antes)
	return n


func terminar() -> String:
	if falla != "":
		return falla
	for id in anteriores:
		if presentes.has(id):
			continue
		var n: Node = anteriores[id]
		var motivo := cambiado(n, n.get_meta(obra.ULTIMO, {}))
		if not forzar and motivo != "":
			avisos.append("%s ya no viene, se conserva por %s" % [n.name, motivo])
		else:
			obra.descolgar(n)
			avisos.append("Quitado " + str(n.name))
	avisos.append("Actualizados %d nodos" % presentes.size())
	return ""


func lista_huesos(n: Skeleton3D) -> Array:
	var out := []
	for i in n.get_bone_count():
		out.append([n.get_bone_name(i), n.get_bone_parent(i), n.get_bone_rest(i)])
	return out


func lista_poses(n: Skeleton3D) -> Array:
	var out := []
	for i in n.get_bone_count():
		out.append(n.get_bone_pose(i))
	return out


func huesos(n: Skeleton3D, lista: Array, poses := []) -> void:
	n.clear_bones()
	for h in lista:
		n.add_bone(h[0])
	for i in lista.size():
		n.set_bone_parent(i, lista[i][1])
		n.set_bone_rest(i, lista[i][2])
	n.reset_bone_poses()
	for i in mini(poses.size(), n.get_bone_count()):
		n.set_bone_pose(i, poses[i])


## El esqueleto que dobla a esa malla, copiado a la escena una sola vez.
func esqueleto(m: MeshInstance3D, destinos: Dictionary) -> Skeleton3D:
	var s := m.get_node_or_null(m.skeleton) as Skeleton3D
	if not s:
		return null
	if not destinos.has(s):
		var nombre := "Esqueleto%d" % destinos.size()
		var n := poner("esqueleto/" + nombre, nombre, "Skeleton3D", {}) as Skeleton3D
		if not n:
			return null
		var lista := lista_huesos(s)
		if lista_huesos(n) != lista:
			obra.paso([self, "huesos", [n, lista]], [self, "huesos", [n, lista_huesos(n), lista_poses(n)]])
		destinos[s] = n
	return destinos[s]


## Pasa a la toma lo que mueve juntas y formas grabadas, con la ruta de sus nodos nuevos.
func doblar(modelo: Node, a, destinos: Dictionary) -> void:
	for r in modelo.find_children("*", "AnimationPlayer", true, false):
		for nombre in r.get_animation_list():
			var de: Animation = r.get_animation(nombre)
			for i in de.get_track_count():
				var ruta := de.track_get_path(i)
				var n: Node = r.get_node(r.root_node).get_node_or_null(NodePath(ruta.get_concatenated_names()))
				if not destinos.has(n):
					continue
				de.copy_track(i, a.nueva)
				var k: int = a.nueva.get_track_count() - 1
				a.nueva.track_set_path(k, NodePath("%s:%s" % [a.raiz.get_path_to(destinos[n]), ruta.get_concatenated_subnames()]))
				a.nueva.track_set_interpolation_loop_wrap(k, false)


func recibir(modelo: Node, datos: Dictionary) -> String:
	var piezas := {}
	var pistas := {}
	var destinos := {}
	var mallas := {}
	var toma: Variant = datos.get("toma")
	if toma is Dictionary:
		for p in toma.piezas:
			pistas[p.nombre] = p.claves
	for i in datos.nombres.size():
		var nombre: String = datos.nombres[i]
		var m := modelo.find_child("Formir%d" % i, true, false) as MeshInstance3D
		if not m or not m.mesh:
			return "falta la malla de " + nombre
		var posicion := m.position
		var q := Quaternion.IDENTITY
		if pistas.has(nombre):
			var k: Dictionary = pistas[nombre][0]
			posicion = Vector3(k.p[0], k.p[1], k.p[2])
			q = Quaternion(k.q[0], k.q[1], k.q[2], k.q[3]).normalized()
		var puesto := {"mesh": m.mesh, "position": posicion, "quaternion": q}
		var hueso: Skeleton3D = esqueleto(m, destinos) if m.skin else null
		if falla != "":
			return falla
		var previo := anteriores.get(datos.ids[i]) as MeshInstance3D
		if hueso:
			puesto.skin = m.skin
			puesto.skeleton = NodePath("../" + str(hueso.name))
		elif previo and previo.skin:
			puesto.skin = null
			puesto.skeleton = NodePath("..")
		var nodo := poner(datos.ids[i], nombre, "MeshInstance3D", puesto)
		if not nodo:
			return falla
		mallas[m] = nodo
		piezas[nombre] = nodo
	if toma is Dictionary:
		var reproductor := poner("animacion", "AnimacionFormir", "AnimationPlayer", {}) as AnimationPlayer
		if not reproductor:
			return falla
		var raiz_anim: Node = reproductor.get_node_or_null(reproductor.root_node)
		if raiz_anim == null:
			raiz_anim = obra.raiz()
		var a := preload("animar.gd").new(raiz_anim, toma.segundos)
		for nombre in pistas:
			a.pieza(piezas[nombre], pistas[nombre])
		destinos.merge(mallas)
		doblar(modelo, a, destinos)
		a.camara(self, toma.camara)
		a.luces(self, toma.luces)
		a.aplicar(reproductor, self)
	var resultado := terminar()
	completo = resultado == ""
	return resultado
