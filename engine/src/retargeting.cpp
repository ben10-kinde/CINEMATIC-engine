#include "cinematic/retargeting.hpp"

#include <cmath>
#include <unordered_map>
#include <utility>

namespace cinematic {
namespace {

bool finiteVec3(const Vec3& value) {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

void setError(std::string* error, const char* message) {
    if (error) *error = message;
}

bool uniqueNames(const Skeleton& skeleton) {
    std::unordered_map<std::string, bool> names;
    names.reserve(skeleton.bones.size());
    for (const Bone& bone : skeleton.bones) {
        if (!names.emplace(bone.name, true).second) return false;
    }
    return true;
}

} // namespace

bool buildSkeletonRetargetMap(const Skeleton& source,
                              const Skeleton& target,
                              SkeletonRetargetMap& output,
                              std::string* error) {
    if (!source.valid() || !target.valid()) {
        setError(error, "Source or target skeleton is invalid");
        return false;
    }
    if (source.bones.size() > 32768 || target.bones.size() > 32768) {
        setError(error, "Skeleton exceeds supported bone index range");
        return false;
    }
    if (!uniqueNames(source) || !uniqueNames(target)) {
        setError(error, "Bone names must be unique for name-based retargeting");
        return false;
    }

    std::unordered_map<std::string, std::int16_t> targetByName;
    targetByName.reserve(target.bones.size());
    for (std::size_t i = 0; i < target.bones.size(); ++i)
        targetByName.emplace(target.bones[i].name,
                             static_cast<std::int16_t>(i));

    SkeletonRetargetMap candidate;
    candidate.sourceToTarget.assign(source.bones.size(), -1);
    candidate.targetToSource.assign(target.bones.size(), -1);

    for (std::size_t i = 0; i < source.bones.size(); ++i) {
        const auto found = targetByName.find(source.bones[i].name);
        if (found == targetByName.end()) {
            candidate.unmatchedSourceBones.push_back(source.bones[i].name);
            continue;
        }
        candidate.sourceToTarget[i] = found->second;
        candidate.targetToSource[static_cast<std::size_t>(found->second)] =
            static_cast<std::int16_t>(i);
    }

    for (std::size_t i = 0; i < target.bones.size(); ++i) {
        if (candidate.targetToSource[i] < 0)
            candidate.unmatchedTargetBones.push_back(target.bones[i].name);
    }

    output = std::move(candidate);
    if (error) error->clear();
    return true;
}

bool retargetLocalPose(const Skeleton& source,
                       const std::vector<Transform>& sourcePose,
                       const Skeleton& target,
                       const SkeletonRetargetMap& mapping,
                       std::vector<Transform>& targetPose,
                       std::string* error) {
    if (!source.valid() || !target.valid()) {
        setError(error, "Source or target skeleton is invalid");
        return false;
    }
    if (sourcePose.size() != source.bones.size() ||
        mapping.sourceToTarget.size() != source.bones.size() ||
        mapping.targetToSource.size() != target.bones.size()) {
        setError(error, "Pose or retarget map size does not match skeleton");
        return false;
    }

    std::vector<Transform> result;
    result.reserve(target.bones.size());
    for (const Bone& bone : target.bones) {
        if (!finiteVec3(bone.bindLocal.position) ||
            !finiteVec3(bone.bindLocal.rotationEuler) ||
            !finiteVec3(bone.bindLocal.scale)) {
            setError(error, "Target bind pose contains non-finite transform data");
            return false;
        }
        result.push_back(bone.bindLocal);
    }

    for (std::size_t sourceIndex = 0;
         sourceIndex < source.bones.size(); ++sourceIndex) {
        const std::int16_t targetIndex = mapping.sourceToTarget[sourceIndex];
        if (targetIndex < 0) continue;
        if (static_cast<std::size_t>(targetIndex) >= target.bones.size() ||
            mapping.targetToSource[static_cast<std::size_t>(targetIndex)] !=
                static_cast<std::int16_t>(sourceIndex)) {
            setError(error, "Retarget map contains inconsistent bone indices");
            return false;
        }

        const Transform& sourceBind = source.bones[sourceIndex].bindLocal;
        const Transform& sourceCurrent = sourcePose[sourceIndex];
        const Transform& targetBind =
            target.bones[static_cast<std::size_t>(targetIndex)].bindLocal;
        if (!finiteVec3(sourceBind.position) ||
            !finiteVec3(sourceBind.rotationEuler) ||
            !finiteVec3(sourceBind.scale) ||
            !finiteVec3(sourceCurrent.position) ||
            !finiteVec3(sourceCurrent.rotationEuler) ||
            !finiteVec3(sourceCurrent.scale) ||
            !finiteVec3(targetBind.position) ||
            !finiteVec3(targetBind.rotationEuler) ||
            !finiteVec3(targetBind.scale)) {
            setError(error, "Retarget pose contains non-finite transform data");
            return false;
        }

        Transform converted = targetBind;
        converted.position = targetBind.position +
            (sourceCurrent.position - sourceBind.position);
        converted.rotationEuler = targetBind.rotationEuler +
            (sourceCurrent.rotationEuler - sourceBind.rotationEuler);
        converted.scale = targetBind.scale +
            (sourceCurrent.scale - sourceBind.scale);
        result[static_cast<std::size_t>(targetIndex)] = converted;
    }

    targetPose = std::move(result);
    if (error) error->clear();
    return true;
}

} // namespace cinematic
