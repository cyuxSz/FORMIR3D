@tool
extends RefCounted
## Cambia la escena abierta. Cada grupo de cambios entra completo o no entra, y es un solo paso de «deshacer».

const CAMBIOS := ["llevar", "pieza", "poner", "cambiar", "quitar"]
const CARPETA := "res://formir"
const PIEZA_MAX := 256 << 20
const IMPORTAR_MS := 150000
const ULTIMO := "_formir_ultimo"
const ORIGEN := "_formir_origen"
const MARCA := "formir_pieza"
const TIPOS := {
	"nodo": "Node3D", "camara": "Camera3D", "sol": "DirectionalLight3D", "luz": "OmniLight3D", "foco": "SpotLight3D",
	"cuerpo": "RigidBody3D", "fijo": "StaticBody3D", "choque": "CollisionShape3D", "malla": "MeshInstance3D", "texto": "Label3D",
}
const PROPIEDADES := {"posicion": "position", "giro": "rotation_degrees", "escala": "scale"}
## Godot no las guarda porque salen de otra, pero sí se pueden poner.
const DERIVADAS := ["rotation_degrees", "global_position", "global_rotation_degrees"]

var historial: EditorUndoRedoManager
var hechos := []
var deshechos := []
var cuenta := 0
## Título y versión del historial al terminar el último paso nuestro.
var marca := ["", 0]
## Lo aplicado del grupo en curso: cada paso es [objeto, método, datos] para hacerlo y para deshacerlo.
var pasos := []
## Sigue en sí si un error cortó el grupo.
var a_medias := false


func _init(h: EditorUndoRedoManager) -> void:
	historial = h


func raiz() -> Node:
	return EditorInterface.get_edited_scene_root()


# --- Piezas ---

## Copia el .glb al proyecto y espera a que Godot lo importe. Cada versión lleva su huella en el nombre: así «deshacer» regresa a la
## anterior sin volver a importar.
func traer(o: Dictionary) -> String:
	if o.nombre.validate_node_name() != o.nombre or o.nombre.validate_filename() != o.nombre:
		return "«%s» no sirve de nombre" % o.nombre
	var f := FileAccess.open(o.dato, FileAccess.READ)
	if f == null:
		return "no se pudo leer %s" % o.dato
	if f.get_length() > PIEZA_MAX:
		return "%s es demasiado grande" % o.dato
	var datos := f.get_buffer(f.get_length())
	f.close()
	if datos.size() < 20 or datos.slice(0, 4).get_string_from_ascii() != "glTF":
		return "%s no es un .glb" % o.dato
	if o.que == "llevar":
		var fin := 20 + datos.decode_u32(12)
		if fin > datos.size():
			return "GLB incompleto"
		var doc: Variant = JSON.parse_string(datos.slice(20, fin).get_string_from_utf8())
		if not doc is Dictionary or not doc.get("extras") is Dictionary or not doc.extras.get("formir") is Dictionary:
			return "falta el proyecto en el GLB"
		o.proyecto = doc.extras.formir
	var suma := HashingContext.new()
	suma.start(HashingContext.HASH_SHA256)
	suma.update(datos)
	var destino := "%s/%s-%s.glb" % [CARPETA, "Proyecto" if o.que == "llevar" else o.nombre, suma.finish().hex_encode().left(12)]
	o.escena = destino
	if ResourceLoader.exists(destino):
		return ""
	DirAccess.make_dir_recursive_absolute(CARPETA)
	var g := FileAccess.open(destino, FileAccess.WRITE)
	if g == null or not g.store_buffer(datos):
		return "no se pudo escribir %s, revisa permisos o si está en uso" % destino
	g.close()
	var archivos := EditorInterface.get_resource_filesystem()
	var arbol := Engine.get_main_loop() as SceneTree
	var limite := Time.get_ticks_msec() + IMPORTAR_MS
	while archivos.is_scanning() and Time.get_ticks_msec() < limite:
		await arbol.process_frame
	archivos.scan()
	await arbol.process_frame
	while Time.get_ticks_msec() < limite:
		if not archivos.is_scanning() and ResourceLoader.exists(destino) and load(destino) is PackedScene:
			return ""
		await arbol.process_frame
	DirAccess.remove_absolute(destino)
	return "Godot no pudo importar %s" % o.dato


# --- Cambios ---

