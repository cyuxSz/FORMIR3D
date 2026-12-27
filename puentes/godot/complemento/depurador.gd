@tool
extends EditorDebuggerPlugin
## Corre el juego desde el editor y recibe lo que manda `juego.gd`.

const LISTO_MS := 30000

var fallas := {}
var listo := false
var foto: Variant = null
## Godot pausa el juego cuando un programa suyo falla.
var pausa := false


func _setup_session(id: int) -> void:
	var s := get_session(id)
	s.breaked.connect(func(_puede: bool) -> void:
		pausa = true
		# En pausa el juego ya no avanza, pero sí contesta.
		s.send_message("formir:errores", []))
	s.continued.connect(func() -> void: pausa = false)
	s.stopped.connect(func() -> void: pausa = false)


func _has_capture(prefijo: String) -> bool:
	return prefijo == "formir"


func _capture(mensaje: String, datos: Array, _sesion: int) -> bool:
	match mensaje:
		"formir:listo":
			listo = true
		"formir:error":
			var s := str(datos[0])
			if fallas.has(s) or fallas.size() < 200:
				fallas[s] = fallas.get(s, 0) + 1
		"formir:foto":
			foto = str(datos[0])
		_:
			return false
	return true


func jugar(escena: String, dicho: PackedStringArray) -> String:
	if EditorInterface.is_playing_scene():
		return "el juego ya está corriendo; usa detener"
	if escena != "":
		if not escena.begins_with("res://"):
			escena = "res://" + escena
		if not ResourceLoader.exists(escena, "PackedScene"):
			return "no existe %s" % escena
	elif EditorInterface.get_edited_scene_root() == null:
		return "no hay una escena abierta"
	fallas.clear()
	listo = false
	pausa = false
	if escena == "":
		EditorInterface.play_current_scene()
	else:
		EditorInterface.play_custom_scene(escena)
	var arbol := Engine.get_main_loop() as SceneTree
	var limite := Time.get_ticks_msec() + LISTO_MS
	while not listo:
		await arbol.process_frame
		if Time.get_ticks_msec() > limite:
			return "el juego no arrancó. " + errores()
	# Lo que falla al arrancar sale en los primeros cuadros.
	await arbol.create_timer(1.0).timeout
	if pausa:
		return "El juego quedó en pausa por un error; usa detener.\n" + errores()
	if not EditorInterface.is_playing_scene():
		return "El juego se cerró solo.\n" + errores()
	dicho.append("Jugando. " + errores())
	return ""


func errores() -> String:
	if fallas.is_empty():
		return "Sin errores"
	var lineas := PackedStringArray()
	for s in fallas:
		lineas.append(s if fallas[s] == 1 else "%s (%d veces)" % [s, fallas[s]])
		if lineas.size() == 20:
			break
	if fallas.size() > 20:
		lineas.append("… y %d más" % (fallas.size() - 20))
	return "\n".join(lineas)


func captura(ruta: String, dicho: PackedStringArray) -> String:
	if pausa:
		return "el juego está en pausa por un error; usa errores"
	foto = null
	var mandada := false
	for s in get_sessions():
		if s.is_active():
			s.send_message("formir:captura", [ruta])
			mandada = true
	if not mandada:
		return "el juego todavía no contesta"
	var limite := Time.get_ticks_msec() + 15000
	while foto == null:
		await (Engine.get_main_loop() as SceneTree).process_frame
		if Time.get_ticks_msec() > limite:
			return "el juego no mandó la captura"
	if foto != "":
		return foto
	dicho.append("Captura del juego en " + ruta)
	return ""
