extends RigidBody3D

signal floor_impact(point: Vector3, impulse: float, velocity: Vector3, spin: Vector3)

const BREAK_IMPULSE := 3.0

@export var floor: StaticBody3D

@onready var source: DestructibleMesh = $FractureTarget
@onready var source_collider: CollisionShape3D = $Shape

var previous_velocity := Vector3.ZERO
var previous_spin := Vector3.ZERO


func release() -> void:
	previous_velocity = linear_velocity
	previous_spin = angular_velocity
	freeze = false
	sleeping = false


func shatter_on_impact(point: Vector3, velocity: Vector3, spin: Vector3, cells: int, random_seed: int) -> Array[RigidBody3D]:
	var fragments := source.shatter(point, Vector3.UP, 0.0, cells, random_seed)
	if fragments.is_empty():
		return fragments

	freeze = true
	source_collider.disabled = true
	for fragment in fragments:
		var offset := fragment.global_position - global_position
		fragment.linear_velocity = velocity + spin.cross(offset)
		fragment.angular_velocity = spin
	return fragments


func _integrate_forces(state: PhysicsDirectBodyState3D) -> void:
	var strongest := -1
	var largest_squared := 0.0
	var total_impulse := Vector3.ZERO
	for index in state.get_contact_count():
		if state.get_contact_collider_object(index) != floor:
			continue
		var impulse := state.get_contact_impulse(index)
		total_impulse += impulse
		var magnitude_squared := impulse.length_squared()
		if magnitude_squared > largest_squared:
			strongest = index
			largest_squared = magnitude_squared

	var magnitude := total_impulse.length()
	if strongest >= 0 and magnitude > BREAK_IMPULSE:
		# The contact step has already changed the cube's motion.
		floor_impact.emit(state.get_contact_local_position(strongest), magnitude,
			previous_velocity, previous_spin)

	previous_velocity = state.linear_velocity
	previous_spin = state.angular_velocity
