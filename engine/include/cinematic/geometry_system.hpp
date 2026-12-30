#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cinematic {

struct Vec2 {
    float x = 0.0f, y = 0.0f;
};

struct Vec3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

struct Vertex {
    Vec3 position;
    Vec3 normal;
    Vec2 uv;
};

struct Bounds3 {
    Vec3 minimum;
    Vec3 maximum;
    bool valid = false;
};

struct Mesh {
    std::string name;
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
    Bounds3 bounds;

    bool empty() const;
    std::size_t triangleCount() const;
};

struct MeshValidation {
    bool valid = true;
    std::vector<std::string> errors;
};

struct Transform {
    Vec3 position;
    Vec3 rotationDegrees;
    Vec3 scale{1.0f, 1.0f, 1.0f};
};

class GeometrySystem {
public:
    static Mesh makePlane(float width = 1.0f, float depth = 1.0f,
                          unsigned subdivisions = 1);

    static Mesh makeCube(float size = 1.0f);

    static Mesh makeSphere(float radius = 0.5f,
                           unsigned rings = 16,
                           unsigned segments = 24);

    static Mesh makeCylinder(float radius = 0.5f,
                             float height = 1.0f,
                             unsigned segments = 24);

    static void calculateNormals(Mesh& mesh);
    static void calculateBounds(Mesh& mesh);

    static void transform(Mesh& mesh, const Transform& transform);
    static bool merge(Mesh& destination, const Mesh& source);

    static Mesh subdivide(const Mesh& source, unsigned levels = 1);

    static MeshValidation validate(const Mesh& mesh);
};

} // namespace cinematic
