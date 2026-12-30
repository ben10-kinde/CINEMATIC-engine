#include "cinematic/mesh_operations.hpp"

#include <iostream>
#include <string>

using namespace cinematic;

static bool check(bool condition,const char* name) {
    std::cout<<(condition?"PASS: ":"FAIL: ")<<name<<'\n';
    return condition;
}

int main() {
    bool ok=true;

    Mesh cube=GeometrySystem::makeCube();

    ok &= check(MeshOperations::smoothNormals(cube).success,
                "smooth normal generation");

    ok &= check(MeshOperations::flatNormals(cube).success,
                "flat normal generation");

    ok &= check(cube.vertices.size()==36,
                "flat shading vertex separation");

    Mesh plane=GeometrySystem::makePlane(2,2,2);
    const auto before=plane.vertices.size();

    ok &= check(MeshOperations::weldVertices(plane).success,
                "vertex welding");

    ok &= check(plane.vertices.size()<=before,
                "welding vertex reduction");

    ok &= check(MeshOperations::triangulate(plane).success,
                "triangulation validation");

    Mesh extruded=GeometrySystem::makePlane(2,2,1);

    ok &= check(MeshOperations::extrudeFace(
        extruded,0,0.5f).success,
        "triangle face extrusion");

    std::string error;

    ok &= check(MeshOperations::validateTopology(
        extruded,error),
        "extruded topology validation");

    Mesh inset=GeometrySystem::makePlane(2,2,1);

    ok &= check(MeshOperations::insetTriangle(
        inset,0,0.25f).success,
        "triangle inset");

    Mesh smooth=GeometrySystem::makePlane(4,4,4);

    ok &= check(MeshOperations::smoothPositions(
        smooth,2,0.25f).success,
        "position smoothing");

    ok &= check(GeometrySystem::validate(smooth).valid,
                "smoothed geometry validation");

    Mesh bad=GeometrySystem::makeCube();
    bad.indices[0]=999999;

    ok &= check(!MeshOperations::validateTopology(
        bad,error),
        "invalid topology detection");

    if (!ok) {
        std::cerr<<"MESH OPERATIONS REGRESSION FAILED\n";
        return 1;
    }

    std::cout<<"\nMESH OPERATIONS REGRESSION PASSED\n";
    return 0;
}
