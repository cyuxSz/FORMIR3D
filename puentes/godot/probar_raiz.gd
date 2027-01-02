extends SceneTree
## Comprueba que cambiar root_node en AnimationPlayer no produce ediciones falsas ni borra pistas nuevas.

class ObraPrueba:
	func igual(a: Variant, b: Variant) -> bool:
		if typeof(a) != typeof(b):
			return false
		if a is Vector3:
			return a.is_equal_approx(b)
		if a is Quaternion:
			return a.is_equal_approx(b) or a.is_equal_approx(-b)
		return a == b


class LotePrueba:
	var avisos: Array = []
	var obra := ObraPrueba.new()


func _initialize() -> void:
	var animar := preload("res://addons/formir/animar.gd")
	var raiz := Node3D.new()
	raiz.name = "Escena"
	get_root().add_child(raiz)
	var pala := Node3D.new()
	pala.name = "Pala"
	raiz.add_child(pala)
	var cont := Node3D.new()
	cont.name = "Container"
	raiz.add_child(cont)
	var player := AnimationPlayer.new()
	player.name = "AnimacionFormir"
	raiz.add_child(player)
	player.root_node = player.get_path_to(raiz)

	var a0 := animar.new(raiz, 1.0)
	var p0: int = a0.pista(pala, Animation.TYPE_POSITION_3D)
	a0.nueva.track_insert_key(p0, 0.0, Vector3.ZERO, 1.0)
	a0.nueva.track_insert_key(p0, 1.0, Vector3(1, 0, 0), 1.0)
	var lib := AnimationLibrary.new()
	lib.add_animation(animar.CLIP, a0.nueva.duplicate())
	player.add_animation_library(animar.LIB, lib)
	player.set_meta(animar.BASE, a0.nueva.duplicate())
	player.set_meta(animar.BASE_RAIZ, str(player.get_path_to(raiz)))

	# Cambia root_node a ../Container: la pista generada pasa de "Pala" a "../Pala".
	player.root_node = player.get_path_to(cont)
	var obra := ObraPrueba.new()
	var ok := animar.editada(player, obra) == ""

	var a1 := animar.new(cont, 1.0)
	var p1: int = a1.pista(pala, Animation.TYPE_POSITION_3D)
	a1.nueva.track_insert_key(p1, 0.0, Vector3.ZERO, 1.0)
	a1.nueva.track_insert_key(p1, 1.0, Vector3(2, 0, 0), 1.0)
	var lote := LotePrueba.new()
	var tocada: bool = a1.mezclar(lib.get_animation(animar.CLIP), player.get_meta(animar.BASE), lote, animar.raiz_de(player, animar.BASE_RAIZ))
	ok = ok and not tocada and lote.avisos.is_empty()
	ok = ok and a1.nueva.find_track(NodePath("../Pala"), Animation.TYPE_POSITION_3D) >= 0
	ok = ok and a1.nueva.find_track(NodePath("Pala"), Animation.TYPE_POSITION_3D) < 0
	ok = ok and a1.nueva.position_track_interpolate(a1.nueva.find_track(NodePath("../Pala"), Animation.TYPE_POSITION_3D), 1.0).is_equal_approx(Vector3(2, 0, 0))

	# También si la animación actual ya fue re-enraizada a "../Pala".
	lib.get_animation(animar.CLIP).track_set_path(0, NodePath("../Pala"))
	ok = ok and animar.editada(player, obra) == ""
	var a2 := animar.new(cont, 1.0)
	var p2: int = a2.pista(pala, Animation.TYPE_POSITION_3D)
	a2.nueva.track_insert_key(p2, 0.0, Vector3.ZERO, 1.0)
	a2.nueva.track_insert_key(p2, 1.0, Vector3(3, 0, 0), 1.0)
	var lote2 := LotePrueba.new()
	ok = ok and not a2.mezclar(lib.get_animation(animar.CLIP), player.get_meta(animar.BASE), lote2, animar.raiz_de(player, animar.BASE_RAIZ))
	ok = ok and lote2.avisos.is_empty()
	ok = ok and a2.nueva.find_track(NodePath("../Pala"), Animation.TYPE_POSITION_3D) >= 0

	raiz.free()
	if ok:
		print("Cambio de root_node comprobado")
	quit(0 if ok else 1)
