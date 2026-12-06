extends Node3D

const SEED_COUNT := 16
const RANDOM_SEED := 27
const SPACING := 3.0
const CUBE_SCENE := preload("res://destructible_cube.tscn")
const MODES := [
	DestructibleMesh.CAP_DELAUNAY,
	DestructibleMesh.CAP_EAR_CLIPPING,
	DestructibleMesh.CAP_TRIANGLE_FAN,
]
const MODE_NAMES := ["Delaunay", "Ear clipping", "Triangle fan"]

@onready var cubes: Node3D = $Cubes
@onready var previews: Node3D = $Previews
@onready var slider: HSlider = $Controls/Panel/Rows/Count
@onready var count_label: Label = $Controls/Panel/Rows/CubeCount
@onready var preview_mode: OptionButton = $Controls/Panel/Rows/PreviewMode
@onready var results: Label = $Controls/Panel/Rows/Results

var sources: Array[DestructibleMesh] = []


func _ready() -> void:
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	get_viewport().debug_draw = Viewport.DEBUG_DRAW_DISABLED
	for method in MODE_NAMES:
		preview_mode.add_item(method)
	preview_mode.select(0)
	_set_cube_count(slider.value)


func _set_cube_count(value: float) -> void:
	var count := int(value)
	_clear_children(cubes)
	_clear_children(previews)
	cubes.show()
	sources.clear()
	var columns := ceili(sqrt(count))
	var rows := ceili(float(count) / columns)
	var center := Vector3(columns - 1, 0, rows - 1) / 2.0
	for index in count:
		var body := CUBE_SCENE.instantiate() as RigidBody3D
		body.freeze = true
		body.get_node("Shape").disabled = true
		var row := floori(float(index) / columns)
		body.position = SPACING * (Vector3(index % columns, 0, row) - center)
		cubes.add_child(body)
		sources.append(body.get_node("FractureTarget"))

	count_label.text = "%d cubes · %d seeds per cube" % [count, SEED_COUNT]
	results.text = "Run to compare fracture times."


func _run_benchmark() -> void:
	_clear_children(previews)
	cubes.show()
	var lines := PackedStringArray()
	var preview_meshes := []
	for mode_index in MODES.size():
		var meshes := []
		for cube in sources:
			cube.cap_triangulation = MODES[mode_index]

		var start := Time.get_ticks_usec()
		for cube in sources:
			meshes.append(cube.fracture(SEED_COUNT, RANDOM_SEED))
		var elapsed_ms := (Time.get_ticks_usec() - start) / 1000.0

		var complete := 0
		for pieces in meshes:
			if pieces.size() == SEED_COUNT:
				complete += 1
		var line := "%s: %.2f ms total · %.2f ms/cube" % [
			MODE_NAMES[mode_index], elapsed_ms, elapsed_ms / sources.size()
		]
		if complete != sources.size():
			line += " · %d/%d completed" % [complete, sources.size()]
		lines.append(line)
		if mode_index == preview_mode.selected and complete == sources.size():
			preview_meshes = meshes
	results.text = "\n".join(lines)
	if not preview_meshes.is_empty():
		_show_fragments(preview_meshes)


func _show_fragments(meshes: Array) -> void:
	cubes.hide()
	for index in sources.size():
		var source_transform := previews.global_transform.affine_inverse() * sources[index].global_transform
		for mesh in meshes[index]:
			var piece := MeshInstance3D.new()
			piece.mesh = mesh
			piece.transform = source_transform.translated_local(mesh.get_aabb().get_center() * 0.25)
			previews.add_child(piece)


func _clear_children(node: Node3D) -> void:
	for child in node.get_children():
		node.remove_child(child)
		child.queue_free()


func _return_to_demo() -> void:
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	get_tree().change_scene_to_file("res://fracture_demo.tscn")
