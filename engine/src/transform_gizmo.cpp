#include "cinematic/transform_gizmo.hpp"

#include <algorithm>
#include <cmath>

namespace cinematic {
namespace {

float dot(const Vec3& a, const Vec3& b) {
    return a.x*b.x + a.y*b.y + a.z*b.z;
}

float lengthSquared(const Vec3& v) {
    return dot(v, v);
}

bool finiteVector(const Vec3& v) {
    return std::isfinite(v.x) &&
           std::isfinite(v.y) &&
           std::isfinite(v.z);
}

}

bool calculateAxisTranslation(
    const GizmoDragInput& input,
    Vec3& translation) {

    if (!finiteVector(input.axis) ||
        !finiteVector(input.cameraRight) ||
        !finiteVector(input.cameraUp) ||
        !std::isfinite(input.screenDeltaX) ||
        !std::isfinite(input.screenDeltaY) ||
        !std::isfinite(input.worldUnitsPerPixel) ||
        input.worldUnitsPerPixel <= 0.0f)
        return false;

    const float axisLength2 = lengthSquared(input.axis);
    if (axisLength2 < 1.0e-12f)
        return false;

    const float invAxisLength = 1.0f / std::sqrt(axisLength2);
    const Vec3 axis{
        input.axis.x * invAxisLength,
        input.axis.y * invAxisLength,
        input.axis.z * invAxisLength
    };

    const float projectedX = dot(axis, input.cameraRight);
    const float projectedY = dot(axis, input.cameraUp);
    const float projectedLength2 =
        projectedX * projectedX + projectedY * projectedY;

    // An axis pointing almost directly into the camera cannot
    // be dragged reliably using a 2D screen movement.
    if (!std::isfinite(projectedLength2) ||
        projectedLength2 < 1.0e-8f)
        return false;

    const float screenAlongAxis =
        (input.screenDeltaX * projectedX -
         input.screenDeltaY * projectedY) /
        projectedLength2;

    const float distance =
        screenAlongAxis * input.worldUnitsPerPixel;

    if (!std::isfinite(distance))
        return false;

    translation = {
        axis.x * distance,
        axis.y * distance,
        axis.z * distance
    };

    return true;
}

float calculateRotationRadians(
    float pixelDelta,
    float radiansPerPixel) {

    if (!std::isfinite(pixelDelta) ||
        !std::isfinite(radiansPerPixel) ||
        radiansPerPixel <= 0.0f)
        return 0.0f;

    return pixelDelta * radiansPerPixel;
}

float calculateScaleFactor(
    float pixelDelta,
    float sensitivity,
    float minimum,
    float maximum) {

    if (!std::isfinite(pixelDelta) ||
        !std::isfinite(sensitivity) ||
        !std::isfinite(minimum) ||
        !std::isfinite(maximum) ||
        sensitivity <= 0.0f ||
        minimum <= 0.0f ||
        maximum < minimum)
        return 1.0f;

    const float exponent = std::clamp(
        pixelDelta * sensitivity,
        -20.0f,
        20.0f);

    const float factor = std::exp(exponent);
    return std::clamp(factor, minimum, maximum);
}

}
