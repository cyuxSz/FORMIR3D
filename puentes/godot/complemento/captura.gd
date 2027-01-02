@tool
extends RefCounted
## Una imagen de la escena abierta sin mover la vista de la persona. Usa la cámara de la escena; si no hay, mira en tres cuartos.


static func tomar(ruta: String, arbol: SceneTree, dicho: PackedStringArray) -> String:
	if DisplayServer.get_name() == "headless":
		return "sin pantalla no hay captura"
	var raiz := EditorInterface.get_edited_scene_root()
	if not raiz is Node3D:
		return "solo hay captura de escenas 3D"
	var vista := SubViewport.new()
	vista.size = Vector2i(1280, 720)
	vista.world_3d = (raiz as Node3D).get_world_3d()
	vista.msaa_3d = Viewport.MSAA_4X
	vista.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	var camara := Camera3D.new()
	vista.add_child(camara)
	EditorInterface.get_base_control().add_child(vista)
	var suya: Camera3D = raiz as Camera3D
	for c in raiz.find_children("*", "Camera3D", true, false):
		if suya == null or c.current:
			suya = c
	if suya:
		camara.global_transform = suya.global_transform
		camara.projection = suya.projection
		camara.fov = suya.fov
		camara.size = suya.size
		camara.near = suya.near
		camara.far = suya.far
	else:
		encuadrar(camara, raiz)
	# Sin luz propia saldría negra. Esta solo vive mientras se toma la imagen.
	if raiz.find_children("*", "WorldEnvironment", true, false).is_empty():
		var aire := Environment.new()
		aire.background_mode = Environment.BG_COLOR
		aire.background_color = Color(0.86, 0.87, 0.89)
		aire.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
		aire.ambient_light_color = Color.WHITE
		aire.ambient_light_energy = 0.12
		camara.environment = aire
	if not raiz is Light3D and raiz.find_children("*", "Light3D", true, false).is_empty():
		var luz := DirectionalLight3D.new()
		vista.add_child(luz)
		luz.global_basis = Basis.looking_at(Vector3(-0.5, -1.0, -0.7))
	camara.make_current()
	await arbol.process_frame
	await arbol.process_frame
	RenderingServer.force_draw()
	var imagen := vista.get_texture().get_image()
	vista.queue_free()
	var error := imagen.save_png(ruta) if imagen else ERR_UNAVAILABLE
	if error != OK:
		return "no se pudo guardar %s: %s" % [ruta, error_string(error)]
	dicho.append("Captura de la escena en " + ruta)
	return ""


static func encuadrar(camara: Camera3D, raiz: Node) -> void:
	var caja := AABB()
	var hay := false
	var geos := raiz.find_children("*", "GeometryInstance3D", true, false)
	if raiz is GeometryInstance3D:
		geos.append(raiz)
	for g in geos:
		var suya: AABB = g.global_transform * g.get_aabb()
		caja = caja.merge(suya) if hay else suya
		hay = true
	var radio := maxf(caja.size.length() * 0.5, 0.01)
	var lejos := radio / sin(deg_to_rad(camara.fov * 0.5)) * 1.05
	var centro := caja.get_center()
	camara.near = maxf(lejos * 0.01, 0.001)
	camara.far = lejos + radio * 4.0
	camara.look_at_from_position(centro + Vector3(1.0, 0.75, 1.3).normalized() * lejos, centro)
