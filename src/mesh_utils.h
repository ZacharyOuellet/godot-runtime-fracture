#pragma once
#include "cap_triangulation.h"
#include "godot_cpp/classes/array_mesh.hpp"
#include "godot_cpp/classes/material.hpp"
#include "godot_cpp/classes/mesh.hpp"
#include "mesh_attributes.h"
#include <godot_cpp/classes/rendering_server.hpp>

#include <igl/per_face_normals.h>
#include <igl/remove_duplicate_vertices.h>
#include <igl/remove_unreferenced.h>
#include <Eigen/Dense>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <vector>

namespace MeshUtils {

inline godot::Ref<godot::ArrayMesh> toArrayMesh(const Eigen::MatrixX3d &V, const Eigen::MatrixX3i &F,
		const Attributes *attributes = nullptr, const godot::Ref<godot::Mesh> &source_mesh = {},
		const godot::Ref<godot::Material> &interior_material = {}) {
	godot::Ref<godot::ArrayMesh> mesh;
	mesh.instantiate();
	if (F.rows() == 0) {
		return mesh;
	}

	godot::RenderingServer::get_singleton()->set_debug_generate_wireframes(true);

	Eigen::MatrixX3d N;
	igl::per_face_normals(V, F, N);

	struct Surface {
		godot::PackedVector3Array verts, normals;
		godot::PackedInt32Array indices;
		godot::PackedVector2Array uv;
		bool has_uv = false;
	};
	constexpr int interior_id = std::numeric_limits<int>::max();
	std::map<int, Surface> surfaces;
	const bool has_attributes = attributes && attributes->size() == static_cast<size_t>(F.rows());
	for (int row = 0; row < F.rows(); row++) {
		const FaceAttributes *face = has_attributes ? &(*attributes)[row] : nullptr;
		const int source_id = face ? face->surface : 0;
		// Put the cap after the exterior surfaces.
		Surface &surface = surfaces[source_id == cap_surface ? interior_id : source_id];
		surface.has_uv |= face && face->has_uv;
		Eigen::Vector3i vertex_ids = F.row(row);
		Eigen::Vector3d face_normal = N.row(row);
		// Change winding order because godot is clockwise
		for (int i : { 1, 0, 2 }) {
			surface.indices.append(surface.verts.size());
			surface.verts.append(godot::Vector3(V(vertex_ids(i), 0), V(vertex_ids(i), 1), V(vertex_ids(i), 2)));
			surface.normals.append(godot::Vector3(face_normal[0], face_normal[1], face_normal[2]));
			if (has_attributes) {
				surface.uv.append(godot::Vector2(face->uv[i].x(), face->uv[i].y()));
			}
		}
	}

	for (const auto &[surface_id, surface] : surfaces) {
		godot::Array arrays;
		arrays.resize(godot::Mesh::ARRAY_MAX);
		arrays[godot::Mesh::ARRAY_VERTEX] = surface.verts;
		arrays[godot::Mesh::ARRAY_INDEX] = surface.indices;
		arrays[godot::Mesh::ARRAY_NORMAL] = surface.normals;
		if (surface.has_uv) {
			arrays[godot::Mesh::ARRAY_TEX_UV] = surface.uv;
		}
		mesh->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays);

		const bool is_cap = surface_id == interior_id;
		const int source_id = is_cap ? 0 : surface_id;
		godot::Ref<godot::Material> material;
		if (is_cap) {
			material = interior_material;
		}
		if (material.is_null() && source_mesh.is_valid() && source_id < source_mesh->get_surface_count()) {
			material = source_mesh->surface_get_material(source_id);
		}
		if (material.is_valid()) {
			mesh->surface_set_material(mesh->get_surface_count() - 1, material);
		}
	}
	return mesh;
}

