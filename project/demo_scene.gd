extends Node3D

const DEMO_SCENES := [
	"res://example.tscn",
	"res://fracture_demo.tscn",
	"res://fracture_benchmark.tscn",
]
const SCENE_DEFAULTS := 3

var cap_mode: int = DestructibleMesh.CAP_DELAUNAY
var cap_selector: OptionButton


func _ready() -> void:
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	var rows := $Controls/Panel/Rows
	var help := Label.new()
	help.text = "F1 Plane cuts   F2 Fracture   F3 Benchmark\n1 Wireframe   R Reset\nWASD Fly   Right-click Mouse look"
	rows.add_child(help)
	rows.move_child(help, 0)

	var cap_row := HBoxContainer.new()
	var cap_label := Label.new()
	cap_label.text = "Cap triangulation"
	cap_row.add_child(cap_label)
	cap_selector = OptionButton.new()
	cap_selector.name = "CapTriangulation"
	cap_selector.add_item("Delaunay", DestructibleMesh.CAP_DELAUNAY)
	cap_selector.add_item("Ear Clipping", DestructibleMesh.CAP_EAR_CLIPPING)
	cap_selector.add_item("Triangle Fan", DestructibleMesh.CAP_TRIANGLE_FAN)
	if cap_mode == SCENE_DEFAULTS:
		cap_selector.add_item("Scene defaults", SCENE_DEFAULTS)
	cap_selector.select(cap_selector.get_item_index(cap_mode))
	cap_selector.item_selected.connect(_select_cap_mode)
	cap_row.add_child(cap_selector)
	rows.add_child(cap_row)
	rows.move_child(cap_row, 1)


func _select_cap_mode(index: int) -> void:
	cap_mode = cap_selector.get_item_id(index)
	_apply_cap_mode()


func _apply_cap_mode() -> void:
	pass


func _input(event: InputEvent) -> void:
	if not event is InputEventKey or not event.pressed or event.echo:
		return

	match event.keycode:
		KEY_F1, KEY_F2, KEY_F3:
			var scene: String = DEMO_SCENES[event.keycode - KEY_F1]
			get_viewport().set_input_as_handled()
			if scene != scene_file_path:
				get_tree().change_scene_to_file(scene)
			return
		KEY_1:
			var viewport := get_viewport()
			var wireframe := viewport.debug_draw == Viewport.DEBUG_DRAW_WIREFRAME
			viewport.debug_draw = Viewport.DEBUG_DRAW_DISABLED if wireframe else Viewport.DEBUG_DRAW_WIREFRAME
		KEY_R:
			_reset_demo()
		_:
			if not _handle_scene_key(event.keycode):
				return

	get_viewport().set_input_as_handled()


func _reset_demo() -> void:
	pass


func _handle_scene_key(_key: Key) -> bool:
	return false
