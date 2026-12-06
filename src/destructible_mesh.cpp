#include "destructible_mesh.h"
#include "mesh_utils.h"
#include "voronoi_fracture.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/error_macros.hpp>
#include <godot_cpp/core/property_info.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <limits>

using namespace godot;

void DestructibleMesh::_bind_methods() {
	ClassDB::bind_method(D_METHOD("update_cut", "plane_position", "plane_normal"), &DestructibleMesh::update_cut);
	ClassDB::bind_method(D_METHOD("update_cuts", "planes"), &DestructibleMesh::update_cuts);
	ClassDB::bind_method(D_METHOD("fracture", "seed_count", "random_seed"), &DestructibleMesh::fracture, DEFVAL(0));
	ClassDB::bind_method(D_METHOD("fracture_at", "world_position", "world_direction", "force", "seed_count", "random_seed"),
						 &DestructibleMesh::fracture_at, DEFVAL(0));
	ClassDB::bind_method(D_METHOD("shatter", "world_position", "world_direction", "force", "seed_count", "random_seed"),
						 &DestructibleMesh::shatter, DEFVAL(0));
	ClassDB::bind_method(D_METHOD("set_impact_focus", "focus"), &DestructibleMesh::set_impact_focus);
	ClassDB::bind_method(D_METHOD("get_impact_focus"), &DestructibleMesh::get_impact_focus);
	ClassDB::bind_method(D_METHOD("set_impact_directionality", "directionality"), &DestructibleMesh::set_impact_directionality);
	ClassDB::bind_method(D_METHOD("get_impact_directionality"), &DestructibleMesh::get_impact_directionality);
	ClassDB::bind_method(D_METHOD("set_interior_material", "material"), &DestructibleMesh::set_interior_material);
	ClassDB::bind_method(D_METHOD("get_interior_material"), &DestructibleMesh::get_interior_material);
	ClassDB::bind_method(D_METHOD("set_cap_triangulation", "mode"), &DestructibleMesh::set_cap_triangulation);
	ClassDB::bind_method(D_METHOD("get_cap_triangulation"), &DestructibleMesh::get_cap_triangulation);
	ClassDB::bind_method(D_METHOD("set_use_delaunay_caps", "enabled"), &DestructibleMesh::set_use_delaunay_caps);
	ClassDB::bind_method(D_METHOD("get_use_delaunay_caps"), &DestructibleMesh::get_use_delaunay_caps);
	BIND_ENUM_CONSTANT(CAP_DELAUNAY);
	BIND_ENUM_CONSTANT(CAP_EAR_CLIPPING);
	BIND_ENUM_CONSTANT(CAP_TRIANGLE_FAN);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "cap_triangulation", PROPERTY_HINT_ENUM, "Delaunay,Ear Clipping,Triangle Fan"),
				 "set_cap_triangulation", "get_cap_triangulation");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "use_delaunay_caps", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NONE),
				 "set_use_delaunay_caps", "get_use_delaunay_caps");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "impact_focus", PROPERTY_HINT_RANGE, "0,1,0.01"),
				 "set_impact_focus", "get_impact_focus");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "impact_directionality", PROPERTY_HINT_RANGE, "0,1,0.01"),
				 "set_impact_directionality", "get_impact_directionality");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "interior_material", PROPERTY_HINT_RESOURCE_TYPE, "Material"),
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

void DestructibleMesh::set_interior_material(const Ref<Material> &p_material) {
	interior_material = p_material;
}

