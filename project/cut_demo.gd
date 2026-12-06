extends "res://demo_scene.gd"

var start_positions: Array[Vector3] = []
var moving := false


func _ready() -> void:
	super._ready()
	for plane in $Planes.get_children():
		start_positions.append(plane.position)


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
