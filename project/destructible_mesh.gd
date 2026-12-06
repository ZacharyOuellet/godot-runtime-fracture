extends DestructibleMesh

@onready var cut_planes: Node3D = $"../Planes"

func _ready():
	var viewport: Viewport = get_viewport()
	viewport.debug_draw = Viewport.DEBUG_DRAW_WIREFRAME


func _process(_delta: float) -> void:
	var planes: Array[Plane] = []
	for child in cut_planes.get_children():
		if child is Node3D:
			var transform: Transform3D = child.global_transform
			var normal := transform.basis.inverse().transposed().z.normalized()
			planes.append(Plane(normal, transform.origin))
	update_cuts(planes)
