extends Node3D

enum FractureMode { UNIFORM, IMPACT, PHYSICS }

const SEED_COUNT := 16
const RANDOM_SEED := 27
const TARGET_LAYER := 2

@onready var target: RigidBody3D = $TargetBody
@onready var source: DestructibleMesh = $TargetBody/FractureTarget
@onready var start_transform := target.transform
@onready var source_collider: CollisionShape3D = $TargetBody/Shape
@onready var status: Label = $Controls/Rows/Status

var fracture_mode := FractureMode.UNIFORM
var fragments: Array[RigidBody3D] = []
var pending_hit: InputEventMouseButton


func _ready() -> void:
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	get_viewport().debug_draw = Viewport.DEBUG_DRAW_DISABLED
	_update_status()


func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT:
		pending_hit = event
	elif event is InputEventKey and event.pressed and not event.echo:
		match event.keycode:
			KEY_1:
				fracture_mode = FractureMode.UNIFORM
			KEY_2:
				fracture_mode = FractureMode.IMPACT
			KEY_3:
				fracture_mode = FractureMode.PHYSICS
			KEY_F1:
				Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
				get_tree().change_scene_to_file("res://example.tscn")
			KEY_F2:
				var viewport := get_viewport()
				var wireframe := viewport.debug_draw == Viewport.DEBUG_DRAW_WIREFRAME
				viewport.debug_draw = Viewport.DEBUG_DRAW_DISABLED if wireframe else Viewport.DEBUG_DRAW_WIREFRAME
			KEY_F3:
				get_tree().change_scene_to_file("res://fracture_benchmark.tscn")
			KEY_R:
				_reset_target()
		_update_status()


func _physics_process(_delta: float) -> void:
	if pending_hit == null:
		return

	var camera := get_viewport().get_camera_3d()
	var click_position := pending_hit.position
	if Input.mouse_mode == Input.MOUSE_MODE_CAPTURED:
		click_position = get_viewport().get_visible_rect().get_center()
	var direction := camera.project_ray_normal(click_position)
	var origin := camera.project_ray_origin(click_position)
	var focused := pending_hit.shift_pressed
	pending_hit = null
	var ray := PhysicsRayQueryParameters3D.create(origin, origin + 100.0 * direction, TARGET_LAYER)
	var hit := get_world_3d().direct_space_state.intersect_ray(ray)
	if hit.is_empty():
		return

	if hit.collider == target:
		_fracture(hit.position, direction, focused)


func _fracture(contact: Vector3, direction: Vector3, focused: bool) -> void:
	var force := 7.0 if focused else 2.5
	if fracture_mode == FractureMode.PHYSICS:
		fragments = source.shatter(contact, direction, force, SEED_COUNT, RANDOM_SEED)
		if not fragments.is_empty():
			_clear_preview()
			target.freeze = true
			source_collider.disabled = true
			_update_status("%d rigid fragments" % fragments.size())
		return

	var pieces: Array[ArrayMesh]
	if fracture_mode == FractureMode.IMPACT:
		pieces = source.fracture_at(contact, direction, force, SEED_COUNT, RANDOM_SEED)
	else:
		pieces = source.fracture(SEED_COUNT, RANDOM_SEED)
	if pieces.is_empty():
		return

	_clear_preview()
	source.hide()
	for piece in pieces:
		var instance := MeshInstance3D.new()
		instance.mesh = piece
		instance.position = piece.get_aabb().get_center() * 0.34
		$TargetBody/Preview.add_child(instance)
	_update_status("%d fragments" % pieces.size())


func _clear_preview() -> void:
	for instance in $TargetBody/Preview.get_children():
		$TargetBody/Preview.remove_child(instance)
		instance.queue_free()


func _reset_target() -> void:
	_clear_preview()
	for fragment in fragments:
		fragment.queue_free()
	fragments.clear()
	source.show()
	target.transform = start_transform
	target.linear_velocity = Vector3.ZERO
	target.angular_velocity = Vector3.ZERO
	source_collider.disabled = false
	target.freeze = false
	target.sleeping = false


func _update_status(result := "") -> void:
	var modes := ["Uniform seeds", "Impact seeds", "Rigid-body fracture"]
	status.text = modes[fracture_mode]
	if not result.is_empty():
		status.text += " - " + result
