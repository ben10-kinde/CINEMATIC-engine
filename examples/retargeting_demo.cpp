#include "cinematic/retargeting.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

using namespace cinematic;

static void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << std::endl;
        std::exit(1);
    }
}

static bool near(float a, float b) {
    return std::fabs(a - b) < 1.0e-5f;
}

int main() {
    Skeleton source;
    Transform sourceRoot;
    sourceRoot.position = {0.0f, 0.0f, 0.0f};
    check(source.addBone("root", -1, sourceRoot), "source root");
    Transform sourceArm;
    sourceArm.position = {0.0f, 1.0f, 0.0f};
    check(source.addBone("arm", 0, sourceArm), "source arm");
    check(source.addBone("finger", 1), "source finger");

    Skeleton target;
    Transform targetRoot;
    targetRoot.position = {2.0f, 0.0f, 0.0f};
    check(target.addBone("root", -1, targetRoot), "target root");
    Transform targetArm;
    targetArm.position = {0.0f, 2.0f, 0.0f};
    check(target.addBone("arm", 0, targetArm), "target arm");
    check(target.addBone("hand_control", 1), "target-only control");

    SkeletonRetargetMap mapping;
    std::string error;
    check(buildSkeletonRetargetMap(source, target, mapping, &error),
          "build name-based map");
    check(mapping.unmatchedSourceBones.size() == 1 &&
          mapping.unmatchedSourceBones[0] == "finger",
          "report unmatched source bone");
    check(mapping.unmatchedTargetBones.size() == 1 &&
          mapping.unmatchedTargetBones[0] == "hand_control",
          "report unmatched target bone");

    std::vector<Transform> pose{
        sourceRoot,
        sourceArm,
        Transform{}
    };
    pose[0].position.x = 1.0f;
    pose[1].rotationEuler.z = 0.5f;
    pose[1].scale = {1.2f, 1.0f, 1.0f};

    std::vector<Transform> converted;
    check(retargetLocalPose(source, pose, target, mapping, converted, &error),
          "retarget pose");
    check(converted.size() == 3, "target pose size");
    check(near(converted[0].position.x, 3.0f),
          "preserve target root offset");
    check(near(converted[1].position.y, 2.0f) &&
          near(converted[1].rotationEuler.z, 0.5f) &&
          near(converted[1].scale.x, 1.2f),
          "apply local bind-pose deltas");
    check(near(converted[2].position.x, 0.0f),
          "unmapped target bone retains bind pose");

    std::vector<Transform> invalidPose = pose;
    invalidPose[0].position.x = std::numeric_limits<float>::infinity();
    std::vector<Transform> unchanged = converted;
    check(!retargetLocalPose(source, invalidPose, target, mapping,
                             converted, &error),
          "reject non-finite pose");
    check(converted.size() == unchanged.size() &&
          near(converted[0].position.x, unchanged[0].position.x),
          "failed retarget leaves output unchanged");

    Skeleton duplicate;
    check(duplicate.addBone("root"), "first duplicate test bone");
    check(duplicate.addBone("root", 0), "second duplicate test bone");
    check(!buildSkeletonRetargetMap(duplicate, target, mapping, &error),
          "reject ambiguous duplicate bone names");

    SkeletonRetargetMap broken = mapping;
    broken.sourceToTarget[0] = 999;
    check(!retargetLocalPose(source, pose, target, broken, converted, &error),
          "reject inconsistent map indices");

    std::cout << "Retargeting regression checks passed" << std::endl;
    return 0;
}
