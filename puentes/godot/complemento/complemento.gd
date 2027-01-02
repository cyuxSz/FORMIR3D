@tool
extends EditorPlugin
## Recibe órdenes de `formir` por 127.0.0.1. Cada vez que abre crea una clave nueva y la deja, con el puerto, dentro de `.godot`.

const VERSION := 1
const SESION := "res://.godot/formir/sesion.json"
const PEDIDO_MAX := 1 << 20
const TEXTO_MAX := 60000
const LEER_MS := 5000
const JUEGO := "FormirJuego"
const Obra := preload("obra.gd")
const Depurador := preload("depurador.gd")

var servidor := TCPServer.new()
var clave := ""
var cliente: StreamPeerTCP
var recibido := PackedByteArray()
var desde := 0
var ocupado := false
var obra: Obra
var depurador: Depurador


func _enter_tree() -> void:
	if not ProjectSettings.has_setting("autoload/" + JUEGO):
		add_autoload_singleton(JUEGO, "res://addons/formir/juego.gd")
	obra = Obra.new(get_undo_redo())
	depurador = Depurador.new()
	add_debugger_plugin(depurador)
	clave = Crypto.new().generate_random_bytes(32).hex_encode()
	var error := servidor.listen(0, "127.0.0.1")
	if error == OK:
		error = anunciar()
	if error != OK:
		servidor.stop()
		push_error("FORMIR3D no pudo abrir su puerto: " + error_string(error))


func _exit_tree() -> void:
	servidor.stop()
	if cliente:
		cliente.disconnect_from_host()
	remove_debugger_plugin(depurador)
	# Otro Godot con el mismo proyecto pudo dejar la suya.
	if FileAccess.file_exists(SESION) and FileAccess.get_file_as_string(SESION).contains(clave):
		DirAccess.remove_absolute(SESION)


func _disable_plugin() -> void:
	var clave := "autoload/" + JUEGO
	if ProjectSettings.has_setting(clave) and str(ProjectSettings.get_setting(clave)).trim_prefix("*") == "res://addons/formir/juego.gd":
		remove_autoload_singleton(JUEGO)


## Primero el archivo vacío y sin permiso para los demás; después la clave.
func anunciar() -> Error:
	var carpeta := SESION.get_base_dir()
	var error := DirAccess.make_dir_recursive_absolute(carpeta)
	if error != OK:
		return error
	if OS.get_name() == "Windows":
		print("FORMIR3D: la clave hereda los permisos de .godot/formir. Si otros usuarios pueden leer esa carpeta, pueden cambiar el proyecto. Restringe su acceso a tu cuenta.")
	else:
		error = FileAccess.set_unix_permissions(carpeta, FileAccess.UNIX_READ_OWNER | FileAccess.UNIX_WRITE_OWNER | FileAccess.UNIX_EXECUTE_OWNER)
		if error != OK:
			return error
	var temporal := carpeta.path_join(Crypto.new().generate_random_bytes(12).hex_encode() + ".tmp")
	# Con WRITE el editor escribe en otro archivo hasta cerrar, y no habría a quién ponerle el permiso.
	var f := FileAccess.open(temporal, FileAccess.WRITE_READ)
	if not f:
		return FileAccess.get_open_error()
	if OS.get_name() != "Windows":
		error = FileAccess.set_unix_permissions(temporal, FileAccess.UNIX_READ_OWNER | FileAccess.UNIX_WRITE_OWNER)
	if error == OK and not f.store_string(JSON.stringify({"puente": VERSION, "puerto": servidor.get_local_port(), "clave": clave})):
		error = ERR_FILE_CANT_WRITE
	f.close()
	if error == OK:
		error = DirAccess.rename_absolute(temporal, SESION)
	if error != OK:
		DirAccess.remove_absolute(temporal)
		push_error("No se publicó la sesión. Revisa permisos o cierra el archivo en uso.")
	return error


func _process(_delta: float) -> void:
	if ocupado:
		return
	if cliente == null:
		if servidor.is_connection_available():
			cliente = servidor.take_connection()
			cliente.set_no_delay(true)
			recibido.clear()
			desde = Time.get_ticks_msec()
		return
	cliente.poll()
	var hay := cliente.get_available_bytes()
	if hay > 0:
		recibido.append_array(cliente.get_partial_data(mini(hay, PEDIDO_MAX + 1))[1])
	var fin := recibido.find(10)
	if fin >= 0:
		ocupado = true
		atender(recibido.slice(0, fin).get_string_from_utf8())
	elif recibido.size() > PEDIDO_MAX or cliente.get_status() != StreamPeerTCP.STATUS_CONNECTED or Time.get_ticks_msec() - desde > LEER_MS:
		soltar()


