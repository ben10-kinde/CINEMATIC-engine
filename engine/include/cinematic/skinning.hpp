#pragma once
#include <vector>
#include "cinematic/animation.hpp"
namespace cinematic {
// Matrices are column-major. Bone order follows the parent-before-child skeleton order.
bool buildGlobalBoneMatrices(const Skeleton& skeleton, const std::vector<Transform>& localPose, std::vector<Mat4>& globalMatrices);
bool buildInverseBindMatrices(const Skeleton& skeleton, std::vector<Mat4>& inverseBindMatrices);
bool buildSkinMatrices(const Skeleton& skeleton, const std::vector<Transform>& localPose, const std::vector<Mat4>& inverseBindMatrices, std::vector<Mat4>& skinMatrices);
bool skinVertexCPU(const Vec3& bindPosition, const VertexSkin& skin, const std::vector<Mat4>& skinMatrices, Vec3& outputPosition);
bool skinMeshCPU(const std::vector<Vec3>& bindPositions, const std::vector<VertexSkin>& skin, const std::vector<Mat4>& skinMatrices, std::vector<Vec3>& outputPositions);
}
