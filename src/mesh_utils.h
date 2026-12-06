#pragma once
#include "godot_cpp/classes/array_mesh.hpp"
#include "godot_cpp/classes/mesh.hpp"
#include "godot_cpp/classes/surface_tool.hpp"
#include <godot_cpp/classes/rendering_server.hpp>

#include <igl/edge_lengths.h>
#include <igl/intrinsic_delaunay_triangulation.h>
#include <igl/per_face_normals.h>
#include <igl/remove_duplicate_vertices.h>
#include <Eigen/Dense>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <vector>

namespace MeshUtils {

godot::Ref<godot::ArrayMesh> toArrayMesh(const Eigen::MatrixX3d &V, const Eigen::MatrixX3i &F) {
	godot::Ref<godot::ArrayMesh> mesh;
	mesh.instantiate();
	if (F.rows() == 0) {
		return mesh;
	}

	godot::RenderingServer::get_singleton()->set_debug_generate_wireframes(true);

	Eigen::MatrixX3d N;
	igl::per_face_normals(V, F, N);

	godot::PackedVector3Array verts, normals;
	godot::PackedInt32Array indices;

	for (int row = 0; row < F.rows(); row++) {
		Eigen::Vector3i vertex_ids = F.row(row);
		Eigen::Vector3d face_normal = N.row(row);
		// Change winding order because godot is clockwise
		for (int i : { 1, 0, 2 }) {
			indices.append(verts.size());
			verts.append(godot::Vector3(V(vertex_ids(i), 0), V(vertex_ids(i), 1), V(vertex_ids(i), 2)));
			normals.append(godot::Vector3(face_normal[0], face_normal[1], face_normal[2]));
		}
	}

	godot::Array surface_array;
	surface_array.resize(godot::Mesh::ARRAY_MAX);
	surface_array[godot::Mesh::ARRAY_VERTEX] = verts;
	surface_array[godot::Mesh::ARRAY_INDEX] = indices;
	surface_array[godot::Mesh::ARRAY_NORMAL] = normals;

	mesh->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, surface_array);
	return mesh;
}

void create_cube(Eigen::MatrixX3d &out_V, Eigen::MatrixX3i &out_F) {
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

bool to_igl_mesh(godot::Ref<godot::Mesh> mesh, Eigen::MatrixX3d &out_V, Eigen::MatrixX3i &out_F) {
	if (mesh.is_null()) {
		return false;
	}

	godot::Array surface_array = mesh->surface_get_arrays(0);
	godot::PackedVector3Array verts = surface_array[godot::Mesh::ARRAY_VERTEX];
	godot::PackedInt32Array indices = surface_array[godot::Mesh::ARRAY_INDEX];

	Eigen::MatrixX3d temp_V(verts.size(), 3);
	for (int i = 0; i < verts.size(); i++) {
		godot::Vector3 v = verts[i];
		temp_V(i, 0) = v.x;
		temp_V(i, 1) = v.y;
		temp_V(i, 2) = v.z;
	}

	Eigen::MatrixX3i temp_F(indices.size() / 3, 3);
	for (int i = 0; i < indices.size() / 3; i++) {
		// Change winding order because godot is clockwise
		temp_F(i, 0) = indices[i * 3 + 1];
		temp_F(i, 1) = indices[i * 3 + 0];
		temp_F(i, 2) = indices[i * 3 + 2];
	}
	Eigen::VectorXi SVI, SVJ;
	igl::remove_duplicate_vertices(temp_V, temp_F, 1e-6, out_V, SVI, SVJ, out_F);
	return true;
}

// Close simple cut loops on an indexed mesh retaining the positive half-space.
// The mesh must have consistent outward winding and shared boundary vertices.
// Return false for ambiguous boundaries or holes, leaving F unchanged.
bool cap_mesh_with_plane(const Eigen::MatrixX3d &V, Eigen::MatrixX3i &F,
						 const Eigen::RowVector3d &p, const Eigen::RowVector3d &n, double tolerance = 1e-9) {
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

		const size_t first_triangle = caps.size();
		// Clip ears while retaining collinear boundary vertices shared with the shell.
		while (loop.size() > 3) {
			size_t i = 0;
			for (; i < loop.size(); ++i) {
				const int a = loop[(i + loop.size() - 1) % loop.size()];
				const int b = loop[i];
				const int c = loop[(i + 1) % loop.size()];
				if (turn(a, b, c) <= area_tolerance) {
					continue;
				}
				const bool contains_vertex = std::any_of(loop.begin(), loop.end(), [&](int v) {
					return v != a && v != b && v != c &&
							turn(a, b, v) >= -area_tolerance &&
							turn(b, c, v) >= -area_tolerance &&
							turn(c, a, v) >= -area_tolerance;
				});
				if (!contains_vertex) {
					caps.push_back({ a, b, c });
					break;
				}
			}
			if (i == loop.size()) {
				return false;
			}
			loop.erase(loop.begin() + i);
		}
		if (turn(loop[0], loop[1], loop[2]) <= area_tolerance) {
			return false;
		}
		caps.push_back({ loop[0], loop[1], loop[2] });

		const Eigen::Index triangle_count = caps.size() - first_triangle;
		if (triangle_count == 1) {
			continue;
		}

		// With only this loop's cap faces in the input, libigl flips interior
		// diagonals and leaves every edge shared with the shell constrained.
		Eigen::MatrixX3i initial_faces(triangle_count, 3), delaunay_faces;
		for (Eigen::Index i = 0; i < triangle_count; ++i) {
			const auto &triangle = caps[first_triangle + i];
			initial_faces.row(i) << triangle[0], triangle[1], triangle[2];
		}
		Eigen::MatrixX3d lengths, delaunay_lengths;
		igl::edge_lengths(V, initial_faces, lengths);
		igl::intrinsic_delaunay_triangulation(lengths, initial_faces, delaunay_lengths, delaunay_faces);

		// Keep the ear-clipped faces if the flipped result degenerates in the plane.
		bool valid = delaunay_lengths.allFinite();
		for (Eigen::Index i = 0; valid && i < triangle_count; ++i) {
			valid = turn(delaunay_faces(i, 0), delaunay_faces(i, 1), delaunay_faces(i, 2)) > area_tolerance;
		}
		if (valid) {
			for (Eigen::Index i = 0; i < triangle_count; ++i) {
				caps[first_triangle + i] = { delaunay_faces(i, 0), delaunay_faces(i, 1), delaunay_faces(i, 2) };
			}
		}
	}

	const Eigen::Index first_cap = F.rows();
	F.conservativeResize(first_cap + caps.size(), Eigen::NoChange);
	for (size_t i = 0; i < caps.size(); ++i) {
		F.row(first_cap + i) << caps[i][0], caps[i][1], caps[i][2];
	}
	return true;
}