func cambiar(grupo: Array, dicho: PackedStringArray) -> String:
	if raiz() == null:
		return "no hay una escena abierta"
	pasos = []
	a_medias = true
	var nuevo := PackedStringArray()
	for o in grupo:
		var falla := uno(o, nuevo)
		if falla != "":
			revertir()
			return falla
	var titulo: String = nuevo[0] if nuevo.size() == 1 else "%d cambios" % nuevo.size()
	anotar({"pasos": pasos, "raiz": raiz(), "titulo": titulo})
	hechos.append({"pasos": pasos, "raiz": raiz(), "titulo": titulo})
	if hechos.size() > 50:
		hechos.pop_front()
	deshechos.clear()
	pasos = []
	a_medias = false
	dicho.append_array(nuevo)
	return ""


func revertir() -> void:
	for i in range(pasos.size() - 1, -1, -1):
		dar(pasos[i].deshacer)
		if pasos[i].hacer[1] == "_colgar":
			pasos[i].nodo.queue_free()
	pasos = []
	a_medias = false


func uno(o: Dictionary, nuevo: PackedStringArray) -> String:
	var valores := {}
	for v in o.valores:
		valores[v.nombre] = v.valor
	var padre := raiz()
	if valores.has("en"):
		if o.que == "cambiar":
			return "«en» solo sirve al crear"
		padre = hallar(valores.en)
		if padre == null:
			return "no hay un solo nodo «%s»" % valores.en
		valores.erase("en")
	match o.que:
		"llevar":
			var lote := preload("actualizar.gd").new(self, o.nombre, valores.get("forzar", "no") == "si", nuevo)
			var escena := (load(o.escena) as PackedScene).instantiate()
			var resultado: String = lote.recibir(escena, o.proyecto)
			escena.free()
			if resultado == "" and not lote.completo:
				return "no se completó la actualización"
			return resultado
		"pieza":
			return pieza(o, padre, valores, nuevo)
		"poner":
			return poner(o, padre, valores, nuevo)
	var nodo := hallar(o.nombre)
	if nodo == null:
		return "no hay un solo nodo «%s»" % o.nombre
	if o.que == "quitar":
		if nodo == raiz():
			return "no se puede quitar la raíz"
		descolgar(nodo)
		nuevo.append("Quitado " + o.nombre)
		return ""
	nuevo.append("Cambiado " + o.nombre)
	return propiedades(nodo, valores)


func recordar(n: Node, clave: String, valor: Variant) -> void:
	var antes := [n, "set_meta", [clave, n.get_meta(clave)]] if n.has_meta(clave) else [n, "remove_meta", [clave]]
	paso([n, "set_meta", [clave, valor]], antes)


func igual(a: Variant, b: Variant) -> bool:
	if typeof(a) != typeof(b):
		return false
	match typeof(a):
		TYPE_FLOAT:
			return is_equal_approx(a, b)
		TYPE_VECTOR3, TYPE_COLOR, TYPE_BASIS:
			return a.is_equal_approx(b)
		TYPE_QUATERNION:
			# Con el signo cambiado es el mismo giro, y Godot lo cambia al guardar.
			return a.is_equal_approx(b) or a.is_equal_approx(-b)
	return a == b


func extras(n: Node) -> String:
	if n.get_script():
		return "script"
	for grupo in n.get_groups():
		if not str(grupo).begins_with("_"):
			return "grupo " + str(grupo)
	for c in n.get_incoming_connections():
		if c.flags & Object.CONNECT_PERSIST:
			return "señal"
	for s in n.get_signal_list():
		for c in n.get_signal_connection_list(s.name):
			if c.flags & Object.CONNECT_PERSIST:
				return "señal " + str(s.name)
	if n.get_children().any(func(h): return h.owner == raiz()):
		return "hijos"
	return ""


func pieza(o: Dictionary, padre: Node, valores: Dictionary, nuevo: PackedStringArray) -> String:
	var forzar: bool = valores.get("forzar", "no") == "si"
	valores.erase("forzar")
	var modelo: Node = (load(o.escena) as PackedScene).instantiate(PackedScene.GEN_EDIT_STATE_INSTANCE)
	modelo.name = "Modelo"
	var base := buscar_pieza(raiz(), o.nombre)
	if base == null:
		base = Node3D.new()
		base.name = o.nombre
		base.set_meta(MARCA, o.nombre)
		var falla := colgar(padre, base)
		if falla != "":
			modelo.free()
			return falla
		nuevo.append("Puesta " + o.nombre)
	else:
		var viejo := base.get_node_or_null("Modelo")
		if viejo:
			var propio := extras(viejo)
			if viejo.scene_file_path == "" or (viejo is Node3D and not viejo.transform.is_equal_approx(Transform3D.IDENTITY)):
				propio = "modelo editado"
			if not forzar and (propio != "" or raiz().is_editable_instance(viejo)):
				modelo.free()
				nuevo.append("%s conserva Modelo editable o con cambios" % base.name)
				return propiedades(base, valores, nuevo, true, forzar)
			descolgar(viejo)
		nuevo.append("Actualizada " + o.nombre)
	var falla := colgar(base, modelo)
	if falla != "":
		return falla
	return propiedades(base, valores, nuevo, true, forzar)


