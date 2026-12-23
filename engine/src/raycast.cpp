#include "cinematic/raycast.hpp"

#include <cmath>
#include <limits>

namespace cinematic {

bool raycastMesh(
    const Mesh& mesh,
    const Ray& ray,
    RayHit& hit,
    float maxDistance) {

    if (!mesh.valid() ||
        !finite(ray.origin) ||
        !finite(ray.direction) ||
        !std::isfinite(maxDistance) ||
        maxDistance <= 0.0f)
        return false;

    const float directionLength = ray.direction.length();

    if (!std::isfinite(directionLength) ||
        directionLength < 1.0e-7f)
        return false;

    const Vec3 direction = ray.direction * (1.0f / directionLength);

    float closest = maxDistance;
    RayHit candidate{};
    bool found = false;

    for (std::size_t index = 0;
         index < mesh.triangles.size(); ++index) {

        const MeshTriangle& triangle = mesh.triangles[index];

        if (triangle.a >= mesh.vertices.size() ||
            triangle.b >= mesh.vertices.size() ||
            triangle.c >= mesh.vertices.size())
            continue;

        const Vec3& a = mesh.vertices[triangle.a].position;
        const Vec3& b = mesh.vertices[triangle.b].position;
        const Vec3& c = mesh.vertices[triangle.c].position;

        const Vec3 edge1 = b - a;
        const Vec3 edge2 = c - a;

        const Vec3 p{
            direction.y * edge2.z - direction.z * edge2.y,
            direction.z * edge2.x - direction.x * edge2.z,
            direction.x * edge2.y - direction.y * edge2.x
        };

        const float determinant =
            edge1.x * p.x + edge1.y * p.y + edge1.z * p.z;

        if (std::fabs(determinant) < 1.0e-8f)
            continue;

        const float inverseDeterminant = 1.0f / determinant;
        const Vec3 t = ray.origin - a;

        const float u =
            (t.x * p.x + t.y * p.y + t.z * p.z) *
            inverseDeterminant;

        if (u < 0.0f || u > 1.0f)
            continue;

        const Vec3 q{
            t.y * edge1.z - t.z * edge1.y,
            t.z * edge1.x - t.x * edge1.z,
            t.x * edge1.y - t.y * edge1.x
        };

        const float v =
            (direction.x * q.x +
             direction.y * q.y +
             direction.z * q.z) *
            inverseDeterminant;

        if (v < 0.0f || u + v > 1.0f)
            continue;

        const float distance =
            (edge2.x * q.x +
             edge2.y * q.y +
             edge2.z * q.z) *
            inverseDeterminant;

        if (!std::isfinite(distance) ||
            distance < 0.0f || distance >= closest)
            continue;

        closest = distance;
        candidate.distance = distance;
        candidate.position = ray.origin + direction * distance;
        candidate.faceIndex = static_cast<std::uint32_t>(index);
        found = true;
    }

    if (found)
        hit = candidate;

    return found;
}

}
