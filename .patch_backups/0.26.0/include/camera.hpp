#pragma once
#include "cinematic/math.hpp"
namespace cinematic {
class Camera {
public:
    float verticalFovRadians{1.04719755f};
    float nearPlane{0.1f};
    float farPlane{1000.0f};
    Mat4 projection(float aspect) const;
};
}
