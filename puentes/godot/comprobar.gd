extends SceneTree
## Lee de disco la escena del editor y mide entre claves contra la toma de giro.formir.

func _initialize() -> void:
	await process_frame
	var r: Node = load("res://giro.tscn").instantiate()
	var reproductor := r.get_node_or_null("AnimacionFormir") as AnimationPlayer
	if reproductor == null:
		push_error("falta AnimacionFormir")
		r.free()
		quit(1)
		return
	var a: Animation = reproductor.get_animation("Formir/Toma")
	if a == null:
		push_error("falta Formir/Toma")
		r.free()
		quit(1)
		return
	var p := a.find_track("Pala", Animation.TYPE_POSITION_3D)
	var g := a.find_track("Pala", Animation.TYPE_ROTATION_3D)
	var f := a.find_track("CamaraFormir:fov", Animation.TYPE_VALUE)
	var l := a.find_track("SpotLight3D_2:light_energy", Animation.TYPE_VALUE)
	var m: StandardMaterial3D = r.get_node("Pala").mesh.surface_get_material(0)
	var c: Camera3D = r.get_node("CamaraFormir")
	var luz: SpotLight3D = r.get_node("SpotLight3D_2")
	var ok := p >= 0 and g >= 0 and f >= 0 and l >= 0 and a.length == 2 and a.track_get_key_count(p) > 8
	ok = ok and is_equal_approx(m.metallic, 0.75) and is_equal_approx(m.roughness, 0.25)
	ok = ok and m.albedo_color.is_equal_approx(Color(1, 0, 0, 0.8)) and m.emission_enabled
	ok = ok and c.position.is_equal_approx(Vector3(0, 0.1, 1)) and c.keep_aspect == Camera3D.KEEP_HEIGHT
	ok = ok and c.basis.z.is_equal_approx(Vector3.BACK) and is_equal_approx(a.value_track_interpolate(f, 1), 50)
	ok = ok and luz.position.is_equal_approx(Vector3(0, 0.2, 0)) and luz.spot_angle == 30 and luz.light_color == Color.GREEN
	ok = ok and is_equal_approx(a.value_track_interpolate(l, 1), 3) and r.get_node("DirectionalLight3D_1").light_energy == 3
	var mm := 0.0
	var grados := 0.0
	for i in 4001:
		var t := i / 4000.0
		var u := t * t * (3.0 - 2.0 * t)
		var q := Quaternion(Vector3.UP, 4 * PI * u)
		var pos := Vector3(21 + 300 * u, 40 * u, 0) + q * Vector3(100, 0, 0)
		mm = maxf(mm, pos.distance_to(a.position_track_interpolate(p, 2 * t) * 1000))
		var dif := q.inverse() * a.rotation_track_interpolate(g, 2 * t)
		grados = maxf(grados, rad_to_deg(2 * atan2(Vector3(dif.x, dif.y, dif.z).length(), absf(dif.w))))
	print("Máximos entre claves: ", mm, " mm y ", grados, " grados")
	ok = ok and mm <= 0.1 and grados <= 0.1
	r.free()
	if ok:
		print("Escena comprobada")
	quit(0 if ok else 1)