func soltar() -> void:
	cliente.disconnect_from_host()
	cliente = null
	ocupado = false


func atender(texto: String) -> void:
	var r: Dictionary = await responder(texto)
	cliente.put_data((JSON.stringify(r) + "\n").to_utf8_buffer())
	soltar()


func responder(texto: String) -> Dictionary:
	var lector := JSON.new()
	if lector.parse(texto) != OK or not lector.data is Dictionary:
		return {"bien": false, "texto": "no se entiende el pedido"}
	var pedido: Dictionary = lector.data
	var dada := str(pedido.get("clave", ""))
	if not Crypto.new().constant_time_compare(clave.to_utf8_buffer(), dada.to_utf8_buffer()):
		return {"bien": false, "texto": "la clave no es la de esta sesión"}
	if pedido.get("puente") != VERSION or not pedido.get("ordenes") is Array or not pedido.ordenes.all(completa):
		return {"bien": false, "texto": "el complemento es de otra versión"}
	var dicho := PackedStringArray()
	var falla: String = await cumplir(pedido.ordenes, dicho)
	if falla != "":
		dicho.append(falla)
	return {"bien": falla == "", "texto": "\n".join(dicho).left(TEXTO_MAX)}


func completa(o: Variant) -> bool:
	return o is Dictionary and o.get("que") is String and o.get("nombre") is String and o.get("dato") is String and o.get("valores") is Array \
		and o.valores.all(func(v): return v is Dictionary and v.get("nombre") is String and v.get("valor") is String)


## Un error de GDScript corta la función y devuelve «», como si hubiera salido bien. Por eso cada orden debe además dejar su resultado.
## Los cambios seguidos son un solo paso; lo demás se hace en su orden. Devuelve qué falló, o nada.
func cumplir(ordenes: Array, dicho: PackedStringArray) -> String:
	# Importar tarda varios cuadros: se hace antes de tocar la escena.
	for o in ordenes:
		if o.que in ["pieza", "llevar"]:
			var falla: String = await obra.traer(o)
			if falla == "" and not ResourceLoader.exists(o.get("escena", "")):
				falla = fallo_propio(o)
			if falla != "":
				return falla
	var i := 0
	while i < ordenes.size():
		if ordenes[i].que in Obra.CAMBIOS:
			var grupo := []
			while i < ordenes.size() and ordenes[i].que in Obra.CAMBIOS:
				grupo.append(ordenes[i])
				i += 1
			var falla := obra.cambiar(grupo, dicho)
			if obra.a_medias:
				obra.revertir()
				falla = fallo_propio(grupo[0])
			if falla != "":
				return falla + ". No entró ninguno de esos cambios"
			continue
		var antes := dicho.size()
		var falla: String = await hacer(ordenes[i], dicho)
		if falla == "" and dicho.size() == antes:
			falla = fallo_propio(ordenes[i])
		if falla != "":
			return falla
		i += 1
	return ""


func fallo_propio(o: Dictionary) -> String:
	return "el complemento falló al cumplir «%s»; la salida de Godot dice por qué" % o.que


func hacer(o: Dictionary, dicho: PackedStringArray) -> String:
	match o.que:
		"ver":
			return obra.ver(o.nombre, dicho)
		"nueva":
			return await obra.abrir(o.nombre, true, dicho)
		"abrir":
			return await obra.abrir(o.nombre, false, dicho)
		"guardar":
			return obra.guardar(dicho)
		"deshacer":
			return obra.mover(true, dicho)
		"rehacer":
			return obra.mover(false, dicho)
		"jugar":
			return await depurador.jugar(o.nombre, dicho)
		"detener":
			if not EditorInterface.is_playing_scene():
				return "el juego no está corriendo"
			EditorInterface.stop_playing_scene()
			dicho.append("Detenido")
			return ""
		"errores":
			dicho.append(depurador.errores())
			return ""
		"captura":
			if EditorInterface.is_playing_scene():
				return await depurador.captura(o.nombre, dicho)
			return await preload("captura.gd").tomar(o.nombre, get_tree(), dicho)
	return "este complemento no conoce «%s»" % o.que
