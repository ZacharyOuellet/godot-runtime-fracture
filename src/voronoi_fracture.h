#pragma once

#include "mesh_attributes.h"

#include <Eigen/Dense>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <numeric>
#include <random>
#include <vector>

namespace VoronoiFracture {

using Point = Eigen::RowVector3d;
using Seeds = std::vector<Point>;

struct ImpactPattern {
	Point contact = Point::Zero();
	Point direction = Point::Zero();
	double strength = 0;
	double focus = 0;
	double directionality = 0;
};

// A convex, consistently wound shell decomposes into tetrahedra around an interior point.
class ConvexSource {
	const Eigen::MatrixX3d &vertices;
	const Eigen::MatrixX3i &faces;
	Point center;
	std::vector<double> cumulative_volumes;

public:
	double scale = 0;
	double tolerance = 0;
	double volume = 0;

	ConvexSource(const Eigen::MatrixX3d &p_vertices, const Eigen::MatrixX3i &p_faces) :
			vertices(p_vertices), faces(p_faces) {}

	bool prepare();
	Point sample(std::mt19937_64 &random) const;
};

template <typename Scalar = double>
double closed_volume(const Eigen::MatrixX3d &vertices, const Eigen::MatrixX3i &faces) {
	if (faces.rows() < 4 || !vertices.allFinite()) {
		return 0;
	}
	const Point origin = vertices.row(faces(0, 0));
	std::map<std::pair<int, int>, std::pair<int, int>> edges;
	double volume = 0;
	for (Eigen::Index i = 0; i < faces.rows(); ++i) {
		const Point a = vertices.row(faces(i, 0)) - origin;
		const Point b = vertices.row(faces(i, 1)) - origin;
		const Point c = vertices.row(faces(i, 2)) - origin;
		// Measure the edges from the actual vertex values so that the check
		// also catches a triangle that loses its area in the render format.
		const auto first = (vertices.row(faces(i, 1)).template cast<Scalar>() -
				vertices.row(faces(i, 0)).template cast<Scalar>())
								   .eval();
		const auto second = (vertices.row(faces(i, 2)).template cast<Scalar>() -
				vertices.row(faces(i, 0)).template cast<Scalar>())
									.eval();
		if (first.cross(second).cwiseAbs().maxCoeff() == 0) {
			return 0;
		}
		volume += a.dot(b.cross(c)) / 6.0;
		for (int j = 0; j < 3; ++j) {
			const int from = faces(i, j);
			const int to = faces(i, (j + 1) % 3);
			auto &edge = edges[std::minmax(from, to)];
			++edge.first;
			edge.second += from < to ? 1 : -1;
		}
	}
	for (const auto &[key, edge] : edges) {
		if (edge.first != 2 || edge.second != 0) {
			return 0;
		}
	}
	return volume;
}

// Two distinct intersections in double precision can coincide in Godot's
// vertex format. Weld the exported coordinates before checking the cell.
template <typename Scalar>
void weld_output(Eigen::MatrixX3d &vertices, Eigen::MatrixX3i &faces, MeshUtils::Attributes *attributes = nullptr) {
	std::map<std::array<Scalar, 3>, int> welded;
	std::vector<int> indices(vertices.rows());
	Eigen::Index vertex_count = 0;
	for (Eigen::Index i = 0; i < vertices.rows(); ++i) {
		const auto point = vertices.row(i).template cast<Scalar>().eval();
		const auto [entry, inserted] = welded.try_emplace({ point[0], point[1], point[2] }, static_cast<int>(vertex_count));
		if (inserted) {
			vertices.row(vertex_count++) = point.template cast<double>();
		}
		indices[i] = entry->second;
	}
	vertices.conservativeResize(vertex_count, Eigen::NoChange);

	Eigen::Index face_count = 0;
	for (Eigen::Index i = 0; i < faces.rows(); ++i) {
		const int a = indices[faces(i, 0)];
		const int b = indices[faces(i, 1)];
		const int c = indices[faces(i, 2)];
		if (a != b && b != c && c != a) {
			faces.row(face_count) << a, b, c;
			if (attributes && face_count != i) {
				(*attributes)[face_count] = std::move((*attributes)[i]);
			}
			++face_count;
		}
	}
	faces.conservativeResize(face_count, Eigen::NoChange);
	if (attributes) {
		attributes->resize(face_count);
	}
}

inline bool ConvexSource::prepare() {
	if (vertices.rows() < 4 || faces.rows() < 4 || !vertices.allFinite() ||
			faces.minCoeff() < 0 || faces.maxCoeff() >= vertices.rows()) {
		return false;
	}
	scale = (vertices.colwise().maxCoeff() - vertices.colwise().minCoeff()).norm();
	tolerance = std::max(scale * 1e-10, vertices.cwiseAbs().maxCoeff() * 32 * std::numeric_limits<double>::epsilon());
	volume = closed_volume(vertices, faces);
	if (!(volume > 0) || !std::isfinite(scale)) {
		return false;
	}

	center = vertices.colwise().mean();
	cumulative_volumes.clear();
	cumulative_volumes.reserve(faces.rows());
	double cumulative = 0;
	for (Eigen::Index i = 0; i < faces.rows(); ++i) {
		const Point a = vertices.row(faces(i, 0));
		const Point b = vertices.row(faces(i, 1));
		const Point c = vertices.row(faces(i, 2));
		const Point normal = (b - a).cross(c - a);
		if (((vertices.rowwise() - a) * normal.transpose()).maxCoeff() > normal.norm() * scale * 1e-7) {
			return false;
		}
		const double tetra_volume = (a - center).dot(normal) / 6.0;
		if (!(tetra_volume > 0)) {
			return false;
		}
		cumulative += tetra_volume;
		cumulative_volumes.push_back(cumulative);
	}
	return true;
}

inline Point ConvexSource::sample(std::mt19937_64 &random) const {
	std::uniform_real_distribution<double> unit;
	const double target = unit(random) * cumulative_volumes.back();
	const auto selected = std::upper_bound(cumulative_volumes.begin(), cumulative_volumes.end(), target);
	const auto face = std::min(selected - cumulative_volumes.begin(), faces.rows() - 1);
	std::array<double, 3> cuts{ unit(random), unit(random), unit(random) };
	std::sort(cuts.begin(), cuts.end());
	return cuts[0] * center + (cuts[1] - cuts[0]) * vertices.row(faces(face, 0)) +
			(cuts[2] - cuts[1]) * vertices.row(faces(face, 1)) + (1.0 - cuts[2]) * vertices.row(faces(face, 2));
}

inline Seeds sample_seeds(const ConvexSource &source, int count, uint64_t random_seed, const ImpactPattern &impact = {}) {
	std::mt19937_64 random(random_seed);
	std::uniform_real_distribution<double> unit;
	Seeds seeds;
	seeds.reserve(count);
	const double biased_fraction = impact.strength * std::max(impact.focus, impact.directionality);
	const double elongation = impact.strength * impact.directionality;
	const Point target = impact.contact + 0.3 * elongation * source.scale * impact.direction;
	const auto score = [&](const Point &point) {
		const Point offset = point - target;
		const double axial = offset.dot(impact.direction);
		return offset.squaredNorm() - 0.9 * elongation * axial * axial;
	};
	const double min_distance_squared = 64 * source.tolerance * source.tolerance;
	for (int attempt = 0; attempt < count * 16 && seeds.size() < size_t(count); ++attempt) {
		Point candidate = source.sample(random);
		// Retain a uniform background and rank a pool of interior samples for
		// the focused seeds. The bisectors still use ordinary Euclidean distance.
		if (biased_fraction > 0 && unit(random) < biased_fraction) {
			for (int i = 0; i < 11; ++i) {
				const Point alternative = source.sample(random);
				if (score(alternative) < score(candidate)) {
					candidate = alternative;
				}
			}
		}
		const auto separated = [&](const Point &seed) { return (seed - candidate).squaredNorm() > min_distance_squared; };
		if (std::all_of(seeds.begin(), seeds.end(), separated)) {
			seeds.push_back(candidate);
		}
	}
	return seeds;
}

// Nearest bisectors trim the cell first and reduce later clipping work.
template <typename Clip>
bool clip_cell(const Seeds &seeds, size_t index, Clip clip) {
	std::vector<size_t> neighbors(seeds.size());
	std::iota(neighbors.begin(), neighbors.end(), 0);
	std::stable_sort(neighbors.begin(), neighbors.end(), [&](size_t a, size_t b) {
		return (seeds[index] - seeds[a]).squaredNorm() < (seeds[index] - seeds[b]).squaredNorm();
	});
	for (size_t neighbor : neighbors) {
		if (neighbor == index) {
			continue;
		}
		const Point delta = seeds[index] - seeds[neighbor];
		const Point midpoint = 0.5 * seeds[index] + 0.5 * seeds[neighbor];
		if (!clip(midpoint, delta.normalized())) {
			return false;
		}
	}
	return true;
}

} // namespace VoronoiFracture
