#include "destructible_mesh.h"
#include "mesh_utils.h"
#include "voronoi_fracture.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/error_macros.hpp>
#include <godot_cpp/core/property_info.hpp>
#include <godot_cpp/variant/variant.hpp>

void DestructibleMesh::_bind_methods() {
	godot::ClassDB::bind_method(godot::D_METHOD("update_cut", "plane_position", "plane_normal"), &DestructibleMesh::update_cut);
	godot::ClassDB::bind_method(godot::D_METHOD("update_cuts", "planes"), &DestructibleMesh::update_cuts);
	godot::ClassDB::bind_method(godot::D_METHOD("fracture", "seed_count", "random_seed"), &DestructibleMesh::fracture, DEFVAL(0));
	godot::ClassDB::bind_method(godot::D_METHOD("fracture_at", "world_position", "world_direction", "force", "seed_count", "random_seed"),
			&DestructibleMesh::fracture_at, DEFVAL(0));
	godot::ClassDB::bind_method(godot::D_METHOD("shatter", "world_position", "world_direction", "force", "seed_count", "random_seed"),
			&DestructibleMesh::shatter, DEFVAL(0));
	godot::ClassDB::bind_method(godot::D_METHOD("set_impact_focus", "focus"), &DestructibleMesh::set_impact_focus);
	godot::ClassDB::bind_method(godot::D_METHOD("get_impact_focus"), &DestructibleMesh::get_impact_focus);
	godot::ClassDB::bind_method(godot::D_METHOD("set_impact_directionality", "directionality"), &DestructibleMesh::set_impact_directionality);
	godot::ClassDB::bind_method(godot::D_METHOD("get_impact_directionality"), &DestructibleMesh::get_impact_directionality);
	godot::ClassDB::bind_method(godot::D_METHOD("set_interior_material", "material"), &DestructibleMesh::set_interior_material);
	godot::ClassDB::bind_method(godot::D_METHOD("get_interior_material"), &DestructibleMesh::get_interior_material);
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
	ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "impact_focus", godot::PROPERTY_HINT_RANGE, "0,1,0.01"),
			"set_impact_focus", "get_impact_focus");
	ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "impact_directionality", godot::PROPERTY_HINT_RANGE, "0,1,0.01"),
			"set_impact_directionality", "get_impact_directionality");
	ADD_PROPERTY(godot::PropertyInfo(godot::Variant::OBJECT, "interior_material", godot::PROPERTY_HINT_RESOURCE_TYPE, "Material"),
			"set_interior_material", "get_interior_material");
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

void DestructibleMesh::set_impact_focus(double p_focus) {
	ERR_FAIL_COND(!std::isfinite(p_focus));
	impact_focus = std::clamp(p_focus, 0.0, 1.0);
}

double DestructibleMesh::get_impact_focus() const {
	return impact_focus;
}

void DestructibleMesh::set_impact_directionality(double p_directionality) {
	ERR_FAIL_COND(!std::isfinite(p_directionality));
	impact_directionality = std::clamp(p_directionality, 0.0, 1.0);
}

double DestructibleMesh::get_impact_directionality() const {
	return impact_directionality;
}

void DestructibleMesh::set_interior_material(const godot::Ref<godot::Material> &p_material) {
	interior_material = p_material;
}

godot::Ref<godot::Material> DestructibleMesh::get_interior_material() const {
	return interior_material;
}

void DestructibleMesh::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			init_mesh();
		} break;
	}
}

void DestructibleMesh::init_mesh() {
	if (source_mesh.is_valid()) {
		return;
	}

	godot::RenderingServer::get_singleton()->set_debug_generate_wireframes(true);
	source_mesh = get_mesh();
	if (source_mesh.is_valid()) {
		MeshUtils::to_igl_mesh(source_mesh, original_V, original_F, &original_attributes);
		return;
	}
	MeshUtils::create_cube(original_V, original_F);
	original_attributes.resize(original_F.rows());
	source_mesh = MeshUtils::toArrayMesh(original_V, original_F, &original_attributes);
	set_mesh(source_mesh);
}