Ref<Material> DestructibleMesh::get_interior_material() const {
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

	RenderingServer::get_singleton()->set_debug_generate_wireframes(true);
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

void DestructibleMesh::update_cut(const Vector3 &p_plane_position, const Vector3 &p_plane_normal) {
	TypedArray<Plane> planes;
	planes.append(Plane(p_plane_normal, p_plane_normal.dot(p_plane_position)));
	update_cuts(planes);
}

void DestructibleMesh::update_cuts(const TypedArray<Plane> &p_planes) {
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
		const Plane plane = p_planes[i];
		ERR_FAIL_COND_MSG(!plane.is_finite() || plane.normal == Vector3(), "Cut planes must be finite and have a nonzero normal.");
	}

	const Transform3D transform = get_global_transform();
	Eigen::MatrixX3d vertices = original_V;
	Eigen::MatrixX3i faces = original_F;
	MeshUtils::Attributes attributes = original_attributes;
	Eigen::MatrixX3d next_vertices;
	Eigen::MatrixX3i next_faces;
	MeshUtils::Attributes next_attributes;
	for (int64_t i = 0; i < p_planes.size() && faces.rows() > 0; ++i) {
		clip_with_plane(p_planes[i], transform, vertices, faces, attributes, next_vertices, next_faces, next_attributes);
		vertices.swap(next_vertices);
		faces.swap(next_faces);
		attributes.swap(next_attributes);
	}
	set_mesh(MeshUtils::toArrayMesh(vertices, faces, &attributes, source_mesh, interior_material));
}

void DestructibleMesh::clip_with_plane(const Plane &p_plane, const Transform3D &p_transform,
									   const Eigen::MatrixX3d &p_vertices, const Eigen::MatrixX3i &p_faces,
									   const MeshUtils::Attributes &p_attributes, Eigen::MatrixX3d &r_vertices,
									   Eigen::MatrixX3i &r_faces, MeshUtils::Attributes &r_attributes) const {
	// Substitute world_position = basis * local_position + origin into n.dot(world_position) = d.
	const Vector3 local_normal = p_transform.basis.xform_inv(p_plane.normal);
	const Eigen::RowVector3d normal(local_normal.x, local_normal.y, local_normal.z);
	const double distance = p_plane.d - p_plane.normal.dot(p_transform.origin);
	Eigen::RowVector3d position = Eigen::RowVector3d::Zero();
	if (normal.squaredNorm() > 0) {
		position = (distance / normal.squaredNorm()) * normal;
	}

	MeshUtils::cut_mesh_with_plane(p_vertices, p_faces, position, normal, r_vertices, r_faces,
								   get_cap_strategy(), &p_attributes, &r_attributes);
}

const CapStrategy &DestructibleMesh::get_cap_strategy() const {
	const CapStrategy *const strategies[] = {
		&delaunay_cap,
		&ear_clipping_cap,
		&triangle_fan_cap,
	};
	return *strategies[cap_triangulation];
}

TypedArray<ArrayMesh> DestructibleMesh::fracture(int p_seed_count, int64_t p_random_seed) const {
	return fracture_with_pattern(p_seed_count, p_random_seed, {});
}

TypedArray<ArrayMesh> DestructibleMesh::fracture_at(const Vector3 &p_world_position,
													const Vector3 &p_world_direction, double p_force, int p_seed_count, int64_t p_random_seed) const {
	const TypedArray<ArrayMesh> empty;
	ERR_FAIL_COND_V_MSG(!is_inside_tree(), empty, "The fracture source must be inside the scene tree.");
	ERR_FAIL_COND_V_MSG(!p_world_position.is_finite() || !p_world_direction.is_finite() || p_world_direction == Vector3() ||
								!std::isfinite(p_force) || p_force < 0,
						empty, "An impact requires a finite position, nonzero direction and nonnegative force.");
	const Transform3D transform = get_global_transform();
	ERR_FAIL_COND_V_MSG(!transform.is_finite() || transform.basis.determinant() == 0, empty, "The fracture source transform must be invertible.");
	const Transform3D inverse = transform.affine_inverse();
	const Vector3 contact = inverse.xform(p_world_position);
	const Vector3 direction = inverse.basis.xform(p_world_direction);
	const Eigen::RowVector3d local_direction(direction.x, direction.y, direction.z);
	ERR_FAIL_COND_V_MSG(!contact.is_finite() || !local_direction.allFinite() || local_direction.squaredNorm() == 0,
						empty, "The impact could not be transformed into mesh-local space.");
	const ImpactPattern pattern{
		{ contact.x, contact.y, contact.z }, local_direction.normalized(), p_force / (1.0 + p_force), impact_focus, impact_directionality
	};
	return fracture_with_pattern(p_seed_count, p_random_seed, pattern);
}