inline void create_cube(Eigen::MatrixX3d &out_V, Eigen::MatrixX3i &out_F) {
	out_V = Eigen::MatrixX3d{
		{ -1, -1, -1 }, //0
		{ -1, -1, 1 }, //1
		{ 1, -1, -1 }, //2
		{ 1, -1, 1 }, //3
		{ -1, 1, -1 }, //4
		{ -1, 1, 1 }, //5
		{ 1, 1, -1 }, //6
		{ 1, 1, 1 }, //7
	};

	out_F = Eigen::MatrixX3i{
		//bottom
		{ 0, 3, 1 },
		{ 0, 2, 3 },

		//top
		{ 4, 5, 7 },
		{ 4, 7, 6 },

		//front
		{ 1, 7, 5 },
		{ 1, 3, 7 },

		//back
		{ 2, 4, 6 },
		{ 2, 0, 4 },

		//left
		{ 0, 5, 4 },
		{ 0, 1, 5 },

		// right
		{ 3, 6, 7 },
		{ 3, 2, 6 },
	};
}

inline bool to_igl_mesh(const godot::Ref<godot::Mesh> &mesh, Eigen::MatrixX3d &out_V, Eigen::MatrixX3i &out_F,
		Attributes *out_attributes = nullptr) {
	if (mesh.is_null() || mesh->get_surface_count() == 0) {
		return false;
	}

	std::vector<Eigen::Vector3d> positions;
	std::vector<std::array<int, 3>> triangles;
	Attributes attributes;
	const godot::Ref<godot::ArrayMesh> array_mesh = mesh;
	for (int surface = 0; surface < mesh->get_surface_count(); ++surface) {
		if (array_mesh.is_valid() && array_mesh->surface_get_primitive_type(surface) != godot::Mesh::PRIMITIVE_TRIANGLES) {
			return false;
		}
		const godot::Array arrays = mesh->surface_get_arrays(surface);
		if (arrays.size() != godot::Mesh::ARRAY_MAX) {
			return false;
		}
		const godot::PackedVector3Array verts = arrays[godot::Mesh::ARRAY_VERTEX];
		const godot::PackedInt32Array indices = arrays[godot::Mesh::ARRAY_INDEX];
		const godot::PackedVector2Array uv = arrays[godot::Mesh::ARRAY_TEX_UV];
		const int64_t corners = indices.is_empty() ? verts.size() : indices.size();
		if (corners % 3 != 0 || static_cast<size_t>(verts.size()) > std::numeric_limits<int>::max() - positions.size()) {
			return false;
		}
		const int offset = static_cast<int>(positions.size());
		for (const godot::Vector3 &v : verts) {
			positions.emplace_back(v.x, v.y, v.z);
		}
		for (int64_t i = 0; i < corners; i += 3) {
			std::array<int, 3> face;
			FaceAttributes data;
			data.surface = surface;
			data.has_uv = out_attributes && uv.size() == verts.size();
			constexpr int winding[] = { 1, 0, 2 };
			for (int corner = 0; corner < 3; ++corner) {
				const int64_t slot = i + winding[corner];
				const int64_t index = indices.is_empty() ? slot : indices[slot];
				if (index < 0 || index >= verts.size()) {
					return false;
				}
				face[corner] = offset + static_cast<int>(index);
				if (data.has_uv) {
					data.uv[corner] = Eigen::Vector2d(uv[index].x, uv[index].y);
				}
			}
			triangles.push_back(face);
			if (out_attributes) {
				attributes.push_back(data);
			}
		}
	}

	if (triangles.empty()) {
		return false;
	}
	Eigen::MatrixX3d temp_V(positions.size(), 3);
	for (size_t i = 0; i < positions.size(); ++i) {
		temp_V.row(i) = positions[i].transpose();
	}
	Eigen::MatrixX3i temp_F(triangles.size(), 3);
	for (size_t i = 0; i < triangles.size(); ++i) {
		temp_F.row(i) << triangles[i][0], triangles[i][1], triangles[i][2];
	}
	Eigen::MatrixX3d referenced_V;
	Eigen::MatrixX3i referenced_F;
	Eigen::VectorXi old_to_new, new_to_old;
	igl::remove_unreferenced(temp_V, temp_F, referenced_V, referenced_F, old_to_new, new_to_old);
	if (!referenced_V.allFinite()) {
		return false;
	}
	const double extent = (referenced_V.colwise().maxCoeff() - referenced_V.colwise().minCoeff()).maxCoeff();
	const double weld_tolerance = std::min(1e-6, 1e-6 * extent);
	igl::remove_duplicate_vertices(referenced_V, referenced_F, weld_tolerance, out_V, old_to_new, new_to_old, out_F);
	if (out_attributes) {
		*out_attributes = std::move(attributes);
	}
	return true;
}