void DestructibleMesh::update_cut(const godot::Vector3 &p_plane_position, const godot::Vector3 &p_plane_normal) {
	if (original_F.rows() == 0) {
		return;
	}
	const godot::Plane plane(p_plane_normal, p_plane_normal.dot(p_plane_position));
	ERR_FAIL_COND_MSG(!plane.is_finite() || plane.normal == godot::Vector3(), "Cut planes must be finite and have a nonzero normal.");
	clip_with_plane(plane, get_global_transform(), original_V, original_F, original_attributes, V, F, attributes);
	display_mesh();
}

void DestructibleMesh::update_cuts(const godot::TypedArray<godot::Plane> &p_planes) {
	if (p_planes.is_empty()) {
		if (source_mesh.is_valid()) {
			set_mesh(source_mesh);
		}
		return;
	}
	if (original_F.rows() == 0) {
		return;
	}
	for (int64_t i = 0; i < p_planes.size(); ++i) {
		const godot::Plane plane = p_planes[i];
		ERR_FAIL_COND_MSG(!plane.is_finite() || plane.normal == godot::Vector3(), "Cut planes must be finite and have a nonzero normal.");
	}

	const godot::Transform3D transform = get_global_transform();
	const Eigen::MatrixX3d *vertices = &original_V;
	const Eigen::MatrixX3i *faces = &original_F;
	const MeshUtils::Attributes *face_attributes = &original_attributes;
	Eigen::MatrixX3d next_vertices;
	Eigen::MatrixX3i next_faces;
	MeshUtils::Attributes next_attributes;
	for (int64_t i = 0; i < p_planes.size() && faces->rows() > 0; ++i) {
		clip_with_plane(p_planes[i], transform, *vertices, *faces, *face_attributes, next_vertices, next_faces, next_attributes);
		V.swap(next_vertices);
		F.swap(next_faces);
		attributes.swap(next_attributes);
		vertices = &V;
		faces = &F;
		face_attributes = &attributes;
	}
	display_mesh();
}

void DestructibleMesh::clip_with_plane(const godot::Plane &p_plane, const godot::Transform3D &p_transform,
		const Eigen::MatrixX3d &p_vertices, const Eigen::MatrixX3i &p_faces,
		const MeshUtils::Attributes &p_attributes, Eigen::MatrixX3d &r_vertices,
		Eigen::MatrixX3i &r_faces, MeshUtils::Attributes &r_attributes) const {
	// Substitute world_position = basis * local_position + origin into n.dot(world_position) = d.
	const godot::Vector3 local_normal = p_transform.basis.xform_inv(p_plane.normal);
	const Eigen::RowVector3d normal(local_normal.x, local_normal.y, local_normal.z);
	const double distance = p_plane.d - p_plane.normal.dot(p_transform.origin);
	Eigen::RowVector3d position = Eigen::RowVector3d::Zero();
	if (normal.squaredNorm() > 0) {
		position = (distance / normal.squaredNorm()) * normal;
	}

	MeshUtils::cut_mesh_with_plane(p_vertices, p_faces, position, normal, r_vertices, r_faces,
			get_cap_strategy(), &p_attributes, &r_attributes);
}

const CapTriangulation::Strategy &DestructibleMesh::get_cap_strategy() const {
	const CapTriangulation::Strategy *const strategies[] = {
		&CapTriangulation::delaunay,
		&CapTriangulation::ear_clipping,
		&CapTriangulation::triangle_fan,
	};
	return *strategies[cap_triangulation];
}

godot::TypedArray<godot::ArrayMesh> DestructibleMesh::fracture(int p_seed_count, int64_t p_random_seed) const {
	return fracture_with_pattern(p_seed_count, p_random_seed, {});
}

