#include "cinematic/viewport_controller.hpp"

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
    cinematic::ViewportController viewport;
    const auto initial = viewport.viewProjection(camera, 16.0f / 9.0f);
    check(std::isfinite(initial.v[0]), "initial view projection matrix");

    const cinematic::ViewPreset presets[] = {
        cinematic::ViewPreset::Front, cinematic::ViewPreset::Back,
        cinematic::ViewPreset::Left, cinematic::ViewPreset::Right,
        cinematic::ViewPreset::Top, cinematic::ViewPreset::Bottom
    };
    for (const auto preset : presets) {
        check(viewport.setPreset(preset), "camera view preset accepted");
        const auto matrix = viewport.viewProjection(camera, 16.0f / 9.0f);
        for (float value : matrix.v)
            check(std::isfinite(value), "preset view projection remains finite");
    }

    check(viewport.frame({2.0f, 3.0f, 4.0f}, 2.0f),
          "frame selected target");
    check(std::fabs(viewport.target.x - 2.0f) < 1e-5f &&
          std::fabs(viewport.target.y - 3.0f) < 1e-5f &&
          std::fabs(viewport.target.z - 4.0f) < 1e-5f,
          "frame selected target position");
    check(std::fabs(viewport.distance - 6.0f) < 1e-5f,
          "frame selected camera distance");
    check(!viewport.frame({0.0f, 0.0f, 0.0f}, -1.0f),
          "invalid frame radius rejected");

    viewport.orbit(120.0f, -40.0f);
    viewport.zoom(1.25f);
    check(viewport.distance >= viewport.minDistance &&
          viewport.distance <= viewport.maxDistance,
          "camera zoom remains within distance limits");

    std::cout << "CINEMATIC viewport presets and touch controls passed\n";
    return 0;
}
