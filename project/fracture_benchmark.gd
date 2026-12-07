extends "res://demo_scene.gd"

const RANDOM_SEED := 27
const SPACING := 3.0
const DROP_HEIGHT := 2.0
const TILT := deg_to_rad(8.0)
const CUBE_SCENE := preload("res://destructible_cube.tscn")
const ImpactBody := preload("res://fracture_impact_body.gd")

@onready var floor: StaticBody3D = $Floor
@onready var cubes: Node3D = $Cubes
@onready var slider: HSlider = $Controls/Panel/Rows/Count
@onready var count_label: Label = $Controls/Panel/Rows/CubeCount
@onready var seeds: HSlider = $Controls/Panel/Rows/Seeds
@onready var seeds_label: Label = $Controls/Panel/Rows/SeedCount
@onready var run_button: Button = $Controls/Panel/Rows/Run
@onready var results: Label = $Controls/Panel/Rows/Results

var bodies: Array[ImpactBody] = []
var impacts := 0
var fracture_usec := 0
var run_seed_count: int


func _ready() -> void:
	super._ready()
	_reset_demo()


func _set_cube_count(_value: float) -> void:
	_reset_demo()


func _set_seed_count(value: float) -> void:
	seeds_label.text = "Seeds per cube: %d" % int(value)


func _apply_cap_mode() -> void:
	for body in bodies:
		body.source.cap_triangulation = cap_mode


func _reset_demo() -> void:
	for child in cubes.get_children():
		cubes.remove_child(child)
		child.queue_free()
	bodies.clear()
	impacts = 0
	fracture_usec = 0

	var count := int(slider.value)
	var columns := ceili(sqrt(count))
	var rows := ceili(float(count) / columns)
	var center := Vector3(columns - 1, 0, rows - 1) / 2.0
	for index in count:
		var cube := CUBE_SCENE.instantiate() as RigidBody3D
		cube.set_script(ImpactBody)
		var body := cube as ImpactBody
		body.floor = floor
		body.freeze = true
		body.contact_monitor = true
		body.max_contacts_reported = 8
		var row := floori(float(index) / columns)
		body.position = SPACING * (Vector3(index % columns, 0, row) - center)
		body.position.y = DROP_HEIGHT + body.get_node("Shape").shape.size.y / 2.0
		var tilt_angle := index * TAU / 7.0
		body.rotation = Vector3(TILT * cos(tilt_angle), 0.0, TILT * sin(tilt_angle))
		body.floor_impact.connect(_on_floor_impact.bind(body, RANDOM_SEED + index), CONNECT_DEFERRED | CONNECT_ONE_SHOT)
		cubes.add_child(body)
		bodies.append(body)

	_apply_cap_mode()
	count_label.text = "Cubes: %d" % count
	_set_seed_count(seeds.value)
	seeds.editable = true
	cap_selector.disabled = false
	run_button.disabled = false
	results.text = ""


func _handle_scene_key(key: Key) -> bool:
	if key != KEY_2:
		return false
	_run_benchmark()
	return true


func _run_benchmark() -> void:
	if run_button.disabled:
		return
	run_seed_count = int(seeds.value)
	seeds.editable = false
	cap_selector.disabled = true
	run_button.disabled = true
	results.text = "Waiting for floor impacts…"
	for body in bodies:
		body.release()


func _on_floor_impact(point: Vector3, _impulse: float, velocity: Vector3, spin: Vector3, body: ImpactBody, random_seed: int) -> void:
	if not is_instance_valid(body) or body.get_parent() != cubes:
		return
	var start := Time.get_ticks_usec()
	body.shatter_on_impact(point, velocity, spin, run_seed_count, random_seed)
	fracture_usec += Time.get_ticks_usec() - start
	impacts += 1
	results.text = "%.2f ms total\n%.2f ms per impact" % [
		fracture_usec / 1000.0, fracture_usec / (1000.0 * impacts)
	]