// Close simple cut loops on an indexed mesh retaining the positive half-space.
// The mesh must have consistent outward winding and shared boundary vertices.
// Return false for ambiguous boundaries or holes, leaving F unchanged.
inline bool cap_mesh_with_plane(const Eigen::MatrixX3d &V, Eigen::MatrixX3i &F,
		const Eigen::RowVector3d &p, const Eigen::RowVector3d &n, double tolerance = 1e-9,
		const CapTriangulation::Strategy &strategy = CapTriangulation::delaunay) {
	if (!n.allFinite() || n.squaredNorm() == 0) {
		return false;
	}
	const Eigen::RowVector3d outward = -n.normalized();
	const Eigen::VectorXd distance = (V.rowwise() - p) * outward.transpose();
	struct Edge {
		int from;
		int to;
		int count;
	};
	std::map<std::pair<int, int>, Edge> edges;
	for (Eigen::Index f = 0; f < F.rows(); ++f) {
		for (int k = 0; k < 3; ++k) {
			const int a = F(f, k);
			const int b = F(f, (k + 1) % 3);
			if (std::abs(distance[a]) > tolerance || std::abs(distance[b]) > tolerance) {
				continue;
			}
			// Reverse the shell edge so the cap and shell share opposite directions.
			auto &edge = edges.try_emplace({ std::min(a, b), std::max(a, b) }, Edge{ b, a, 0 }).first->second;
			++edge.count;
		}
	}

	std::map<int, int> next;
	for (const auto &[key, edge] : edges) {
		if (edge.count > 2 || (edge.count == 1 && !next.emplace(edge.from, edge.to).second)) {
			return false;
		}
	}

	auto turn = [&](int a, int b, int c) {
		return (V.row(b) - V.row(a)).cross(V.row(c) - V.row(a)).dot(outward);
	};
	std::vector<std::array<int, 3>> caps;
	while (!next.empty()) {
		const int start = next.begin()->first;
		int vertex = start;
		std::vector<int> loop;
		do {
			const auto edge = next.find(vertex);
			if (edge == next.end()) {
				return false;
			}
			loop.push_back(vertex);
			vertex = edge->second;
			next.erase(edge);
		} while (vertex != start);

		double area = 0;
		for (size_t i = 1; i + 1 < loop.size(); ++i) {
			area += turn(start, loop[i], loop[i + 1]);
		}
		double radius_squared = 0;
		for (int index : loop) {
			radius_squared = std::max(radius_squared, (V.row(index) - V.row(start)).squaredNorm());
		}
		const double area_tolerance = std::max(tolerance * tolerance,
				32 * std::numeric_limits<double>::epsilon() * radius_squared);
		if (area <= area_tolerance) {
			return false;
		}

		CapTriangulation::Triangles triangles;
		if (!strategy.triangulate({ V, outward, area_tolerance }, std::move(loop), triangles)) {
			return false;
		}
		caps.insert(caps.end(), triangles.begin(), triangles.end());
	}

	const Eigen::Index first_cap = F.rows();
	F.conservativeResize(first_cap + caps.size(), Eigen::NoChange);
	for (size_t i = 0; i < caps.size(); ++i) {
		F.row(first_cap + i) << caps[i][0], caps[i][1], caps[i][2];
	}
	return true;
}

