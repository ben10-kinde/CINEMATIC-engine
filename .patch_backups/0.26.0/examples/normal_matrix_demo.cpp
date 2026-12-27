#include "cinematic/math.hpp"
#include <cmath>
#include <iostream>
#include <limits>

using namespace cinematic;

static bool near(float a, float b, float eps = 1.0e-4f) {
    return std::fabs(a - b) <= eps;
}

static bool nearVec(const Vec3& a, const Vec3& b,
                    float eps = 1.0e-4f) {
    return near(a.x, b.x, eps) &&
           near(a.y, b.y, eps) &&
           near(a.z, b.z, eps);
}

int main() {
    Mat3 n{};

    // Identity.
    if (!normalMatrix(Mat4::identity(), n) ||
        !nearVec(transformVector(n, {1,2,3}), {1,2,3}))
        return 1;

    // Non-uniform scale: inverse-transpose is reciprocal scale.
    const Mat4 scale = Mat4::scale({2.0f, 4.0f, 5.0f});
    if (!normalMatrix(scale, n)) return 1;
    if (!nearVec(transformVector(n, {1,1,1}),
                 {0.5f, 0.25f, 0.2f}))
        return 1;

    // A normal must remain perpendicular to transformed tangents.
    Mat4 model = Mat4::identity();
    model.v[0] = 2.0f;
    model.v[4] = 0.5f;
    model.v[5] = 3.0f;
    model.v[10] = 0.75f;

    // This pair exposes the off-diagonal shear term.
    const Vec3 tangentA{0, 1, 0};
    const Vec3 tangentB{0, 0, 1};
    const Vec3 originalNormal{1, 0, 0};

    const Vec3 transformedA{
        model.v[0]*tangentA.x + model.v[4]*tangentA.y +
        model.v[8]*tangentA.z,
        model.v[1]*tangentA.x + model.v[5]*tangentA.y +
        model.v[9]*tangentA.z,
        model.v[2]*tangentA.x + model.v[6]*tangentA.y +
        model.v[10]*tangentA.z
    };
    const Vec3 transformedB{
        model.v[0]*tangentB.x + model.v[4]*tangentB.y +
        model.v[8]*tangentB.z,
        model.v[1]*tangentB.x + model.v[5]*tangentB.y +
        model.v[9]*tangentB.z,
        model.v[2]*tangentB.x + model.v[6]*tangentB.y +
        model.v[10]*tangentB.z
    };

    if (!normalMatrix(model, n)) return 1;
    const Vec3 transformedNormal =
        transformVector(n, originalNormal);

    const float dotA = transformedA.x*transformedNormal.x +
                       transformedA.y*transformedNormal.y +
                       transformedA.z*transformedNormal.z;
    const float dotB = transformedB.x*transformedNormal.x +
                       transformedB.y*transformedNormal.y +
                       transformedB.z*transformedNormal.z;

    if (!near(dotA, 0.0f) || !near(dotB, 0.0f))
        return 1;

    // Singular transforms must be rejected.
    if (normalMatrix(Mat4::scale({1.0f, 0.0f, 1.0f}), n))
        return 1;

    // Non-finite transforms must be rejected.
    Mat4 bad = Mat4::identity();
    bad.v[0] = std::numeric_limits<float>::infinity();
    if (normalMatrix(bad, n)) return 1;

    std::cout
        << "Normal matrix OK: identity, non-uniform scale, "
           "tangent perpendicularity and invalid-transform rejection passed.\n";
    return 0;
}
