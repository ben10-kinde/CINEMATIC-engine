#include "cinematic/camera.hpp"
#include <cmath>
namespace cinematic {
Mat4 Camera::projection(float aspect) const {
    Mat4 m{};
    if(aspect<=0.0f || nearPlane<=0.0f || farPlane<=nearPlane) return Mat4::identity();
    const float f=1.0f/std::tan(verticalFovRadians*0.5f);
    m.v[0]=f/aspect; m.v[5]=f;
    m.v[10]=(farPlane+nearPlane)/(nearPlane-farPlane);
    m.v[11]=-1.0f;
    m.v[14]=(2.0f*farPlane*nearPlane)/(nearPlane-farPlane);
    return m;
}
}
