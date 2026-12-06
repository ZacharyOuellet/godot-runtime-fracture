#pragma once

#include <Eigen/Dense>

#include <algorithm>
#include <array>
#include <limits>
#include <map>
#include <utility>
#include <vector>

class CapStrategy {
public:
	using Triangles = std::vector<std::array<int, 3>>;

	struct Geometry {
		const Eigen::MatrixX3d &vertices;
		const Eigen::RowVector3d &outward;
		double area_tolerance;

		double turn(int a, int b, int c) const {
			return (vertices.row(b) - vertices.row(a)).cross(vertices.row(c) - vertices.row(a)).dot(outward);
		}
	};

	virtual ~CapStrategy() = default;

	// Triangulate a simple outward-wound loop using its existing vertex indices.
	// The caller provides an empty output and discards it on failure.
	virtual bool triangulate(const Geometry &geometry, std::vector<int> loop, Triangles &caps) const = 0;
};

class EarClippingCap final : public CapStrategy {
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

class DelaunayCap final : public CapStrategy {
public:
	bool triangulate(const Geometry &geometry, std::vector<int> loop, Triangles &caps) const override {
		if (!EarClippingCap().triangulate(geometry, std::move(loop), caps)) {
			return false;
		}
		// Each pass flips one interior diagonal, using positions from the original
		// plane. Boundary edges have no second face and cannot be flipped.
		const size_t flip_limit = caps.size() * caps.size();
		for (size_t i = 0; i < flip_limit && flip_diagonal(geometry, caps); ++i) {
		}
		return true;
	}

private:
	static bool flip_diagonal(const Geometry &geometry, Triangles &caps) {
		const auto &vertices = geometry.vertices;
		std::map<std::pair<int, int>, std::pair<size_t, int>> edges;
		for (size_t face = 0; face < caps.size(); ++face) {
			for (int k = 0; k < 3; ++k) {
				const int a = caps[face][k];
				const int b = caps[face][(k + 1) % 3];
				const int c = caps[face][(k + 2) % 3];
				const auto [edge, inserted] = edges.try_emplace(std::minmax(a, b), face, c);
				if (inserted) {
					continue;
				}
				const auto [neighbor, d] = edge->second;
				if (geometry.turn(c, d, b) <= geometry.area_tolerance ||
					geometry.turn(d, c, a) <= geometry.area_tolerance) {
					continue;
				}
				// An edge is locally DelaunayCap when the opposite angles sum to
				// at most pi. Evaluate the cotangent sum without dividing by area.
				const double left = (vertices.row(a) - vertices.row(c)).dot(vertices.row(b) - vertices.row(c)) * geometry.turn(b, a, d);
				const double right = (vertices.row(a) - vertices.row(d)).dot(vertices.row(b) - vertices.row(d)) * geometry.turn(a, b, c);
				const double roundoff = 64 * std::numeric_limits<double>::epsilon() * (std::abs(left) + std::abs(right));
				if (left + right < -roundoff) {
					caps[face] = { c, d, b };
					caps[neighbor] = { d, c, a };
					return true;
				}
			}
		}
		return false;
	}
};

class TriangleFanCap final : public CapStrategy {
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
		return EarClippingCap().triangulate(geometry, std::move(loop), caps);
	}
};

inline const DelaunayCap delaunay_cap;
inline const EarClippingCap ear_clipping_cap;
inline const TriangleFanCap triangle_fan_cap;
