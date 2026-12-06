#include "destructible_mesh.h"
#include "mesh_utils.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/property_info.hpp>
#include <godot_cpp/variant/variant.hpp>

void DestructibleMesh::_bind_methods() {
	godot::ClassDB::bind_method(godot::D_METHOD("update_cut", "plane_position", "plane_normal"), &DestructibleMesh::update_cut);
	godot::ClassDB::bind_method(godot::D_METHOD("set_cap_triangulation", "mode"), &DestructibleMesh::set_cap_triangulation);
	godot::ClassDB::bind_method(godot::D_METHOD("get_cap_triangulation"), &DestructibleMesh::get_cap_triangulation);
	godot::ClassDB::bind_method(godot::D_METHOD("set_use_delaunay_caps", "enabled"), &DestructibleMesh::set_use_delaunay_caps);
	godot::ClassDB::bind_method(godot::D_METHOD("get_use_delaunay_caps"), &DestructibleMesh::get_use_delaunay_caps);
	BIND_ENUM_CONSTANT(CAP_DELAUNAY);
	BIND_ENUM_CONSTANT(CAP_EAR_CLIPPING);
	BIND_ENUM_CONSTANT(CAP_TRIANGLE_FAN);
	ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "cap_triangulation", godot::PROPERTY_HINT_ENUM, "Delaunay,Ear Clipping,Triangle Fan"),
				 "set_cap_triangulation", "get_cap_triangulation");
	ADD_PROPERTY(godot::PropertyInfo(godot::Variant::BOOL, "use_delaunay_caps", godot::PROPERTY_HINT_NONE, "", godot::PROPERTY_USAGE_NONE),
				 "set_use_delaunay_caps", "get_use_delaunay_caps");
}

void DestructibleMesh::set_cap_triangulation(CapTriangulationMode p_mode) {
	switch (p_mode) {
		case CAP_DELAUNAY:
		case CAP_EAR_CLIPPING:
		case CAP_TRIANGLE_FAN:
			cap_triangulation = p_mode;
			break;
	}
}

DestructibleMesh::CapTriangulationMode DestructibleMesh::get_cap_triangulation() const {
	return cap_triangulation;
}

void DestructibleMesh::set_use_delaunay_caps(bool p_enabled) {
	set_cap_triangulation(p_enabled ? CAP_DELAUNAY : CAP_EAR_CLIPPING);
}

bool DestructibleMesh::get_use_delaunay_caps() const {
	return cap_triangulation == CAP_DELAUNAY;
}

void DestructibleMesh::_ready() {
	MeshInstance3D::_ready();
	bool meshLoaded = MeshUtils::to_igl_mesh(get_mesh(), original_V, original_F);
	if (!meshLoaded) {
		MeshUtils::create_cube(original_V, original_F);
	}
	V = original_V;
	F = original_F;
	display_mesh();
}

void DestructibleMesh::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			init_mesh();
		} break;
	}
}

void DestructibleMesh::init_mesh() {
	if (initialized) {
		return;
	}
	initialized = true;

	bool meshLoaded = MeshUtils::to_igl_mesh(get_mesh(), original_V, original_F);
	if (!meshLoaded) {
		MeshUtils::create_cube(original_V, original_F);
	}
	V = original_V;
	F = original_F;
	display_mesh();
}

void DestructibleMesh::update_cut(const godot::Vector3 &p_plane_position, const godot::Vector3 &p_plane_normal) {
	// Position: full inverse (handles translation, rotation, and scale).
	const godot::Transform3D global_xform = get_global_transform();
	const godot::Vector3 local_position = global_xform.affine_inverse().xform(p_plane_position);

	// Normal: planes transform with the transpose of the basis (B^T * n).
	// This stays correct under non-uniform scale and equals the inverse for pure rotations.
	godot::Vector3 local_normal = global_xform.basis.xform_inv(p_plane_normal);
	local_normal.normalize();

	const CapTriangulation::Strategy *const strategies[] = {
		&CapTriangulation::delaunay,
		&CapTriangulation::ear_clipping,
		&CapTriangulation::triangle_fan,
	};
	MeshUtils::cut_mesh_with_plane(original_V, original_F,
								   Eigen::RowVector3d(local_position.x, local_position.y, local_position.z),
								   Eigen::RowVector3d(local_normal.x, local_normal.y, local_normal.z),
								   V, F, *strategies[cap_triangulation]);

	display_mesh();
}

void DestructibleMesh::display_mesh() {
	set_mesh(MeshUtils::toArrayMesh(V, F));
}
