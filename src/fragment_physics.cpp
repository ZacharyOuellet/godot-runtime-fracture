#include "destructible_mesh.h"

#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/convex_polygon_shape3d.hpp>
#include <godot_cpp/core/error_macros.hpp>
#include <godot_cpp/core/object.hpp>

#include <limits>

godot::TypedArray<godot::RigidBody3D> DestructibleMesh::shatter(const godot::Vector3 &p_world_position,
																const godot::Vector3 &p_world_direction, double p_force, int p_seed_count, int64_t p_random_seed) {
	using namespace godot;
	TypedArray<RigidBody3D> bodies;
	Node *parent = get_parent();
	ERR_FAIL_COND_V_MSG(!is_inside_tree() || parent == nullptr, bodies, "Shatter requires a source with a parent in the scene tree.");
	ERR_FAIL_COND_V_MSG(p_force > std::numeric_limits<real_t>::max(), bodies, "Impact force exceeds the physics precision.");
	for (ObjectID id : fragment_ids) {
		ERR_FAIL_COND_V_MSG(ObjectDB::get_instance(id) != nullptr, bodies, "Free the previous fragment bodies before shattering this source again.");
	}
	const TypedArray<ArrayMesh> meshes = fracture_at(p_world_position, p_world_direction, p_force, p_seed_count, p_random_seed);
	if (meshes.is_empty()) {
		return bodies;
	}

	const Transform3D source_transform = get_global_transform();
	const Vector3 direction = p_world_direction.normalized();
	struct FragmentShape {
		Ref<ConvexPolygonShape3D> collider;
		Vector3 local_center;
		Vector3 world_center;
	};
	std::vector<FragmentShape> shapes;
	shapes.reserve(meshes.size());
	for (int64_t i = 0; i < meshes.size(); ++i) {
		const Ref<ArrayMesh> mesh = meshes[i];
		PackedVector3Array faces;
		for (int32_t surface = 0; surface < mesh->get_surface_count(); ++surface) {
			// Fracture output has one vertex per triangle corner. Reading the
			// buffers directly keeps collision positions at render precision.
			const Array arrays = mesh->surface_get_arrays(surface);
			const PackedVector3Array vertices = arrays[Mesh::ARRAY_VERTEX];
			faces.append_array(vertices);
		}
		const Vector3 center = mesh->get_aabb().get_center();
		PackedVector3Array points;
		points.resize(faces.size());
		// Bake the entire source basis into the collider. Physics bodies keep
		// an unscaled basis, even if the source has inherited shear or scale.
		for (int64_t j = 0; j < faces.size(); ++j) {
			const Vector3 point = source_transform.basis.xform(faces[j] - center);
			ERR_FAIL_COND_V_MSG(!point.is_finite(), bodies, "Fragment collision points exceed the physics precision.");
			points.set(j, point);
		}
		const Vector3 world_center = source_transform.xform(center);
		ERR_FAIL_COND_V_MSG(!world_center.is_finite(), bodies, "Fragment position exceeds the physics precision.");
		Ref<ConvexPolygonShape3D> collider;
		collider.instantiate();
		collider->set_points(points);
		shapes.push_back({ collider, center, world_center });
	}

	fragment_ids.clear();
	for (int64_t i = 0; i < meshes.size(); ++i) {
		const FragmentShape &shape = shapes[i];
		auto *body = memnew(RigidBody3D);
		auto *visual = memnew(MeshInstance3D);
		auto *collision = memnew(CollisionShape3D);
		visual->set_mesh(meshes[i]);
		visual->set_material_override(get_material_override());
		// Keep the mesh vertices in source-local coordinates for interior materials.
		visual->set_transform(Transform3D(source_transform.basis, source_transform.basis.xform(-shape.local_center)));
		collision->set_shape(shape.collider);
		body->add_child(visual);
		body->add_child(collision);
		body->set_as_top_level(true);
		body->set_transform(Transform3D(Basis(), shape.world_center));
		body->set_linear_velocity(direction * static_cast<real_t>(p_force));
		parent->add_child(body);
		fragment_ids.emplace_back(body->get_instance_id());
		bodies.append(body);
	}
	hide();
	return bodies;
}
