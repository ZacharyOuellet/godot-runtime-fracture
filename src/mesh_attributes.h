#pragma once

#include <Eigen/Core>

#include <array>
#include <vector>

namespace MeshUtils {

struct FaceAttributes {
	// UVs belong to triangle corners so welding positions preserves texture seams.
	std::array<Eigen::Vector2d, 3> uv{ Eigen::Vector2d::Zero(), Eigen::Vector2d::Zero(), Eigen::Vector2d::Zero() };
	bool has_uv = false;
	int surface = 0;
};

inline constexpr int cap_surface = -1;
using Attributes = std::vector<FaceAttributes>;

} //namespace MeshUtils
