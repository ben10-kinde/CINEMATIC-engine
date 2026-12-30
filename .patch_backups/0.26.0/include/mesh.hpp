#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "cinematic/math.hpp"
#include "cinematic/animation.hpp"

namespace cinematic {
struct Vec2 { float x{}, y{}; };
struct MeshVertex { Vec3 position{}; Vec3 normal{0,1,0}; Vec3 color{1,1,1}; Vec2 uv{}; VertexSkin skin{}; };
struct MeshTriangle { std::uint32_t a{}, b{}, c{}; };
struct MeshEdge { std::uint32_t a{}, b{}; };
struct Mesh {
    std::string name;
    std::vector<MeshVertex> vertices;
    std::vector<MeshTriangle> triangles;
    std::vector<std::uint32_t> selectedVertices;
    std::vector<std::uint32_t> selectedFaces;
    std::vector<MeshEdge> selectedEdges;
    bool valid() const;
    bool selectVertex(std::uint32_t index, bool additive=false);
    bool selectFace(std::uint32_t index, bool additive=false);
    bool selectEdge(std::uint32_t index, bool additive=false);
    std::vector<MeshEdge> edges() const;
    void clearSelection();
    bool moveSelected(const Vec3& delta);
    bool scaleSelected(const Vec3& factor, const Vec3& pivot={});
    bool extrudeFace(std::uint32_t face, const Vec3& offset);
    bool insetFace(std::uint32_t face, float amount);
    bool subdivide();
    bool recalculateNormals();
};
Mesh makeBox(const std::string& name, const Vec3& center, const Vec3& size);
Mesh makeStylizedHumanoid(const std::string& name="Character");
Mesh mergeMeshes(const std::string& name, const std::vector<Mesh>& meshes);
std::vector<Mesh> separateConnectedComponents(const Mesh& mesh);
struct BoneLine { Vec3 start{}, end{}; std::uint16_t bone{}; };
bool buildSkeletonLines(const Skeleton& skeleton, std::vector<BoneLine>& lines);
Skeleton makeStylizedHumanoidSkeleton();
bool bindMeshToSkeleton(Mesh& mesh, const Skeleton& skeleton);
bool deformMeshCPU(const Mesh& bindMesh, const Skeleton& skeleton,
                   const std::vector<Transform>& localPose, Mesh& deformedMesh);
}
