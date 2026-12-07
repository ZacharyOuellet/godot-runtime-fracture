extends "res://demo_scene.gd"

var start_positions: Array[Vector3] = []
var moving := false
@onready var cube: DestructibleMesh = $DestructibleMesh
@onready var teapot: DestructibleMesh = $DestructibleTeapot
@onready var cube_default := cube.cap_triangulation
@onready var teapot_default := teapot.cap_triangulation


func _ready() -> void:
	cap_mode = SCENE_DEFAULTS if cube_default != teapot_default else cube_default
	super._ready()
	for plane in $Planes.get_children():
		start_positions.append(plane.position)


func _apply_cap_mode() -> void:
	cube.cap_triangulation = cube_default if cap_mode == SCENE_DEFAULTS else cap_mode
	teapot.cap_triangulation = teapot_default if cap_mode == SCENE_DEFAULTS else cap_mode


func _handle_scene_key(key: Key) -> bool:
	if key != KEY_2:
		return false
	moving = not moving
	for plane in $Planes.get_children():
		plane.stop = not moving
	return true


func _reset_demo() -> void:
	moving = false
	for index in $Planes.get_child_count():
		var plane := $Planes.get_child(index)
		plane.stop = true
		plane.position = start_positions[index]