void cut_mesh_with_plane(
		const Eigen::MatrixX3d &V, const Eigen::MatrixX3i &F,
		const Eigen::RowVector3d &p,
		const Eigen::RowVector3d &n,
		Eigen::MatrixX3d &VO, Eigen::MatrixX3i &FO) {
	// Plane parameters arrive from Godot's single-precision vectors.
	constexpr double tolerance = 1e-7;
	const Eigen::RowVector3d normal = n.normalized();
	const Eigen::VectorXd signed_distance = (V.rowwise() - p) * normal.transpose();
	const Eigen::VectorXd distance = (signed_distance.array().abs() <= tolerance).select(0.0, signed_distance);

	std::vector<Eigen::RowVector3d> verts;
	std::vector<int> remap(V.rows(), -1);
	std::map<std::pair<int, int>, int> edge_cut;
	std::vector<std::array<int, 3>> tris;

	auto keep = [&](int i) -> int {
		if (remap[i] < 0) {
			remap[i] = (int)verts.size();
			verts.push_back(distance[i] == 0 ? (V.row(i) - signed_distance[i] * normal).eval() : V.row(i).eval());
		}
		return remap[i];
	};
	auto cut = [&](int i, int j) -> int {
		std::pair<int, int> key(std::min(i, j), std::max(i, j));
		auto it = edge_cut.find(key);
		if (it != edge_cut.end())
			return it->second;
		double t = distance[i] / (distance[i] - distance[j]);
		verts.push_back(V.row(i) + t * (V.row(j) - V.row(i)));
		return edge_cut[key] = (int)verts.size() - 1;
	};

	for (int f = 0; f < F.rows(); ++f) {
		std::vector<int> poly; // Sutherland–Hodgman clip of one triangle
		for (int k = 0; k < 3; ++k) {
			int a = F(f, k), b = F(f, (k + 1) % 3);
			bool ina = distance[a] >= 0, inb = distance[b] >= 0;
			if (ina)
				poly.push_back(keep(a));
			if ((distance[a] > 0 && distance[b] < 0) || (distance[a] < 0 && distance[b] > 0))
				poly.push_back(cut(a, b));
		}
		for (size_t k = 1; k + 1 < poly.size(); ++k) // 0, 3 or 4 verts -> fan
			tris.push_back({ poly[0], poly[k], poly[k + 1] });
	}

	VO.resize(verts.size(), 3);
	for (size_t i = 0; i < verts.size(); ++i)
		VO.row(i) = verts[i];
	FO.resize(tris.size(), 3);
	for (size_t i = 0; i < tris.size(); ++i)
		FO.row(i) << tris[i][0], tris[i][1], tris[i][2];
	if ((distance.array() < 0).any() && (distance.array() > 0).any()) {
		cap_mesh_with_plane(VO, FO, p, n, tolerance);
	}
}
} //namespace MeshUtils
