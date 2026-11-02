extends MeshInstance3D

@export var amplitude: float = 10;
@export var speed: float = 0.1
@export var stop: bool = false;

func _process(_delta: float) -> void:
	if !stop:
		position.y = amplitude * sin(Time.get_ticks_msec() * speed / 1000 / (2 * PI))
