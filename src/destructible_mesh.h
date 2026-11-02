#pragma once

#include "Eigen/Dense"
#include "godot_cpp/classes/mesh_instance3d.hpp"
class DestructibleMesh : public godot::MeshInstance3D {
	GDCLASS(DestructibleMesh, godot::MeshInstance3D)

private:
	// in destructible_mesh.h
	godot::Ref<godot::ArrayMesh> display_array_mesh;

	Eigen::MatrixX3d original_V;
	Eigen::MatrixX3i original_F;
	Eigen::MatrixX3d V;
	Eigen::MatrixX3i F;

	bool initialized = false;

	void init_mesh();
	void display_mesh();

protected:
	static void _bind_methods();
	void _notification(int p_what);

public:
	DestructibleMesh() = default;
	~DestructibleMesh() override = default;
	virtual void _ready() override;

	virtual void update_cut(const godot::Vector3 &p_plane_position, const godot::Vector3 &p_plane_normal);
};
