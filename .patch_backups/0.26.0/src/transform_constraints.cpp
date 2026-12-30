#include "cinematic/transform_constraints.hpp"
#include <algorithm>
#include <cmath>

namespace cinematic {

float snapScalar(float value, float step) {
    if (!std::isfinite(value) || !std::isfinite(step) || step <= 0.0f)
        return value;
    return std::round(value / step) * step;
}

bool validConstraints(const TransformConstraintSettings& s) {
    return std::isfinite(s.translationStep) &&
        std::isfinite(s.rotationStepRadians) &&
        std::isfinite(s.scaleStep) &&
        std::isfinite(s.minimumScale) &&
        std::isfinite(s.maximumScale) &&
        s.translationStep > 0.0f &&
        s.rotationStepRadians > 0.0f &&
        s.scaleStep > 0.0f &&
        s.minimumScale > 0.0f &&
        s.maximumScale >= s.minimumScale;
}

Vec3 constrainTranslation(
    const Vec3& v, const TransformConstraintSettings& s) {
    if (!finite(v) || !validConstraints(s)) return v;
    if (!s.translationSnap) return v;
    return {
        snapScalar(v.x, s.translationStep),
        snapScalar(v.y, s.translationStep),
        snapScalar(v.z, s.translationStep)
    };
}

Vec3 constrainRotation(
    const Vec3& v, const TransformConstraintSettings& s) {
    if (!finite(v) || !validConstraints(s)) return v;
    if (!s.rotationSnap) return v;
    return {
        snapScalar(v.x, s.rotationStepRadians),
        snapScalar(v.y, s.rotationStepRadians),
        snapScalar(v.z, s.rotationStepRadians)
    };
}

Vec3 constrainScale(
    const Vec3& v, const TransformConstraintSettings& s) {
    if (!finite(v) || !validConstraints(s)) return v;
    Vec3 result = v;
    if (s.scaleSnap) {
        result.x = snapScalar(result.x, s.scaleStep);
        result.y = snapScalar(result.y, s.scaleStep);
        result.z = snapScalar(result.z, s.scaleStep);
    }
    result.x = std::clamp(result.x, s.minimumScale, s.maximumScale);
    result.y = std::clamp(result.y, s.minimumScale, s.maximumScale);
    result.z = std::clamp(result.z, s.minimumScale, s.maximumScale);
    return result;
}

}
