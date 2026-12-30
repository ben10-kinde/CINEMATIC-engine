#pragma once
#include "cinematic/camera.hpp"
namespace cinematic {
enum class ViewPreset { Front, Back, Left, Right, Top, Bottom };
class ViewportController {
public:
    Vec3 target{0,0,0};
    float distance{5.0f}, yaw{0.65f}, pitch{0.35f};
    float minDistance{1.5f}, maxDistance{30.0f};
    void orbit(float deltaX, float deltaY, float sensitivity=0.006f);
    void zoom(float scaleFactor);
    bool setPreset(ViewPreset preset);
    bool frame(const Vec3& focus, float radius);
    Mat4 viewMatrix() const;
    Mat4 viewProjection(const Camera& camera, float aspect) const;
private:
    static Vec3 cross(const Vec3&, const Vec3&);
    static float dot(const Vec3&, const Vec3&);
    static Mat4 lookAt(const Vec3&, const Vec3&, const Vec3&);
};
}
