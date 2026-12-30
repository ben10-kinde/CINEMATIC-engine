#include "cinematic/geometry_system.hpp"

#include <cmath>
#include <iostream>
#include <string>

using namespace cinematic;

static bool check(bool condition,const std::string& message) {
    if (!condition) std::cerr << "FAIL: " << message << '\n';
    else std::cout << "PASS: " << message << '\n';
    return condition;
}

int main() {
    bool ok=true;

    Mesh cube=GeometrySystem::makeCube(2.0f);
    ok &= check(cube.vertices.size()==24,"cube vertex generation");
    ok &= check(cube.triangleCount()==12,"cube triangle generation");
    ok &= check(cube.bounds.valid &&
                std::fabs(cube.bounds.minimum.x+1.0f)<0.001f &&
                std::fabs(cube.bounds.maximum.x-1.0f)<0.001f,
                "cube bounds");

    Mesh plane=GeometrySystem::makePlane(4,4,4);
    ok &= check(plane.vertices.size()==25,"subdivided plane vertices");
    ok &= check(plane.triangleCount()==32,"subdivided plane triangles");

    Mesh sphere=GeometrySystem::makeSphere(1,12,16);
    ok &= check(!sphere.empty() && sphere.triangleCount()==384,
                "sphere generation");

    Mesh cylinder=GeometrySystem::makeCylinder(1,2,16);
    ok &= check(!cylinder.empty() && cylinder.triangleCount()==64,
                "cylinder generation");

    auto validation=GeometrySystem::validate(cube);
    ok &= check(validation.valid,"valid mesh validation");

    Transform transform;
    transform.position={3,2,1};
    transform.scale={2,1,1};
    GeometrySystem::transform(cube,transform);
    ok &= check(std::fabs(cube.bounds.minimum.x-1.0f)<0.001f &&
                std::fabs(cube.bounds.maximum.x-5.0f)<0.001f,
                "mesh transform and bounds update");

    Mesh combined=GeometrySystem::makeCube();
    Mesh second=GeometrySystem::makePlane();
    const auto oldVertices=combined.vertices.size();
    ok &= check(GeometrySystem::merge(combined,second),
                "mesh merge operation");
    ok &= check(combined.vertices.size()==oldVertices+second.vertices.size(),
                "merged vertex count");
    ok &= check(GeometrySystem::validate(combined).valid,
                "merged mesh validation");

    Mesh subdivided=GeometrySystem::subdivide(
        GeometrySystem::makeCube(),1);
    ok &= check(subdivided.triangleCount()==48,
                "triangle subdivision into four");
    ok &= check(GeometrySystem::validate(subdivided).valid,
                "subdivided mesh validation");

    Mesh invalid=GeometrySystem::makeCube();
    invalid.indices[0]=999999;
    ok &= check(!GeometrySystem::validate(invalid).valid,
                "invalid index detection");

    Mesh invalidPrimitive=GeometrySystem::makeSphere(-1);
    ok &= check(invalidPrimitive.empty(),
                "invalid primitive dimensions rejected");

    if (!ok) {
        std::cerr << "GEOMETRY REGRESSION FAILED\n";
        return 1;
    }

    std::cout << "\nGEOMETRY REGRESSION PASSED\n";
    return 0;
}
