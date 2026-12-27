#include "cinematic/transform_gizmo.hpp"

#include <cmath>
#include <iostream>

using namespace cinematic;

static bool near(float a, float b, float epsilon = 1.0e-4f) {
    return std::fabs(a - b) <= epsilon;
}

int main() {
    Vec3 movement{};

    GizmoDragInput xDrag{
        Vec3{1, 0, 0},
        Vec3{1, 0, 0},
        Vec3{0, 1, 0},
        20.0f, 0.0f, 0.1f
    };

    if (!calculateAxisTranslation(xDrag, movement) ||
        !near(movement.x, 2.0f) ||
        !near(movement.y, 0.0f) ||
        !near(movement.z, 0.0f)) {
        std::cerr << "X-axis translation failed\n";
        return 1;
    }

    GizmoDragInput yDrag{
        Vec3{0, 1, 0},
        Vec3{1, 0, 0},
        Vec3{0, 1, 0},
        0.0f, -10.0f, 0.1f
    };

    if (!calculateAxisTranslation(yDrag, movement) ||
        !near(movement.y, 1.0f)) {
        std::cerr << "Y-axis translation failed\n";
        return 1;
    }

    GizmoDragInput hiddenAxis{
        Vec3{0, 0, 1},
        Vec3{1, 0, 0},
        Vec3{0, 1, 0},
        10.0f, 10.0f, 0.1f
    };

    if (calculateAxisTranslation(hiddenAxis, movement)) {
        std::cerr << "Camera-aligned axis should reject 2D drag\n";
        return 1;
    }

    if (!near(calculateRotationRadians(10.0f), 0.1f)) {
        std::cerr << "Rotation calculation failed\n";
        return 1;
    }

    const float enlarged = calculateScaleFactor(100.0f);
    const float reduced = calculateScaleFactor(-100.0f);

    if (!(enlarged > 1.0f) || !(reduced < 1.0f) ||
        !near(calculateScaleFactor(0.0f), 1.0f)) {
        std::cerr << "Scale calculation failed\n";
        return 1;
    }

    if (!near(calculateScaleFactor(100000.0f), 1000.0f)) {
        std::cerr << "Scale upper clamp failed\n";
        return 1;
    }

    GizmoDragInput invalid = xDrag;
    invalid.worldUnitsPerPixel = 0.0f;

    if (calculateAxisTranslation(invalid, movement)) {
        std::cerr << "Invalid drag input was accepted\n";
        return 1;
    }

    std::cout
        << "Transform gizmo math OK: axis translation, "
        << "camera projection, rotation, scaling and validation passed.\n";

    return 0;
}
