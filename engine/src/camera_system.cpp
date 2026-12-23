#include "cinematic/camera_system.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cinematic::camera {

namespace {
constexpr float PI = 3.14159265358979323846f;

float clamp01(float v) {
    return std::max(0.0f, std::min(1.0f, v));
}

Vec3 lerp(Vec3 a, Vec3 b, float t) {
    return add(a, multiply(subtract(b, a), t));
}
}

Vec3 add(Vec3 a, Vec3 b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

Vec3 subtract(Vec3 a, Vec3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

Vec3 multiply(Vec3 a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}

float dot(Vec3 a, Vec3 b) {
    return a.x*b.x + a.y*b.y + a.z*b.z;
}

Vec3 cross(Vec3 a, Vec3 b) {
    return {
        a.y*b.z - a.z*b.y,
        a.z*b.x - a.x*b.z,
        a.x*b.y - a.y*b.x
    };
}

float length(Vec3 v) {
    return std::sqrt(dot(v, v));
}

Vec3 normalize(Vec3 v) {
    const float l = length(v);
    if (l < 1e-7f) return {};
    return multiply(v, 1.0f / l);
}

bool Lens::valid() const {
    if (!std::isfinite(fieldOfView) ||
        !std::isfinite(aspectRatio) ||
        !std::isfinite(nearPlane) ||
        !std::isfinite(farPlane) ||
        !std::isfinite(orthographicHeight)) {
        return false;
    }

    if (aspectRatio <= 0 || nearPlane <= 0 ||
        farPlane <= nearPlane) return false;

    if (projection == Projection::Perspective) {
        return fieldOfView > 1 && fieldOfView < 179;
    }

    return orthographicHeight > 0;
}

std::array<float, 16> Lens::projectionMatrix() const {
    std::array<float, 16> m{};

    if (!valid()) return m;

    if (projection == Projection::Perspective) {
        const float f = 1.0f /
            std::tan(fieldOfView * PI / 360.0f);

        m[0] = f / aspectRatio;
        m[5] = f;
        m[10] = (farPlane + nearPlane) /
                (nearPlane - farPlane);
        m[11] = -1;
        m[14] = (2 * farPlane * nearPlane) /
                (nearPlane - farPlane);
    } else {
        const float halfH = orthographicHeight * 0.5f;
        const float halfW = halfH * aspectRatio;

        m[0] = 1.0f / halfW;
        m[5] = 1.0f / halfH;
        m[10] = -2.0f / (farPlane - nearPlane);
        m[14] = -(farPlane + nearPlane) /
                 (farPlane - nearPlane);
        m[15] = 1;
    }

    return m;
}

bool Pose::valid() const {
    const float values[] = {
        position.x, position.y, position.z,
        target.x, target.y, target.z,
        up.x, up.y, up.z
    };

    for (float v : values) {
        if (!std::isfinite(v)) return false;
    }

    return length(subtract(target, position)) > 1e-6f &&
           length(up) > 1e-6f &&
           length(cross(subtract(target, position), up)) > 1e-6f;
}

std::array<float, 16> Pose::viewMatrix() const {
    std::array<float, 16> m{};

    if (!valid()) return m;

    const Vec3 forward = normalize(subtract(target, position));
    const Vec3 right = normalize(cross(forward, up));
    const Vec3 correctedUp = cross(right, forward);

    m[0] = right.x;
    m[1] = correctedUp.x;
    m[2] = -forward.x;

    m[4] = right.y;
    m[5] = correctedUp.y;
    m[6] = -forward.y;

    m[8] = right.z;
    m[9] = correctedUp.z;
    m[10] = -forward.z;

    m[12] = -dot(right, position);
    m[13] = -dot(correctedUp, position);
    m[14] = dot(forward, position);
    m[15] = 1;

    return m;
}

void CameraPath::addPoint(Vec3 point) {
    points_.push_back(point);
}

void CameraPath::clear() {
    points_.clear();
}

std::size_t CameraPath::pointCount() const {
    return points_.size();
}

bool CameraPath::valid() const {
    if (points_.size() < 2) return false;

    for (const auto& p : points_) {
        if (!std::isfinite(p.x) ||
            !std::isfinite(p.y) ||
            !std::isfinite(p.z)) return false;
    }

    return true;
}

Vec3 CameraPath::sample(float t) const {
    if (points_.empty()) return {};
    if (points_.size() == 1) return points_.front();

    t = clamp01(t);

    const float scaled = t * static_cast<float>(points_.size() - 1);
    const std::size_t segment = std::min(
        static_cast<std::size_t>(scaled),
        points_.size() - 2
    );

    const float u = scaled - static_cast<float>(segment);

    const Vec3 p0 = points_[segment == 0 ? 0 : segment - 1];
    const Vec3 p1 = points_[segment];
    const Vec3 p2 = points_[segment + 1];
    const Vec3 p3 = points_[std::min(segment + 2, points_.size() - 1)];

    const float u2 = u * u;
    const float u3 = u2 * u;

    Vec3 result = multiply(p1, 2.0f);
    result = add(result, multiply(subtract(p2, p0), u));
    result = add(result, multiply(
        add(add(multiply(p0, 2), multiply(p1, -5)),
            add(multiply(p2, 4), multiply(p3, -1))), u2));
    result = add(result, multiply(
        add(add(multiply(p0, -1), multiply(p1, 3)),
            add(multiply(p2, -3), p3)), u3));

    return multiply(result, 0.5f);
}

bool ShakeSettings::valid() const {
    return std::isfinite(amplitude) &&
           std::isfinite(frequency) &&
           std::isfinite(duration) &&
           amplitude >= 0 && frequency >= 0 && duration >= 0;
}

CameraRig::CameraRig(Pose initial)
    : current_(initial), target_(initial) {
    if (!initial.valid()) {
        current_ = Pose{};
        target_ = current_;
    }
}

void CameraRig::setTargetPose(const Pose& pose) {
    if (pose.valid()) target_ = pose;
}

void CameraRig::setDamping(float damping) {
    if (std::isfinite(damping) && damping >= 0) {
        damping_ = damping;
    }
}

void CameraRig::setShake(const ShakeSettings& settings) {
    if (!settings.valid()) return;

    shake_ = settings;
    shakeTime_ = 0;
    shaking_ = settings.duration > 0 && settings.amplitude > 0;
}

void CameraRig::stopShake() {
    shaking_ = false;
}

float CameraRig::noise(float time, float phase) const {
    const float seedPhase = static_cast<float>(shake_.seed % 997u);
    return std::sin(time * shake_.frequency + phase + seedPhase);
}

void CameraRig::update(float deltaTime) {
    if (!std::isfinite(deltaTime) || deltaTime <= 0) return;

    deltaTime = std::min(deltaTime, 0.25f);

    const float alpha = damping_ <= 0
        ? 1.0f
        : 1.0f - std::exp(-damping_ * deltaTime);

    current_.position = lerp(current_.position, target_.position, alpha);
    current_.target = lerp(current_.target, target_.target, alpha);
    current_.up = normalize(lerp(current_.up, target_.up, alpha));

    if (shaking_) {
        shakeTime_ += deltaTime;

        if (shakeTime_ >= shake_.duration) {
            shaking_ = false;
        } else {
            const float envelope =
                1.0f - shakeTime_ / shake_.duration;
            const float amount = shake_.amplitude * envelope;

            const Vec3 offset{
                noise(shakeTime_, 0.0f) * amount,
                noise(shakeTime_, 2.1f) * amount,
                noise(shakeTime_, 4.2f) * amount
            };

            current_.position = add(current_.position, offset);
        }
    }
}

const Pose& CameraRig::pose() const {
    return current_;
}

bool CameraRig::valid() const {
    return current_.valid() && target_.valid();
}

bool FocusSettings::valid() const {
    return std::isfinite(focusDistance) &&
           std::isfinite(aperture) &&
           std::isfinite(focalLength) &&
           focusDistance > 0 &&
           aperture > 0 &&
           focalLength > 0;
}

} // namespace cinematic::camera
