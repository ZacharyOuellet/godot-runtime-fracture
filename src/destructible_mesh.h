#pragma once

#include "Eigen/Dense"
#include "godot_cpp/classes/array_mesh.hpp"
#include "godot_cpp/classes/mesh_instance3d.hpp"
#include "godot_cpp/variant/plane.hpp"
#include "godot_cpp/variant/typed_array.hpp"

namespace CapTriangulation {
class Strategy;
}

class DestructibleMesh : public godot::MeshInstance3D {
	GDCLASS(DestructibleMesh, godot::MeshInstance3D)

public:
	enum CapTriangulationMode {
		CAP_DELAUNAY,
		CAP_EAR_CLIPPING,
		CAP_TRIANGLE_FAN,
	};

private:
	// in destructible_mesh.h
	godot::Ref<godot::ArrayMesh> display_array_mesh;

	Eigen::MatrixX3d original_V;
	Eigen::MatrixX3i original_F;
	Eigen::MatrixX3d V;
	Eigen::MatrixX3i F;

	bool initialized = false;
	CapTriangulationMode cap_triangulation = CAP_DELAUNAY;

	void init_mesh();
	void display_mesh();
	const CapTriangulation::Strategy &get_cap_strategy() const;
	void clip_with_plane(const godot::Plane &p_plane, const godot::Transform3D &p_transform,
			const Eigen::MatrixX3d &p_vertices, const Eigen::MatrixX3i &p_faces,
			Eigen::MatrixX3d &r_vertices, Eigen::MatrixX3i &r_faces) const;

protected:
	static void _bind_methods();
	void _notification(int p_what);

public:
	DestructibleMesh() = default;
	~DestructibleMesh() override = default;
	virtual void _ready() override;

	void set_cap_triangulation(CapTriangulationMode p_mode);
	CapTriangulationMode get_cap_triangulation() const;
	void set_use_delaunay_caps(bool p_enabled);
	bool get_use_delaunay_caps() const;

	virtual void update_cut(const godot::Vector3 &p_plane_position, const godot::Vector3 &p_plane_normal);
	void update_cuts(const godot::TypedArray<godot::Plane> &p_planes);
	godot::TypedArray<godot::ArrayMesh> fracture(int p_seed_count, int64_t p_random_seed = 0) const;
};

VARIANT_ENUM_CAST(DestructibleMesh::CapTriangulationMode);