TypedArray<ArrayMesh> DestructibleMesh::fracture_with_pattern(int p_seed_count, int64_t p_random_seed,
															  const ImpactPattern &p_pattern) const {
	TypedArray<ArrayMesh> fragments;
	ERR_FAIL_COND_V_MSG(p_seed_count < 1 || p_seed_count > 128, fragments, "Seed count must be between 1 and 128.");
	ConvexSource source(original_V, original_F);
	ERR_FAIL_COND_V_MSG(!source.prepare(), fragments, "Could not prepare the source mesh for fracture.");
	const auto seeds = sample_seeds(source, p_seed_count, p_random_seed, p_pattern);
	ERR_FAIL_COND_V_MSG(seeds.size() != size_t(p_seed_count), fragments, "Could not sample distinct interior seeds.");

	double total_volume = 0;
	for (size_t index = 0; index < seeds.size(); ++index) {
		Eigen::MatrixX3d vertices;
		Eigen::MatrixX3i faces;
		MeshUtils::Attributes face_attributes;
		const auto build_cell = [&](const CapStrategy &strategy) {
			vertices = original_V;
			faces = original_F;
			face_attributes = original_attributes;
			Eigen::MatrixX3d next_vertices;
			Eigen::MatrixX3i next_faces;
			MeshUtils::Attributes next_attributes;
			const Eigen::RowVector3d &seed = seeds[index];
			const double unbounded = std::numeric_limits<double>::infinity();
			double cutoff_squared = unbounded;
			for (size_t neighbor : nearest_seeds(seeds, index)) {
				if (neighbor == index) {
					continue;
				}
				const Eigen::RowVector3d delta = seed - seeds[neighbor];
				if (delta.squaredNorm() > cutoff_squared) {
					break;
				}
				const Eigen::RowVector3d midpoint = 0.5 * (seed + seeds[neighbor]);
				const Eigen::RowVector3d normal = delta.normalized();
				if (((vertices.rowwise() - midpoint) * normal.transpose()).minCoeff() >= -source.tolerance) {
					if (cutoff_squared == unbounded) {
						// A bisector farther than the cell radius cannot cut it.
						// Wait until a skipped cut to measure the radius.
						const double radius = std::sqrt((vertices.rowwise() - seed).rowwise().squaredNorm().maxCoeff());
						const double cutoff = 2.0 * (radius + source.tolerance);
						cutoff_squared = cutoff * cutoff;
					}
					continue;
				}
				if (!MeshUtils::cut_mesh_with_plane(vertices, faces, midpoint, normal, next_vertices, next_faces,
													strategy, &face_attributes, &next_attributes, source.tolerance) ||
					next_faces.rows() == 0) {
					return 0.0;
				}
				vertices.swap(next_vertices);
				faces.swap(next_faces);
				face_attributes.swap(next_attributes);
				cutoff_squared = unbounded;
			}
			weld_output<real_t>(vertices, faces, &face_attributes);
			return closed_volume<real_t>(vertices, faces);
		};
		double fragment_volume = build_cell(get_cap_strategy());
		if (fragment_volume <= 0 && cap_triangulation != CAP_DELAUNAY) {
			// A different choice of intermediate cap diagonals can avoid slivers.
			fragment_volume = build_cell(delaunay_cap);
		}
		ERR_FAIL_COND_V_MSG(!(fragment_volume > 0), TypedArray<ArrayMesh>(), "A Voronoi cell failed to produce a closed fragment.");
		total_volume += fragment_volume;
		fragments.append(MeshUtils::toArrayMesh(vertices, faces, &face_attributes, source_mesh, interior_material));
	}
	ERR_FAIL_COND_V_MSG(std::abs(total_volume - source.volume) > source.volume * 1e-5,
						TypedArray<ArrayMesh>(), "Voronoi fragments did not conserve the source volume.");
	return fragments;
}
