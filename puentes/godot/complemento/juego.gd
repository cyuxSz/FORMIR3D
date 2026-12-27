extends Node
## Va dentro del juego cuando corre desde el editor: manda sus errores y sus capturas. En un juego exportado se quita solo.


class Oyente extends Logger:
	var candado := Mutex.new()
	var nuevos := PackedStringArray()

	# Puede llegar desde cualquier hilo.
	func _log_error(_funcion: String, archivo: String, linea: int, codigo: String, por: String, _avisar: bool, tipo: int, rastros: Array[ScriptBacktrace]) -> void:
		# Un aviso puesto a mano nace dentro del motor; sirve más el renglón que lo pidió.
		if not rastros.is_empty() and rastros[0].get_frame_count() > 0:
			archivo = rastros[0].get_frame_file(0)
			linea = rastros[0].get_frame_line(0)
		var que := "Aviso" if tipo == ERROR_TYPE_WARNING else "Error"
		candado.lock()
		if nuevos.size() < 100:
			nuevos.append("%s: %s (%s:%d)" % [que, por if por != "" else codigo, archivo, linea])
		candado.unlock()

	func sacar() -> PackedStringArray:
		candado.lock()
		var x := nuevos
		nuevos = PackedStringArray()
		candado.unlock()
		return x


var oyente: Oyente


# Aquí y no en `_ready`: así oye también lo que falla al cargar la primera escena.
func _init() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	if EngineDebugger.is_active():
		oyente = Oyente.new()
		OS.add_logger(oyente)


func _ready() -> void:
	if oyente == null:
		queue_free()
		return
	EngineDebugger.register_message_capture("formir", pedido)
	EngineDebugger.send_message("formir:listo", [])


func _exit_tree() -> void:
	if oyente:
		OS.remove_logger(oyente)
		EngineDebugger.unregister_message_capture("formir")


func _process(_delta: float) -> void:
	mandar()


func mandar() -> void:
	for s in oyente.sacar():
		EngineDebugger.send_message("formir:error", [s])


func pedido(mensaje: String, datos: Array) -> bool:
	match mensaje:
		"captura":
			fotografiar(datos[0])
		"errores":
			mandar()
		_:
			return false
	return true


func fotografiar(ruta: String) -> void:
	var falla := "sin pantalla no hay captura"
	if DisplayServer.get_name() != "headless":
		await RenderingServer.frame_post_draw
		var error := get_viewport().get_texture().get_image().save_png(ruta)
		falla = "" if error == OK else "no se pudo escribir %s: %s" % [ruta, error_string(error)]
	EngineDebugger.send_message("formir:foto", [falla])
