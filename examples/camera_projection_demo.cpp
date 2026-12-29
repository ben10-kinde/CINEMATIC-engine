#include "cinematic/camera.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>

static void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

int main() {
    cinematic::Camera camera;
    const auto perspective = camera.projection(16.0f / 9.0f);
    check(std::isfinite(perspective.v[0]) && perspective.v[0] > 0.0f,
          "perspective projection matrix");
    check(perspective.v[11] == -1.0f && perspective.v[15] == 0.0f,
          "perspective homogeneous projection");

    camera.verticalFovRadians = 0.78539816f;
    camera.nearPlane = 0.5f;
    camera.farPlane = 500.0f;
    const auto adjustedPerspective = camera.projection(16.0f / 9.0f);
    check(std::fabs(adjustedPerspective.v[5] - perspective.v[5]) > 0.1f,
          "adjustable perspective field of view");

    camera.orthographic = true;
    camera.orthographicHeight = 8.0f;
    const auto orthographic = camera.projection(2.0f);
    check(std::fabs(orthographic.v[0] - 0.125f) < 1e-5f,
          "orthographic horizontal scale");
    check(std::fabs(orthographic.v[5] - 0.25f) < 1e-5f,
          "orthographic vertical scale");
    check(orthographic.v[11] == 0.0f && orthographic.v[15] == 1.0f,
          "orthographic homogeneous projection");

    camera.orthographicHeight = 0.0f;
    const auto invalid = camera.projection(1.0f);
    check(invalid.v[0] == 1.0f && invalid.v[5] == 1.0f &&
          invalid.v[10] == 1.0f && invalid.v[15] == 1.0f,
          "invalid orthographic height rejected");

    camera.orthographic = false;
    camera.verticalFovRadians = 0.0f;
    const auto invalidPerspective = camera.projection(1.0f);
    check(invalidPerspective.v[0] == 1.0f && invalidPerspective.v[15] == 1.0f,
          "invalid perspective field of view rejected");

    std::cout << "Perspective and orthographic camera projection passed\n";
    return 0;
}
