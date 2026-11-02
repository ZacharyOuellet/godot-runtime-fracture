extends DestructibleMesh

@onready var cutPlane: MeshInstance3D = $"../CutPlane";

var i = 1;

func _ready():
	var viewport: Viewport = get_viewport()
	viewport.debug_draw = Viewport.DEBUG_DRAW_WIREFRAME


func _process(_delta: float) -> void:
	if (i % 100 == 0):
		update_cut(cutPlane.position, cutPlane.basis.z)
	i += 1;
