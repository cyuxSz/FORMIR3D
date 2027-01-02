## Abre archivos .glb en Godot y escribe lo que entendió. Uso: godot --headless --script godot.gd -- salida.json a.glb b.glb
extends SceneTree


# No en `_init`: ahí el programa todavía no termina de arrancar.
func _initialize() -> void:
	await process_frame
	var args := OS.get_cmdline_user_args()
	var todo := {}
	for i in range(1, args.size()):
		print(args[i].get_file())
		var doc := GLTFDocument.new()
		var estado := GLTFState.new()
		var error := doc.append_from_file(args[i], estado)
		if error != OK:
			printerr(args[i], ": ", error_string(error))
			quit(1)
			return
		var escena := doc.generate_scene(estado)
		var sale := {"piezas": [], "choques": []}
		ver(escena, Transform3D.IDENTITY, sale)
		todo[args[i].get_file()] = sale
		escena.free()
	var f := FileAccess.open(args[0], FileAccess.WRITE)
	f.store_string(JSON.stringify({"programa": "Godot " + Engine.get_version_info().string, "archivos": todo}, "", true, true))
	f.close()
	quit(0)


func trio(v: Vector3) -> Array:
	return [v.x, v.y, v.z]


func ver(n: Node, padre: Transform3D, sale: Dictionary) -> void:
	var lugar := padre
	if n is Node3D:
		lugar = padre * (n as Node3D).transform
	if n is MeshInstance3D or n is ImporterMeshInstance3D:
		sale.piezas.append(pieza(n, lugar))
	elif n is CollisionShape3D:
		var s: Shape3D = n.shape
		var c := {"nombre": String(n.name), "centro": trio(lugar.origin), "eje": trio(lugar.basis.y)}
		if s is BoxShape3D:
			c["caja"] = trio(s.size)
		elif s is CylinderShape3D:
			c["cilindro"] = [s.radius, s.height]
		sale.choques.append(c)
	for h in n.get_children():
		ver(h, lugar, sale)


func pieza(n: Node, lugar: Transform3D) -> Dictionary:
	var puntos := []
	var caras := []
	var materiales := []
	var con_uv := false
	var m = n.mesh
	for k in m.get_surface_count():
		var datos: Array = m.get_surface_arrays(k) if m is ImporterMesh else m.surface_get_arrays(k)
		var base := puntos.size()
		for p in datos[Mesh.ARRAY_VERTEX]:
			puntos.append(trio(lugar * p))
		var orden: PackedInt32Array = datos[Mesh.ARRAY_INDEX]
		# Para Godot el frente de una cara gira al revés que en el archivo.
		for t in range(0, orden.size(), 3):
			caras.append([base + orden[t], base + orden[t + 2], base + orden[t + 1]])
		con_uv = con_uv or datos[Mesh.ARRAY_TEX_UV] != null
		materiales.append(material(m.get_surface_material(k) if m is ImporterMesh else m.surface_get_material(k)))
	return {"nombre": String(n.name), "puntos": puntos, "caras": caras, "materiales": materiales, "con_uv": con_uv}


func medida(t: Texture2D) -> Variant:
	return [t.get_width(), t.get_height()] if t else null


func material(m: BaseMaterial3D) -> Dictionary:
	# Godot guarda los colores como en una página web; el archivo los trae lineales.
	var c := m.albedo_color.srgb_to_linear()
	var e := m.emission.srgb_to_linear() * m.emission_energy_multiplier if m.emission_enabled else Color.BLACK
	return {
		"nombre": m.resource_name, "color": [c.r, c.g, c.b], "opaco": m.albedo_color.a, "metal": m.metallic, "aspereza": m.roughness,
		"luz": [e.r, e.g, e.b], "imagen": medida(m.albedo_texture), "relieve": medida(m.normal_texture if m.normal_enabled else null),
		"mezcla": m.transparency != BaseMaterial3D.TRANSPARENCY_DISABLED,
	}