godot::TypedArray<godot::ArrayMesh> DestructibleMesh::fracture_at(const godot::Vector3 &p_world_position,
		const godot::Vector3 &p_world_direction, double p_force, int p_seed_count, int64_t p_random_seed) const {
	const godot::TypedArray<godot::ArrayMesh> empty;
	ERR_FAIL_COND_V_MSG(!is_inside_tree(), empty, "The fracture source must be inside the scene tree.");
	ERR_FAIL_COND_V_MSG(!p_world_position.is_finite() || !p_world_direction.is_finite() || p_world_direction == godot::Vector3() ||
					!std::isfinite(p_force) || p_force < 0,
			empty, "An impact requires a finite position, nonzero direction and nonnegative force.");
	const godot::Transform3D transform = get_global_transform();
	ERR_FAIL_COND_V_MSG(!transform.is_finite() || transform.basis.determinant() == 0, empty, "The fracture source transform must be invertible.");
	const godot::Transform3D inverse = transform.affine_inverse();
	const godot::Vector3 contact = inverse.xform(p_world_position);
	const godot::Vector3 direction = inverse.basis.xform(p_world_direction);
	const VoronoiFracture::Point local_direction(direction.x, direction.y, direction.z);
	ERR_FAIL_COND_V_MSG(!contact.is_finite() || !local_direction.allFinite() || local_direction.squaredNorm() == 0,
			empty, "The impact could not be transformed into mesh-local space.");
	const VoronoiFracture::ImpactPattern pattern{
		{ contact.x, contact.y, contact.z }, local_direction.normalized(), p_force / (1.0 + p_force), impact_focus, impact_directionality
	};
	return fracture_with_pattern(p_seed_count, p_random_seed, pattern);
}

godot::TypedArray<godot::ArrayMesh> DestructibleMesh::fracture_with_pattern(int p_seed_count, int64_t p_random_seed,
		const VoronoiFracture::ImpactPattern &p_pattern) const {
	godot::TypedArray<godot::ArrayMesh> fragments;
	ERR_FAIL_COND_V_MSG(p_seed_count < 1 || p_seed_count > 128, fragments, "Seed count must be between 1 and 128.");
	VoronoiFracture::ConvexSource source(original_V, original_F);
	ERR_FAIL_COND_V_MSG(!source.prepare(), fragments, "Fracture requires a closed, outward-wound convex source mesh.");
	const auto seeds = VoronoiFracture::sample_seeds(source, p_seed_count, p_random_seed, p_pattern);
	ERR_FAIL_COND_V_MSG(seeds.size() != size_t(p_seed_count), fragments, "Could not sample distinct interior seeds.");

	double total_volume = 0;
	for (size_t index = 0; index < seeds.size(); ++index) {
		Eigen::MatrixX3d vertices;
		Eigen::MatrixX3i faces;
		MeshUtils::Attributes face_attributes;
		const auto build_cell = [&](const CapTriangulation::Strategy &strategy) {
			vertices = original_V;
			faces = original_F;
			face_attributes = original_attributes;
			Eigen::MatrixX3d next_vertices;
			Eigen::MatrixX3i next_faces;
			MeshUtils::Attributes next_attributes;
			const bool clipped = VoronoiFracture::clip_cell(seeds, index, [&](const Eigen::RowVector3d &position, const Eigen::RowVector3d &normal) {
				if (((vertices.rowwise() - position) * normal.transpose()).minCoeff() < -source.tolerance) {
					if (!MeshUtils::cut_mesh_with_plane(vertices, faces, position, normal, next_vertices, next_faces,
								strategy, &face_attributes, &next_attributes, source.tolerance)) {
						return false;
					}
					vertices.swap(next_vertices);
					faces.swap(next_faces);
					face_attributes.swap(next_attributes);
				}
				return faces.rows() > 0;
			});
			if (!clipped) {
				return 0.0;
			}
			VoronoiFracture::weld_output<godot::real_t>(vertices, faces, &face_attributes);
			return VoronoiFracture::closed_volume<godot::real_t>(vertices, faces);
		};
		double fragment_volume = build_cell(get_cap_strategy());
		if (fragment_volume <= 0 && cap_triangulation != CAP_DELAUNAY) {
			// A different choice of intermediate cap diagonals can avoid slivers.
			fragment_volume = build_cell(CapTriangulation::delaunay);
		}
		ERR_FAIL_COND_V_MSG(!(fragment_volume > 0), godot::TypedArray<godot::ArrayMesh>(), "A Voronoi cell failed to produce a closed fragment.");
		total_volume += fragment_volume;
		fragments.append(MeshUtils::toArrayMesh(vertices, faces, &face_attributes, source_mesh, interior_material));
	}
	ERR_FAIL_COND_V_MSG(std::abs(total_volume - source.volume) > source.volume * 1e-5,
			godot::TypedArray<godot::ArrayMesh>(), "Voronoi fragments did not conserve the source volume.");
	return fragments;
}

void DestructibleMesh::display_mesh() {
	set_mesh(MeshUtils::toArrayMesh(V, F, &attributes, source_mesh, interior_material));
}
