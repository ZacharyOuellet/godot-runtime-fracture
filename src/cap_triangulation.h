#pragma once

#include <igl/edge_lengths.h>
#include <igl/intrinsic_delaunay_triangulation.h>
#include <Eigen/Dense>

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

namespace CapTriangulation {

using Triangles = std::vector<std::array<int, 3>>;

struct Geometry {
	const Eigen::MatrixX3d &vertices;
	const Eigen::RowVector3d &outward;
	double area_tolerance;

	double turn(int a, int b, int c) const {
		return (vertices.row(b) - vertices.row(a)).cross(vertices.row(c) - vertices.row(a)).dot(outward);
	}
};

class Strategy {
public:
	virtual ~Strategy() = default;

	// Triangulate a simple outward-wound loop using its existing vertex indices.
	// The caller provides an empty output and discards it on failure.
	virtual bool triangulate(const Geometry &geometry, std::vector<int> loop, Triangles &caps) const = 0;
};

class EarClipping final : public Strategy {
public:
	bool triangulate(const Geometry &geometry, std::vector<int> loop, Triangles &caps) const override {
		if (loop.size() < 3) {
			return false;
		}
		// Clip ears while retaining collinear boundary vertices shared with the shell.
		while (loop.size() > 3) {
			size_t i = 0;
			for (; i < loop.size(); ++i) {
				const int a = loop[(i + loop.size() - 1) % loop.size()];
				const int b = loop[i];
				const int c = loop[(i + 1) % loop.size()];
				if (geometry.turn(a, b, c) <= geometry.area_tolerance) {
					continue;
				}
				const bool contains_vertex = std::any_of(loop.begin(), loop.end(), [&](int v) {
					return v != a && v != b && v != c &&
							geometry.turn(a, b, v) >= -geometry.area_tolerance &&
							geometry.turn(b, c, v) >= -geometry.area_tolerance &&
							geometry.turn(c, a, v) >= -geometry.area_tolerance;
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
		if (geometry.turn(loop[0], loop[1], loop[2]) <= geometry.area_tolerance) {
			return false;
		}
		caps.push_back({ loop[0], loop[1], loop[2] });
		return true;
	}
};

class Delaunay final : public Strategy {
public:
	bool triangulate(const Geometry &geometry, std::vector<int> loop, Triangles &caps) const override {
		if (!EarClipping().triangulate(geometry, std::move(loop), caps)) {
			return false;
		}
		const Eigen::Index triangle_count = caps.size();
		if (triangle_count == 1) {
			return true;
		}

		// With only this loop's cap faces in the input, libigl flips interior
		// diagonals and leaves every edge shared with the shell constrained.
		Eigen::MatrixX3i initial_faces(triangle_count, 3), delaunay_faces;
		for (Eigen::Index i = 0; i < triangle_count; ++i) {
			const auto &triangle = caps[i];
			initial_faces.row(i) << triangle[0], triangle[1], triangle[2];
		}
		Eigen::MatrixX3d lengths, delaunay_lengths;
		igl::edge_lengths(geometry.vertices, initial_faces, lengths);
		igl::intrinsic_delaunay_triangulation(lengths, initial_faces, delaunay_lengths, delaunay_faces);

		// Keep the ear-clipped faces if the flipped result degenerates in the plane.
		bool valid = delaunay_lengths.allFinite();
		for (Eigen::Index i = 0; valid && i < triangle_count; ++i) {
			valid = geometry.turn(delaunay_faces(i, 0), delaunay_faces(i, 1), delaunay_faces(i, 2)) > geometry.area_tolerance;
		}
		if (valid) {
			for (Eigen::Index i = 0; i < triangle_count; ++i) {
				caps[i] = { delaunay_faces(i, 0), delaunay_faces(i, 1), delaunay_faces(i, 2) };
			}
		}
		return true;
	}
};

class TriangleFan final : public Strategy {
public:
	bool triangulate(const Geometry &geometry, std::vector<int> loop, Triangles &caps) const override {
		// Try each boundary vertex as the fan origin. Collinear edges or
		// concave corners can invalidate a fan from a particular origin.
		for (size_t origin = 0; origin < loop.size(); ++origin) {
			caps.clear();
			for (size_t i = 1; i + 1 < loop.size(); ++i) {
				const int a = loop[origin];
				const int b = loop[(origin + i) % loop.size()];
				const int c = loop[(origin + i + 1) % loop.size()];
				if (geometry.turn(a, b, c) <= geometry.area_tolerance) {
					break;
				}
				caps.push_back({ a, b, c });
			}
			if (caps.size() == loop.size() - 2) {
				return true;
			}
		}
		caps.clear();
		return EarClipping().triangulate(geometry, std::move(loop), caps);
	}
};

inline const Delaunay delaunay;
inline const EarClipping ear_clipping;
inline const TriangleFan triangle_fan;

} //namespace CapTriangulation
