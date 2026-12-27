#include "cinematic/transform_constraints.hpp"
#include <cmath>
#include <iostream>

using namespace cinematic;

int main() {
    TransformConstraintSettings s;
    const Vec3 p = constrainTranslation({0.37f, 1.12f, -0.61f}, s);
    if (std::fabs(p.x - 0.25f) > 1e-5f ||
        std::fabs(p.y - 1.0f) > 1e-5f ||
        std::fabs(p.z + 0.5f) > 1e-5f) return 1;

    const Vec3 r = constrainRotation({0.2f, 0.5f, 1.0f}, s);
    if (std::fabs(r.x - 0.2617994f) > 1e-4f) return 2;

    const Vec3 scale = constrainScale({0.01f, 1.04f, 150.0f}, s);
    if (std::fabs(scale.x - 0.05f) > 1e-5f ||
        std::fabs(scale.y - 1.0f) > 1e-5f ||
        std::fabs(scale.z - 100.0f) > 1e-5f) return 3;

    s.translationSnap = false;
    const Vec3 freeMove = constrainTranslation({0.37f, 0.0f, 0.0f}, s);
    if (std::fabs(freeMove.x - 0.37f) > 1e-5f) return 4;

    s.minimumScale = 0.0f;
    if (validConstraints(s)) return 5;

    std::cout << "Transform constraints OK: grid snapping, angle snapping, "
                 "scale limits, free transforms and invalid settings passed.\n";
    return 0;
}
