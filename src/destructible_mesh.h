#pragma once

#include "Eigen/Dense"
#include "godot_cpp/classes/array_mesh.hpp"
#include "godot_cpp/classes/material.hpp"
#include "godot_cpp/classes/mesh_instance3d.hpp"
#include "godot_cpp/classes/rigid_body3d.hpp"
#include "godot_cpp/core/object_id.hpp"
#include "godot_cpp/variant/plane.hpp"
#include "godot_cpp/variant/typed_array.hpp"
#include "mesh_attributes.h"
#include <vector>

namespace CapTriangulation {
class Strategy;
}

namespace VoronoiFracture {
struct ImpactPattern;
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
	godot::Ref<godot::Mesh> source_mesh;
	godot::Ref<godot::Material> interior_material;

	Eigen::MatrixX3d original_V;
	Eigen::MatrixX3i original_F;
	MeshUtils::Attributes original_attributes;
	Eigen::MatrixX3d V;
	Eigen::MatrixX3i F;
	MeshUtils::Attributes attributes;

	CapTriangulationMode cap_triangulation = CAP_DELAUNAY;
	double impact_focus = 0.8;
	double impact_directionality = 0.45;
	std::vector<godot::ObjectID> fragment_ids;

	void init_mesh();
	void display_mesh();
	const CapTriangulation::Strategy &get_cap_strategy() const;
	godot::TypedArray<godot::ArrayMesh> fracture_with_pattern(int p_seed_count, int64_t p_random_seed,
			const VoronoiFracture::ImpactPattern &p_pattern) const;
	void clip_with_plane(const godot::Plane &p_plane, const godot::Transform3D &p_transform,
			const Eigen::MatrixX3d &p_vertices, const Eigen::MatrixX3i &p_faces,
			const MeshUtils::Attributes &p_attributes, Eigen::MatrixX3d &r_vertices,
			Eigen::MatrixX3i &r_faces, MeshUtils::Attributes &r_attributes) const;

protected:
	static void _bind_methods();
	void _notification(int p_what);

public:
	DestructibleMesh() = default;
	~DestructibleMesh() override = default;

	void set_cap_triangulation(CapTriangulationMode p_mode);
	CapTriangulationMode get_cap_triangulation() const;
	void set_use_delaunay_caps(bool p_enabled);
	bool get_use_delaunay_caps() const;
	void set_impact_focus(double p_focus);
	double get_impact_focus() const;
	void set_impact_directionality(double p_directionality);
	double get_impact_directionality() const;
	void set_interior_material(const godot::Ref<godot::Material> &p_material);
	godot::Ref<godot::Material> get_interior_material() const;

	virtual void update_cut(const godot::Vector3 &p_plane_position, const godot::Vector3 &p_plane_normal);
	void update_cuts(const godot::TypedArray<godot::Plane> &p_planes);
	godot::TypedArray<godot::ArrayMesh> fracture(int p_seed_count, int64_t p_random_seed = 0) const;
	godot::TypedArray<godot::ArrayMesh> fracture_at(const godot::Vector3 &p_world_position,
			const godot::Vector3 &p_world_direction, double p_force, int p_seed_count, int64_t p_random_seed = 0) const;
	godot::TypedArray<godot::RigidBody3D> shatter(const godot::Vector3 &p_world_position,
			const godot::Vector3 &p_world_direction, double p_force, int p_seed_count, int64_t p_random_seed = 0);
};

VARIANT_ENUM_CAST(DestructibleMesh::CapTriangulationMode);
