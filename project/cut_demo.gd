extends Node3D

func _ready() -> void:
	get_viewport().debug_draw = Viewport.DEBUG_DRAW_WIREFRAME


func _unhandled_key_input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and not event.echo:
		match event.keycode:
			KEY_F1:
				get_tree().change_scene_to_file("res://fracture_demo.tscn")
			KEY_F2:
				for plane in $Planes.get_children():
					plane.stop = not plane.stop
