extends "res://demo_scene.gd"

const ImpactBody := preload("res://fracture_impact_body.gd")

@onready var target: ImpactBody = $TargetBody
@onready var source: DestructibleMesh = $TargetBody/FractureTarget
@onready var start_transform := target.transform
@onready var source_collider: CollisionShape3D = $TargetBody/Shape
@onready var cells: HSlider = $Controls/Panel/Rows/Cells
@onready var cell_count: Label = $Controls/Panel/Rows/CellCount
@onready var drop_height: HSlider = $Controls/Panel/Rows/DropHeight
@onready var height_label: Label = $Controls/Panel/Rows/HeightLabel
@onready var drop_button: Button = $Controls/Panel/Rows/Drop
@onready var linear_speed: SpinBox = $Controls/Panel/Rows/LinearSpeed
@onready var angular_speed: SpinBox = $Controls/Panel/Rows/AngularSpeed
@onready var concentration: HSlider = $Controls/Panel/Rows/Concentration
@onready var concentration_label: Label = $Controls/Panel/Rows/ConcentrationLabel
@onready var status: Label = $Controls/Panel/Rows/Status

var fragments: Array[RigidBody3D] = []
var impact_queued := false


func _ready() -> void:
	cap_mode = source.cap_triangulation
	super._ready()
	_set_cell_count(cells.value)
	_set_concentration(concentration.value)
	_reset_demo()


func _apply_cap_mode() -> void:
	source.cap_triangulation = cap_mode


func _set_cell_count(value: float) -> void:
	cell_count.text = "Cells: %d" % int(value)


func _set_drop_height(value: float) -> void:
	height_label.text = "Drop height: %.2f m" % value
	if not drop_button.disabled:
		target.position.y = start_transform.origin.y + value


func _set_concentration(value: float) -> void:
	var fraction := value / 100.0
	source.impact_focus = fraction
	source.impact_radius = lerpf(0.70, 0.05, fraction)
	concentration_label.text = "Concentration: %d%%" % int(value)


func _handle_scene_key(key: Key) -> bool:
	if key != KEY_2:
		return false
	_drop()
	return true


func _drop() -> void:
	if drop_button.disabled:
		return
	drop_button.disabled = true
	drop_height.editable = false
	status.text = "Impulse must exceed %.1f to fracture. R to reset." % ImpactBody.BREAK_IMPULSE
	target.release()
	target.linear_velocity = Vector3.RIGHT * linear_speed.value
	target.angular_velocity = Vector3.UP * angular_speed.value


func _on_floor_impact(point: Vector3, impulse: float, velocity: Vector3, spin: Vector3) -> void:
	if impact_queued or target.freeze or not fragments.is_empty():
		return
	impact_queued = true
	_fracture.call_deferred(point, impulse, velocity, spin)


func _fracture(point: Vector3, impulse: float, velocity: Vector3, spin: Vector3) -> void:
	if not impact_queued:
		return

	fragments = target.shatter_on_impact(point, velocity, spin, int(cells.value), randi())
	if fragments.is_empty():
		status.text = "Fracture failed. R to reset."
		return

	status.text = "%d rigid fragments · impulse %.2f" % [fragments.size(), impulse]


func _reset_demo() -> void:
	impact_queued = false
	for fragment in fragments:
		fragment.queue_free()
	fragments.clear()
	target.freeze = true
	source.show()
	target.transform = start_transform
	target.linear_velocity = Vector3.ZERO
	target.angular_velocity = Vector3.ZERO
	source_collider.disabled = false
	drop_button.disabled = false
	drop_height.editable = true
	_set_drop_height(drop_height.value)
	status.text = ""
