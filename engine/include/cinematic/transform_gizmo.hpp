#pragma once

#include "cinematic/math.hpp"

namespace cinematic {

enum class GizmoMode {
    Move,
    Rotate,
    Scale
};

enum class GizmoAxis {
    X,
    Y,
    Z
};

struct GizmoDragInput {
    Vec3 axis{};
    Vec3 cameraRight{};
    Vec3 cameraUp{};
    float screenDeltaX{};
    float screenDeltaY{};
    float worldUnitsPerPixel{0.01f};
};

bool calculateAxisTranslation(
    const GizmoDragInput& input,
    Vec3& translation);

float calculateRotationRadians(
    float pixelDelta,
    float radiansPerPixel = 0.01f);

float calculateScaleFactor(
    float pixelDelta,
    float sensitivity = 0.01f,
    float minimum = 0.001f,
    float maximum = 1000.0f);

}
