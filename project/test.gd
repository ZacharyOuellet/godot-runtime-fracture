extends MeshInstance3D

var frame := 0


func _ready() -> void:
	mesh = _make_mesh(1.0)


func _process(_delta: float) -> void:
	frame += 1
	if frame == 100:
		# Replace the mesh with a brand-new ArrayMesh, like display_mesh() does.
		mesh = _make_mesh(1.5)


func _make_mesh(s: float) -> ArrayMesh:
	# Same layout as toArrayMesh(): positions, normals and indices only.
	var verts := PackedVector3Array([
		Vector3(-s, -s, 0),
		Vector3(0, s, 0),
		Vector3(s, -s, 0),
	])
	var normals := PackedVector3Array([Vector3.BACK, Vector3.BACK, Vector3.BACK])
	var indices := PackedInt32Array([0, 1, 2])

	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_NORMAL] = normals
	arrays[Mesh.ARRAY_INDEX] = indices

	var m := ArrayMesh.new()
	m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return m