## Las que puso «llevar» no cuentan: ya traen su malla.
func buscar_pieza(nodo: Node, nombre: String) -> Node:
	if nodo.get_meta(MARCA, "") == nombre and not nodo.has_meta(ORIGEN):
		return nodo
	for h in nodo.get_children():
		if h.owner == raiz():
			var x := buscar_pieza(h, nombre)
			if x:
				return x
	return null


func poner(o: Dictionary, padre: Node, valores: Dictionary, nuevo: PackedStringArray) -> String:
	var tipo: String = TIPOS.get(o.dato, o.dato)
	var nodo: Node
	if tipo.begins_with("res://"):
		var escena := load(tipo) as PackedScene if ResourceLoader.exists(tipo) else null
		if escena == null:
			return "no hay una escena %s" % tipo
		if tipo == raiz().scene_file_path:
			return "una escena no puede ir dentro de sí misma"
		nodo = escena.instantiate(PackedScene.GEN_EDIT_STATE_INSTANCE)
	elif ClassDB.is_parent_class(tipo, "Node") and ClassDB.can_instantiate(tipo) and not tipo.begins_with("Editor"):
		nodo = ClassDB.instantiate(tipo)
	else:
		return "no conozco el tipo «%s»; hay %s, cualquier nodo de Godot o una escena res://" % [o.dato, ", ".join(TIPOS.keys())]
	nodo.name = o.nombre
	var falla := colgar(padre, nodo)
	nuevo.append("Puesto " + o.nombre)
	return falla if falla != "" else propiedades(nodo, valores)


func hallar(nombre: String) -> Node:
	var r := raiz()
	if nombre == "." or nombre == str(r.name):
		return r
	var directo := r.get_node_or_null(NodePath(nombre)) if not nombre.begins_with("/") and not nombre.contains("..") else null
	if directo:
		return directo if directo.owner == r else null
	var todos := r.find_children(nombre.replace("*", "").replace("?", ""), "", true, true).filter(func(n): return n.owner == r and str(n.name) == nombre)
	return todos[0] if todos.size() == 1 else null


# --- Pasos que se pueden deshacer ---

func dar(p: Array) -> void:
	p[0].callv(p[1], p[2])


func paso(hacer: Array, deshacer: Array, nodo: Node = null) -> void:
	pasos.append({"hacer": hacer, "deshacer": deshacer, "nodo": nodo})
	dar(hacer)


## Falla sin dejar suelto el nodo.
func colgar(padre: Node, nodo: Node) -> String:
	var nombre := str(nodo.name)
	if padre.has_node(NodePath(nombre)) or nombre.is_empty():
		nodo.free()
		return "ya hay un «%s» en %s" % [nombre, padre.name]
	paso([self, "_colgar", [padre, nodo, padre.get_child_count(), [nodo], raiz()]], [self, "_descolgar", [nodo]], nodo)
	return ""


func descolgar(nodo: Node) -> void:
	# Al salir del árbol pierden su dueño, y sin dueño no se guardan.
	var suyos := [nodo] + nodo.find_children("*", "", true, false).filter(func(n): return n.owner == raiz())
	paso([self, "_descolgar", [nodo]], [self, "_colgar", [nodo.get_parent(), nodo, nodo.get_index(), suyos, raiz()]], nodo)


func _colgar(padre: Node, nodo: Node, lugar: int, suyos: Array, duena: Node) -> void:
	padre.add_child(nodo)
	padre.move_child(nodo, lugar)
	for n in suyos:
		n.owner = duena


func _descolgar(nodo: Node) -> void:
	nodo.get_parent().remove_child(nodo)


## Lo da de alta en el historial de Godot, ya hecho.
func anotar(x: Dictionary) -> void:
	cuenta += 1
	marca[0] = "FORMIR3D %d: %s" % [cuenta, x.titulo]
	historial.create_action(marca[0], UndoRedo.MERGE_DISABLE, x.raiz)
	for p in x.pasos:
		historial.callv("add_do_method", [p.hacer[0], p.hacer[1]] + p.hacer[2])
	for i in range(x.pasos.size() - 1, -1, -1):
		var p: Dictionary = x.pasos[i]
		historial.callv("add_undo_method", [p.deshacer[0], p.deshacer[1]] + p.deshacer[2])
	for p in x.pasos:
		if p.nodo:
			if p.hacer[1] == "_colgar":
				historial.add_do_reference(p.nodo)
			else:
				historial.add_undo_reference(p.nodo)
	historial.commit_action(false)
	marca[1] = version(x.raiz)


