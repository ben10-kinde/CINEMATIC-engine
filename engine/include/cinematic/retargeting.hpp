#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "cinematic/animation.hpp"

namespace cinematic {

struct SkeletonRetargetMap {
    std::vector<std::int16_t> sourceToTarget;
    std::vector<std::int16_t> targetToSource;
    std::vector<std::string> unmatchedSourceBones;
    std::vector<std::string> unmatchedTargetBones;
};

bool buildSkeletonRetargetMap(const Skeleton& source,
                              const Skeleton& target,
                              SkeletonRetargetMap& output,
                              std::string* error = nullptr);

// Applies local-space bind-pose deltas by matching bone names. Target-only
// bones retain their target bind transform. This is a baseline retargeter;
// it does not infer limb lengths or perform world-space IK correction.
bool retargetLocalPose(const Skeleton& source,
                       const std::vector<Transform>& sourcePose,
                       const Skeleton& target,
                       const SkeletonRetargetMap& mapping,
                       std::vector<Transform>& targetPose,
                       std::string* error = nullptr);

} // namespace cinematic
