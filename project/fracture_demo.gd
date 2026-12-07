extends "res://demo_scene.gd"

const TARGET_LAYER := 2

@onready var target: RigidBody3D = $TargetBody
@onready var source: DestructibleMesh = $TargetBody/FractureTarget
@onready var start_transform := target.transform
@onready var source_collider: CollisionShape3D = $TargetBody/Shape
@onready var cells: HSlider = $Controls/Panel/Rows/Cells
@onready var cell_count: Label = $Controls/Panel/Rows/CellCount
@onready var force_slider: HSlider = $Controls/Panel/Rows/Force
@onready var force_label: Label = $Controls/Panel/Rows/ForceLabel
@onready var concentration: HSlider = $Controls/Panel/Rows/Concentration
@onready var concentration_label: Label = $Controls/Panel/Rows/ConcentrationLabel
@onready var status: Label = $Controls/Panel/Rows/Status

var fragments: Array[RigidBody3D] = []
var pending_hit: InputEventMouseButton


func _ready() -> void:
	super._ready()
	_set_cell_count(cells.value)
	_set_force(force_slider.value)
	_set_concentration(concentration.value)


func _set_cell_count(value: float) -> void:
	cell_count.text = "Cells: %d" % int(value)


func _set_force(value: float) -> void:
	force_label.text = "Launch speed: %.1f" % value


func _set_concentration(value: float) -> void:
	var fraction := value / 100.0
	source.impact_focus = fraction
	source.impact_radius = lerpf(0.70, 0.05, fraction)
	concentration_label.text = "Concentration: %d%%" % int(value)


func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT:
		pending_hit = event


func _physics_process(_delta: float) -> void:
	if pending_hit == null:
		return

	var camera := get_viewport().get_camera_3d()
	var click_position := pending_hit.position
	if Input.mouse_mode == Input.MOUSE_MODE_CAPTURED:
		click_position = get_viewport().get_visible_rect().get_center()
	var direction := camera.project_ray_normal(click_position)
	var origin := camera.project_ray_origin(click_position)
	pending_hit = null
	var ray := PhysicsRayQueryParameters3D.create(origin, origin + 100.0 * direction, TARGET_LAYER)
	var hit := get_world_3d().direct_space_state.intersect_ray(ray)
	if hit.is_empty():
		return

	if hit.collider == target:
		_fracture(hit.position, direction)


func _fracture(contact: Vector3, direction: Vector3) -> void:
	fragments = source.shatter(contact, direction, force_slider.value, int(cells.value), randi())
	if fragments.is_empty():
		status.text = "Fracture failed. Click to try again."
		return

	target.freeze = true
	source_collider.disabled = true
	status.text = "%d rigid fragments" % fragments.size()


func _reset_demo() -> void:
	pending_hit = null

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
	status.text = ""
