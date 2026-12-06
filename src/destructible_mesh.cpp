#include "destructible_mesh.h"
#include "mesh_utils.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/error_macros.hpp>
#include <godot_cpp/core/property_info.hpp>
#include <godot_cpp/variant/variant.hpp>

void DestructibleMesh::_bind_methods() {
	godot::ClassDB::bind_method(godot::D_METHOD("update_cut", "plane_position", "plane_normal"), &DestructibleMesh::update_cut);
	godot::ClassDB::bind_method(godot::D_METHOD("update_cuts", "planes"), &DestructibleMesh::update_cuts);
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
	clip_with_plane(godot::Plane(p_plane_normal, p_plane_normal.dot(p_plane_position)),
					get_global_transform(), original_V, original_F, V, F);
	display_mesh();
}

void DestructibleMesh::update_cuts(const godot::TypedArray<godot::Plane> &p_planes) {
	for (int64_t i = 0; i < p_planes.size(); ++i) {
		const godot::Plane plane = p_planes[i];
		ERR_FAIL_COND_MSG(!plane.is_finite() || plane.normal == godot::Vector3(), "Cut planes must be finite and have a nonzero normal.");
	}

	const godot::Transform3D transform = get_global_transform();
	const Eigen::MatrixX3d *vertices = &original_V;
	const Eigen::MatrixX3i *faces = &original_F;
	Eigen::MatrixX3d next_vertices;
	Eigen::MatrixX3i next_faces;
	for (int64_t i = 0; i < p_planes.size() && faces->rows() > 0; ++i) {
		clip_with_plane(p_planes[i], transform, *vertices, *faces, next_vertices, next_faces);
		V.swap(next_vertices);
		F.swap(next_faces);
		vertices = &V;
		faces = &F;
	}
	if (vertices == &original_V) {
		V = original_V;
		F = original_F;
	}
	display_mesh();
}

void DestructibleMesh::clip_with_plane(const godot::Plane &p_plane, const godot::Transform3D &p_transform,
									   const Eigen::MatrixX3d &p_vertices, const Eigen::MatrixX3i &p_faces,
									   Eigen::MatrixX3d &r_vertices, Eigen::MatrixX3i &r_faces) const {
	// Substitute world_position = basis * local_position + origin into n.dot(world_position) = d.
	const godot::Vector3 local_normal = p_transform.basis.xform_inv(p_plane.normal);
	const Eigen::RowVector3d normal(local_normal.x, local_normal.y, local_normal.z);
	const double distance = p_plane.d - p_plane.normal.dot(p_transform.origin);
	Eigen::RowVector3d position = Eigen::RowVector3d::Zero();
	if (normal.squaredNorm() > 0) {
		position = (distance / normal.squaredNorm()) * normal;
	}

	const CapTriangulation::Strategy *const strategies[] = {
		&CapTriangulation::delaunay,
		&CapTriangulation::ear_clipping,
		&CapTriangulation::triangle_fan,
	};
	MeshUtils::cut_mesh_with_plane(p_vertices, p_faces, position, normal,
								   r_vertices, r_faces, *strategies[cap_triangulation]);
}

void DestructibleMesh::display_mesh() {
	set_mesh(MeshUtils::toArrayMesh(V, F));
}
