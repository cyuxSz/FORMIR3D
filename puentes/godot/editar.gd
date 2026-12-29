extends SceneTree
## Hace en la escena guardada lo que haría una persona, y con «revisar» comprueba que siga ahí.

const ESCENA := "res://giro.tscn"

func _initialize() -> void:
	await process_frame
	var r: Node = load(ESCENA).instantiate()
	var lib: AnimationLibrary = r.get_node("AnimacionFormir").get_animation_library("Formir")
	var a := lib.get_animation("Toma")
	var suyas := []
	for i in a.get_track_count():
		if a.track_get_path(i) == NodePath("Base") and a.track_get_type(i) == Animation.TYPE_POSITION_3D:
			suyas.append(i)
	var ok := true
	if "revisar" in OS.get_cmdline_user_args():
		ok = lib.has_animation("Idle") and a.loop_mode == Animation.LOOP_LINEAR and suyas.size() == 1
		ok = ok and a.position_track_interpolate(suyas[0], 0).is_equal_approx(Vector3(0, 9, 0))
	else:
		lib.add_animation("Idle", Animation.new())
		a.loop_mode = Animation.LOOP_LINEAR
		var i := a.add_track(Animation.TYPE_POSITION_3D)
		a.track_set_path(i, NodePath("Base"))
		a.position_track_insert_key(i, 0, Vector3(0, 9, 0))
		var guardada := PackedScene.new()
		ok = suyas.is_empty() and guardada.pack(r) == OK and ResourceSaver.save(guardada, ESCENA) == OK
	r.free()
	if ok:
		print("Edición en su lugar")
	quit(0 if ok else 1)