inline bool cut_mesh_with_plane(
		const Eigen::MatrixX3d &V, const Eigen::MatrixX3i &F,
		const Eigen::RowVector3d &p,
		const Eigen::RowVector3d &n,
		Eigen::MatrixX3d &VO, Eigen::MatrixX3i &FO,
		const CapTriangulation::Strategy &strategy = CapTriangulation::delaunay,
		const Attributes *attributes = nullptr, Attributes *out_attributes = nullptr,
		double tolerance = 1e-7) {
	if (!n.allFinite() || n.squaredNorm() == 0) {
		return false;
	}
	const Eigen::RowVector3d normal = n.normalized();
	const Eigen::VectorXd signed_distance = (V.rowwise() - p) * normal.transpose();
	const Eigen::VectorXd distance = (signed_distance.array().abs() <= tolerance).select(0.0, signed_distance);

	std::vector<Eigen::RowVector3d> verts;
	std::vector<int> remap(V.rows(), -1);
	std::map<std::pair<int, int>, int> edge_cut;
	std::vector<std::array<int, 3>> tris;
	Attributes clipped_attributes;
	const bool has_attributes = attributes && attributes->size() == static_cast<size_t>(F.rows());

	auto keep = [&](int i) -> int {
		if (remap[i] < 0) {
			remap[i] = (int)verts.size();
			verts.push_back(distance[i] == 0 ? (V.row(i) - signed_distance[i] * normal).eval() : V.row(i).eval());
		}
		return remap[i];
	};
	auto cut = [&](int i, int j, double t) -> int {
		std::pair<int, int> key(std::min(i, j), std::max(i, j));
		auto it = edge_cut.find(key);
		if (it != edge_cut.end())
			return it->second;
		verts.push_back(V.row(i) + t * (V.row(j) - V.row(i)));
		return edge_cut[key] = (int)verts.size() - 1;
	};

	struct Corner {
		int vertex;
		int source_corner;
		double t;
	};
	for (int f = 0; f < F.rows(); ++f) {
		// Sutherland–Hodgman clip of one triangle, producing at most four corners.
		std::array<Corner, 4> poly;
		int size = 0;
		for (int k = 0; k < 3; ++k) {
			const int a = F(f, k), b = F(f, (k + 1) % 3);
			if (distance[a] >= 0) {
				poly[size++] = { keep(a), k, 0 };
			}
			if ((distance[a] > 0 && distance[b] < 0) || (distance[a] < 0 && distance[b] > 0)) {
				const double t = distance[a] / (distance[a] - distance[b]);
				poly[size++] = { cut(a, b, t), k, t };
			}
		}
		for (int k = 1; k + 1 < size; ++k) {
			tris.push_back({ poly[0].vertex, poly[k].vertex, poly[k + 1].vertex });
			if (out_attributes) {
				FaceAttributes face;
				if (has_attributes) {
					const FaceAttributes &source = (*attributes)[f];
					face.surface = source.surface;
					face.has_uv = source.has_uv;
					if (source.has_uv) {
						const std::array<Corner, 3> corners{ poly[0], poly[k], poly[k + 1] };
						for (int i = 0; i < 3; ++i) {
							const auto [vertex, a, t] = corners[i];
							face.uv[i] = source.uv[a] + t * (source.uv[(a + 1) % 3] - source.uv[a]);
						}
					}
				}
				clipped_attributes.push_back(face);
			}
		}
	}

	VO.resize(verts.size(), 3);
	for (size_t i = 0; i < verts.size(); ++i)
		VO.row(i) = verts[i];
	FO.resize(tris.size(), 3);
	for (size_t i = 0; i < tris.size(); ++i)
		FO.row(i) << tris[i][0], tris[i][1], tris[i][2];
	const bool needs_cap = (distance.array() < 0).any() && (distance.array() > 0).any();
	const bool closed = !needs_cap || cap_mesh_with_plane(VO, FO, p, normal, tolerance, strategy);
	if (out_attributes) {
		const Eigen::Index first_cap = static_cast<Eigen::Index>(clipped_attributes.size());
		if (first_cap < FO.rows()) {
			// Opposite sides of a shared plane use the same orthonormal UV basis and origin.
			Eigen::Index major_axis, minor_axis;
			normal.cwiseAbs().maxCoeff(&major_axis);
			normal.cwiseAbs().minCoeff(&minor_axis);
			const Eigen::RowVector3d canonical_normal = normal[major_axis] < 0 ? -normal : normal;
			const Eigen::RowVector3d u = canonical_normal.cross(Eigen::RowVector3d::Unit(minor_axis)).normalized();
			const Eigen::RowVector3d v = canonical_normal.cross(u);
			for (Eigen::Index face_index = first_cap; face_index < FO.rows(); ++face_index) {
				FaceAttributes cap;
				cap.surface = cap_surface;
				cap.has_uv = true;
				for (int i = 0; i < 3; ++i) {
					const auto position = VO.row(FO(face_index, i));
					cap.uv[i] = Eigen::Vector2d(position.dot(u), position.dot(v));
				}
				clipped_attributes.push_back(cap);
			}
		}
		*out_attributes = std::move(clipped_attributes);
	}
	return closed;
}
} //namespace MeshUtils
