#include "cinematic/camera.hpp"
#include <cmath>

namespace cinematic {

Mat4 Camera::projection(float aspect) const {
    Mat4 matrix{};
    if (!std::isfinite(aspect) || aspect <= 0.0f ||
        !std::isfinite(nearPlane) || !std::isfinite(farPlane) ||
        nearPlane <= 0.0f || farPlane <= nearPlane)
        return Mat4::identity();

    if (orthographic) {
        if (!std::isfinite(orthographicHeight) || orthographicHeight <= 0.0f)
            return Mat4::identity();
        const float halfHeight = orthographicHeight * 0.5f;
        const float halfWidth = halfHeight * aspect;
        if (!std::isfinite(halfWidth) || halfWidth <= 0.0f)
            return Mat4::identity();
        matrix.v[0] = 1.0f / halfWidth;
        matrix.v[5] = 1.0f / halfHeight;
        matrix.v[10] = -2.0f / (farPlane - nearPlane);
        matrix.v[14] = -(farPlane + nearPlane) / (farPlane - nearPlane);
        matrix.v[15] = 1.0f;
        return matrix;
    }

    if (!std::isfinite(verticalFovRadians) ||
        verticalFovRadians <= 0.01f || verticalFovRadians >= 3.13f)
        return Mat4::identity();
    const float focal = 1.0f / std::tan(verticalFovRadians * 0.5f);
    if (!std::isfinite(focal)) return Mat4::identity();
    matrix.v[0] = focal / aspect;
    matrix.v[5] = focal;
    matrix.v[10] = (farPlane + nearPlane) / (nearPlane - farPlane);
    matrix.v[11] = -1.0f;
    matrix.v[14] = (2.0f * farPlane * nearPlane) / (nearPlane - farPlane);
    return matrix;
}

}
