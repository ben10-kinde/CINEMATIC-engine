#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace cinematic::camera {

struct Vec3 {
    float x = 0;
    float y = 0;
    float z = 0;
};

Vec3 add(Vec3 a, Vec3 b);
Vec3 subtract(Vec3 a, Vec3 b);
Vec3 multiply(Vec3 a, float s);
float dot(Vec3 a, Vec3 b);
Vec3 cross(Vec3 a, Vec3 b);
float length(Vec3 v);
Vec3 normalize(Vec3 v);

enum class Projection {
    Perspective,
    Orthographic
};

struct Lens {
    Projection projection = Projection::Perspective;
    float fieldOfView = 60.0f;
    float aspectRatio = 16.0f / 9.0f;
    float nearPlane = 0.1f;
    float farPlane = 1000.0f;
    float orthographicHeight = 10.0f;

    bool valid() const;
    std::array<float, 16> projectionMatrix() const;
};

struct Pose {
    Vec3 position{0, 0, 5};
    Vec3 target{0, 0, 0};
    Vec3 up{0, 1, 0};

    bool valid() const;
    std::array<float, 16> viewMatrix() const;
};

class CameraPath {
public:
    void addPoint(Vec3 point);
    void clear();

    std::size_t pointCount() const;
    Vec3 sample(float t) const;
    bool valid() const;

private:
    std::vector<Vec3> points_;
};

struct ShakeSettings {
    float amplitude = 0;
    float frequency = 15;
    float duration = 0;
    std::uint32_t seed = 1;

    bool valid() const;
};

class CameraRig {
public:
    explicit CameraRig(Pose initial = {});

    void setTargetPose(const Pose& pose);
    void setDamping(float damping);
    void setShake(const ShakeSettings& settings);
    void stopShake();

    void update(float deltaTime);

    const Pose& pose() const;
    bool valid() const;

private:
    Pose current_;
    Pose target_;
    float damping_ = 8;
    float shakeTime_ = 0;
    ShakeSettings shake_;
    bool shaking_ = false;

    float noise(float time, float phase) const;
};

struct FocusSettings {
    float focusDistance = 10;
    float aperture = 2.8f;
    float focalLength = 50;

    bool valid() const;
};

} // namespace cinematic::camera
