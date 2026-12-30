#include "cinematic/camera_system.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>

using namespace cinematic::camera;

static void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

int main() {
    Lens perspective;
    check(perspective.valid(), "default perspective lens");

    const auto projection = perspective.projectionMatrix();
    check(projection[0] != 0 && projection[5] != 0,
          "perspective projection matrix");

    Lens orthographic;
    orthographic.projection = Projection::Orthographic;
    check(orthographic.valid(), "orthographic lens");
    check(orthographic.projectionMatrix()[15] == 1,
          "orthographic matrix");

    Lens invalidLens;
    invalidLens.nearPlane = 10;
    invalidLens.farPlane = 1;
    check(!invalidLens.valid(), "invalid lens rejected");

    Pose pose;
    check(pose.valid(), "default camera pose");

    const auto view = pose.viewMatrix();
    check(view[15] == 1, "view matrix");

    CameraPath path;
    path.addPoint({0, 0, 0});
    path.addPoint({5, 2, 0});
    path.addPoint({10, 2, 5});
    path.addPoint({15, 0, 5});

    check(path.valid(), "camera path validity");
    check(path.pointCount() == 4, "camera path point count");

    const Vec3 start = path.sample(0);
    const Vec3 end = path.sample(1);

    check(std::abs(start.x) < 0.001f, "camera path start");
    check(std::abs(end.x - 15) < 0.001f, "camera path end");

    CameraRig rig;
    Pose destination;
    destination.position = {10, 5, 10};
    destination.target = {0, 0, 0};

    rig.setTargetPose(destination);
    rig.setDamping(8);
    rig.update(0.1f);

    check(rig.valid(), "camera rig validity");
    check(rig.pose().position.x > 0,
          "smooth camera movement");

    ShakeSettings shake;
    shake.amplitude = 0.2f;
    shake.frequency = 15;
    shake.duration = 0.5f;
    rig.setShake(shake);
    rig.update(0.05f);

    check(rig.valid(), "camera shake preserves valid pose");

    FocusSettings focus;
    check(focus.valid(), "default focus settings");

    focus.aperture = -1;
    check(!focus.valid(), "invalid focus settings rejected");

    std::cout << "Camera path points: " << path.pointCount() << '\n';
    std::cout << "Camera position: "
              << rig.pose().position.x << ", "
              << rig.pose().position.y << ", "
              << rig.pose().position.z << '\n';
    std::cout << "Camera projection, path, rig and focus tests passed\n";

    return 0;
}