func version(r: Node) -> int:
	return historial.get_history_undo_redo(historial.get_object_history_id(r)).get_version()


## Deshacer es un paso nuevo con lo contrario: mover el historial de Godot por fuera lo descompone.
func mover(atras: bool, dicho: PackedStringArray) -> String:
	var de := hechos if atras else deshechos
	if de.is_empty():
		return "no hay nada que deshacer" if atras else "no hay nada que rehacer"
	var x: Dictionary = de.back()
	if not is_instance_valid(x.raiz) or x.raiz != raiz():
		return "el último cambio fue en otra escena"
	var h := historial.get_history_undo_redo(historial.get_object_history_id(x.raiz))
	if h.get_version() != marca[1] or h.get_current_action_name() != marca[0]:
		return "alguien cambió la escena después; usa Ctrl+Z en Godot"
	de.pop_back()
	var contrario := []
	for i in range(x.pasos.size() - 1, -1, -1):
		var p: Dictionary = x.pasos[i]
		contrario.append({"hacer": p.deshacer, "deshacer": p.hacer, "nodo": p.nodo})
	for p in contrario:
		dar(p.hacer)
	var y := {"pasos": contrario, "raiz": x.raiz, "titulo": x.titulo}
	anotar({"pasos": contrario, "raiz": x.raiz, "titulo": ("deshacer " if atras else "rehacer ") + x.titulo})
	(deshechos if atras else hechos).append(y)
	dicho.append(("Deshecho: " if atras else "Rehecho: ") + x.titulo)
	return ""


# --- Propiedades ---

func propiedades(nodo: Node, valores: Dictionary, avisos := PackedStringArray(), seguir := false, forzar := false) -> String:
	var ultimo: Dictionary = nodo.get_meta(ULTIMO, {}).duplicate()
	for nombre in valores:
		var ruta: String = PROPIEDADES.get(nombre, nombre)
		var partes := ruta.split(":")
		var dueno: Object = nodo
		for i in partes.size() - 1:
			var dentro: Variant = dueno.get(partes[i]) if dueno else null
			if dentro != null and not dentro is Object:
				return "«%s» se cambia completo: %s=…" % [partes[i], ":".join(partes.slice(0, i + 1))]
			dueno = dentro
		if dueno == null:
			return "%s no tiene «%s»" % [nodo.name, ruta.get_slice(":", 0)]
		var final := partes[partes.size() - 1]
		var info := {}
		for p in dueno.get_property_list():
			if p.name == final and (p.usage & (PROPERTY_USAGE_EDITOR | PROPERTY_USAGE_STORAGE) or final in DERIVADAS):
				info = p
		if info.is_empty() or final == "script":
			return "%s no tiene una propiedad «%s»" % [nodo.name, ruta]
		var antes: Variant = dueno.get(final)
		var leido := leer(valores[nombre], info.type)
		if not leido[0]:
			return "«%s» no sirve para %s: es %s" % [valores[nombre], ruta, type_string(info.type)]
		if seguir and not forzar and ultimo.has(ruta) and not igual(antes, ultimo[ruta]):
			avisos.append("%s conserva %s editado" % [nodo.name, ruta])
			continue
		paso([dueno, "set", [final, leido[1]]], [dueno, "set", [final, antes]])
		if seguir:
			ultimo[ruta] = dueno.get(final)
		if info.type == TYPE_OBJECT and dueno.get(final) != leido[1]:
			return "«%s» no sirve para %s" % [valores[nombre], ruta]
	if seguir:
		recordar(nodo, ULTIMO, ultimo)
	return ""


