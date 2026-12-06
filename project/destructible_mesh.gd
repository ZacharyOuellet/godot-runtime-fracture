extends DestructibleMesh

@export_file("*.obj") var optional_mesh_path: String
@onready var cut_planes: Node3D = $"../Planes"

func _enter_tree() -> void:
	if optional_mesh_path.is_empty():
		return
	# The optional OBJ's import metadata can exist in a clean checkout even
	# when neither the source nor the imported mesh is available.
	var metadata := ConfigFile.new()
	if metadata.load(optional_mesh_path + ".import") == OK:
		var imported_path: String = metadata.get_value("remap", "path", "")
		if not imported_path.is_empty() and FileAccess.file_exists(imported_path):
			var imported_mesh := load(optional_mesh_path) as ArrayMesh
			if imported_mesh != null:
				mesh = imported_mesh
				return
	hide()


func _ready() -> void:
	if not visible and not optional_mesh_path.is_empty():
		set_process(false)


func _process(_delta: float) -> void:
	var planes: Array[Plane] = []
	for child in cut_planes.get_children():
		if child is Node3D:
			var transform: Transform3D = child.global_transform
			var normal := transform.basis.inverse().transposed().z.normalized()
			planes.append(Plane(normal, transform.origin))
	update_cuts(planes)
