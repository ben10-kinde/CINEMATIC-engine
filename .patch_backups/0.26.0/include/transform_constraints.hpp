#pragma once
#include "cinematic/math.hpp"

namespace cinematic {

struct TransformConstraintSettings {
    bool translationSnap{true};
    bool rotationSnap{true};
    bool scaleSnap{true};
    float translationStep{0.25f};
    float rotationStepRadians{0.2617994f};
    float scaleStep{0.1f};
    float minimumScale{0.05f};
    float maximumScale{100.0f};
};

float snapScalar(float value, float step);
Vec3 constrainTranslation(
    const Vec3& value,
    const TransformConstraintSettings& settings);
Vec3 constrainRotation(
    const Vec3& value,
    const TransformConstraintSettings& settings);
Vec3 constrainScale(
    const Vec3& value,
    const TransformConstraintSettings& settings);
bool validConstraints(const TransformConstraintSettings& settings);

}
