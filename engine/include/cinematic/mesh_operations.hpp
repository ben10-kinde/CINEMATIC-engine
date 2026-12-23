#pragma once

#include "cinematic/geometry_system.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace cinematic {

struct MeshOperationResult {
    bool success = false;
    std::string message;
};

class MeshOperations {
public:
    static MeshOperationResult weldVertices(
        Mesh& mesh, float tolerance = 0.0001f);

    static MeshOperationResult triangulate(Mesh& mesh);

    static MeshOperationResult smoothNormals(Mesh& mesh);

    static MeshOperationResult flatNormals(Mesh& mesh);

    static MeshOperationResult smoothPositions(
        Mesh& mesh, unsigned iterations = 1,
        float factor = 0.5f);

    static MeshOperationResult extrudeFace(
        Mesh& mesh, std::size_t triangleIndex,
        float distance);

    static MeshOperationResult insetTriangle(
        Mesh& mesh, std::size_t triangleIndex,
        float factor);

    static bool validateTopology(
        const Mesh& mesh, std::string& error);
};

}