## [se pudo, valor]
func leer(s: String, tipo: int) -> Array:
	match tipo:
		TYPE_BOOL:
			return [s in ["si", "sí", "no", "true", "false"], s in ["si", "sí", "true"]]
		TYPE_INT:
			return [s.is_valid_int(), s.to_int()]
		TYPE_FLOAT:
			return [s.is_valid_float() and is_finite(s.to_float()), s.to_float()]
		TYPE_STRING:
			return [true, s]
		TYPE_STRING_NAME:
			return [true, StringName(s)]
		TYPE_NODE_PATH:
			return [true, NodePath(s)]
		TYPE_OBJECT:
			if s.begins_with("res://"):
				var r: Resource = load(s) if ResourceLoader.exists(s) else null
				return [r != null, r]
			if ClassDB.is_parent_class(s, "Resource") and ClassDB.can_instantiate(s):
				return [true, ClassDB.instantiate(s)]
			return [s == "", null]
	if tipo == TYPE_COLOR and Color.html_is_valid(s):
		return [true, Color.html(s)]
	var n := []
	for x in s.split(","):
		if not x.is_valid_float() or not is_finite(x.to_float()):
			return [false, null]
		n.append(x.to_float())
	match [tipo, n.size()]:
		[TYPE_VECTOR2, 2]:
			return [true, Vector2(n[0], n[1])]
		[TYPE_VECTOR2I, 2]:
			return [true, Vector2i(n[0], n[1])]
		[TYPE_VECTOR3, 3]:
			return [true, Vector3(n[0], n[1], n[2])]
		[TYPE_VECTOR3I, 3]:
			return [true, Vector3i(n[0], n[1], n[2])]
		[TYPE_COLOR, 3]:
			return [true, Color(n[0], n[1], n[2])]
		[TYPE_COLOR, 4]:
			return [true, Color(n[0], n[1], n[2], n[3])]
	return [false, null]


# --- Escenas ---

func abrir(ruta: String, crear: bool, dicho: PackedStringArray) -> String:
	ruta = ruta.replace("\\", "/")
	if not ruta.begins_with("res://"):
		ruta = "res://" + ruta
	if ruta.get_extension() != "tscn" or ruta.contains(".."):
		return "la escena debe ser un .tscn del proyecto"
	if crear:
		if FileAccess.file_exists(ruta):
			return "%s ya existe; usa abrir" % ruta
		var base := Node3D.new()
		base.name = ruta.get_file().get_basename().validate_node_name()
		var escena := PackedScene.new()
		escena.pack(base)
		base.free()
		DirAccess.make_dir_recursive_absolute(ruta.get_base_dir())
		var error := ResourceSaver.save(escena, ruta)
		if error != OK:
			return "no se pudo crear %s: %s" % [ruta, error_string(error)]
		EditorInterface.get_resource_filesystem().update_file(ruta)
	elif not FileAccess.file_exists(ruta):
		return "no existe %s; usa nueva" % ruta
	EditorInterface.open_scene_from_path(ruta)
	var limite := Time.get_ticks_msec() + 20000
	while raiz() == null or raiz().scene_file_path != ruta:
		if Time.get_ticks_msec() > limite:
			return "Godot no abrió %s" % ruta
		await (Engine.get_main_loop() as SceneTree).process_frame
	dicho.append("Abierta " + ruta)
	return ""


func guardar(dicho: PackedStringArray) -> String:
	if raiz() == null:
		return "no hay una escena abierta"
	if raiz().scene_file_path == "":
		return "la escena no tiene archivo; guárdala una vez en Godot"
	var error := EditorInterface.save_scene()
	if error != OK:
		return "no se pudo guardar: " + error_string(error)
	dicho.append("Guardada " + raiz().scene_file_path)
	return ""


func ver(nombre: String, dicho: PackedStringArray) -> String:
	if raiz() == null:
		return "no hay una escena abierta"
	var nodo := raiz() if nombre == "" else hallar(nombre)
	if nodo == null:
		return "no hay un solo nodo «%s»" % nombre
	var lineas := PackedStringArray([raiz().scene_file_path])
	listar(nodo, 0, lineas)
	if lineas.size() > 200:
		var faltan := lineas.size() - 200
		lineas.resize(200)
		lineas.append("… y %d más; pide un nodo" % faltan)
	dicho.append("\n".join(lineas))
	return ""


func listar(nodo: Node, nivel: int, lineas: PackedStringArray) -> void:
	var s := "%s%s %s" % ["  ".repeat(nivel), nodo.name, "pieza" if nodo.has_meta(MARCA) else nodo.get_class()]
	if nodo is Node3D and nodo.position != Vector3.ZERO:
		s += " %s,%s,%s" % [corto(nodo.position.x), corto(nodo.position.y), corto(nodo.position.z)]
	lineas.append(s)
	for h in nodo.get_children():
		if h.owner == raiz() and not (nodo.has_meta(MARCA) and h.name == &"Modelo"):
			listar(h, nivel + 1, lineas)


func corto(x: float) -> String:
	return String.num(x, 3).trim_suffix(".0")
