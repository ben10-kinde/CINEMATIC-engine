#include "cinematic/mesh_operations.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <sstream>

namespace cinematic {
namespace {

Vec3 add(Vec3 a, Vec3 b) {
    return {a.x+b.x,a.y+b.y,a.z+b.z};
}

Vec3 sub(Vec3 a, Vec3 b) {
    return {a.x-b.x,a.y-b.y,a.z-b.z};
}

Vec3 mul(Vec3 a,float s) {
    return {a.x*s,a.y*s,a.z*s};
}

float dot(Vec3 a,Vec3 b) {
    return a.x*b.x+a.y*b.y+a.z*b.z;
}

Vec3 cross(Vec3 a,Vec3 b) {
    return {
        a.y*b.z-a.z*b.y,
        a.z*b.x-a.x*b.z,
        a.x*b.y-a.y*b.x
    };
}

float magnitude(Vec3 v) {
    return std::sqrt(dot(v,v));
}

Vec3 normalize(Vec3 v) {
    const float m=magnitude(v);
    return m>1e-8f?mul(v,1.0f/m):Vec3{};
}

bool near(float a,float b,float t) {
    return std::fabs(a-b)<=t;
}

bool near(Vec3 a,Vec3 b,float t) {
    return near(a.x,b.x,t)&&near(a.y,b.y,t)&&near(a.z,b.z,t);
}

MeshOperationResult success(const char* message) {
    return {true,message};
}

MeshOperationResult failure(const char* message) {
    return {false,message};
}

}

MeshOperationResult MeshOperations::weldVertices(
    Mesh& mesh,float tolerance) {

    if (!std::isfinite(tolerance)||tolerance<=0)
        return failure("Invalid welding tolerance");

    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> remap(mesh.vertices.size());

    for (std::size_t i=0;i<mesh.vertices.size();++i) {
        std::size_t found=vertices.size();

        for (std::size_t j=0;j<vertices.size();++j) {
            if (near(mesh.vertices[i].position,
                     vertices[j].position,tolerance)) {
                found=j;
                break;
            }
        }

        if (found==vertices.size())
            vertices.push_back(mesh.vertices[i]);

        remap[i]=static_cast<std::uint32_t>(found);
    }

    std::vector<std::uint32_t> indices;
    indices.reserve(mesh.indices.size());

    for (auto index:mesh.indices) {
        if (index>=remap.size())
            return failure("Invalid source index");
        indices.push_back(remap[index]);
    }

    mesh.vertices=std::move(vertices);
    mesh.indices=std::move(indices);
    GeometrySystem::calculateNormals(mesh);
    GeometrySystem::calculateBounds(mesh);

    return success("Vertices welded");
}

MeshOperationResult MeshOperations::triangulate(Mesh& mesh) {
    if (mesh.indices.size()%3!=0)
        return failure("Invalid triangle index count");

    for (auto index:mesh.indices)
        if (index>=mesh.vertices.size())
            return failure("Invalid vertex index");

    GeometrySystem::calculateNormals(mesh);
    GeometrySystem::calculateBounds(mesh);

    return success("Mesh is triangulated");
}

MeshOperationResult MeshOperations::smoothNormals(Mesh& mesh) {
    if (mesh.indices.size()%3!=0)
        return failure("Invalid triangle data");

    GeometrySystem::calculateNormals(mesh);
    return success("Smooth normals generated");
}

MeshOperationResult MeshOperations::flatNormals(Mesh& mesh) {
    if (mesh.indices.size()%3!=0)
        return failure("Invalid triangle data");

    for (auto index:mesh.indices)
        if (index>=mesh.vertices.size())
            return failure("Invalid vertex index");

    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;

    for (std::size_t i=0;i<mesh.indices.size();i+=3) {
        const Vertex a=mesh.vertices[mesh.indices[i]];
        const Vertex b=mesh.vertices[mesh.indices[i+1]];
        const Vertex c=mesh.vertices[mesh.indices[i+2]];

        const Vec3 normal=normalize(
            cross(sub(b.position,a.position),
                  sub(c.position,a.position)));

        const auto base=static_cast<std::uint32_t>(vertices.size());

        for (Vertex v:{a,b,c}) {
            v.normal=normal;
            vertices.push_back(v);
        }

        indices.insert(indices.end(),{base,base+1,base+2});
    }

    mesh.vertices=std::move(vertices);
    mesh.indices=std::move(indices);
    GeometrySystem::calculateBounds(mesh);

    return success("Flat normals generated");
}

MeshOperationResult MeshOperations::smoothPositions(
    Mesh& mesh,unsigned iterations,float factor) {

    if (!std::isfinite(factor)||factor<0||factor>1)
        return failure("Smoothing factor must be between zero and one");

    if (mesh.indices.size()%3!=0)
        return failure("Invalid triangle data");

    for (auto index:mesh.indices)
        if (index>=mesh.vertices.size())
            return failure("Invalid vertex index");

    iterations=std::min(iterations,20u);

    std::vector<std::vector<std::size_t>> neighbours(
        mesh.vertices.size());

    for (std::size_t i=0;i<mesh.indices.size();i+=3) {
        const auto a=mesh.indices[i];
        const auto b=mesh.indices[i+1];
        const auto c=mesh.indices[i+2];

        neighbours[a].push_back(b);
        neighbours[a].push_back(c);
        neighbours[b].push_back(a);
        neighbours[b].push_back(c);
        neighbours[c].push_back(a);
        neighbours[c].push_back(b);
    }

    for (auto& list:neighbours) {
        std::sort(list.begin(),list.end());
        list.erase(std::unique(list.begin(),list.end()),list.end());
    }

    for (unsigned iteration=0;iteration<iterations;++iteration) {
        std::vector<Vec3> positions;
        positions.reserve(mesh.vertices.size());

        for (const auto& v:mesh.vertices)
            positions.push_back(v.position);

        for (std::size_t i=0;i<mesh.vertices.size();++i) {
            if (neighbours[i].empty()) continue;

            Vec3 average{};

            for (auto n:neighbours[i])
                average=add(average,positions[n]);

            average=mul(average,1.0f/neighbours[i].size());

            mesh.vertices[i].position=add(
                mul(positions[i],1.0f-factor),
                mul(average,factor));
        }
    }

    GeometrySystem::calculateNormals(mesh);
    GeometrySystem::calculateBounds(mesh);

    return success("Position smoothing completed");
}

MeshOperationResult MeshOperations::extrudeFace(
    Mesh& mesh,std::size_t triangleIndex,float distance) {

    if (!std::isfinite(distance))
        return failure("Invalid extrusion distance");

    if (triangleIndex>=mesh.triangleCount())
        return failure("Triangle index out of range");

    const std::size_t offset=triangleIndex*3;
    const auto ia=mesh.indices[offset];
    const auto ib=mesh.indices[offset+1];
    const auto ic=mesh.indices[offset+2];

    if (ia>=mesh.vertices.size()||
        ib>=mesh.vertices.size()||
        ic>=mesh.vertices.size())
        return failure("Invalid face indices");

    const Vertex a=mesh.vertices[ia];
    const Vertex b=mesh.vertices[ib];
    const Vertex c=mesh.vertices[ic];

    const Vec3 normal=normalize(
        cross(sub(b.position,a.position),
              sub(c.position,a.position)));

    const auto base=static_cast<std::uint32_t>(mesh.vertices.size());

    for (Vertex v:{a,b,c}) {
        v.position=add(v.position,mul(normal,distance));
        mesh.vertices.push_back(v);
    }

    mesh.indices.insert(mesh.indices.end(),{
        base,base+1,base+2,
        ia,ib,base+1,
        ia,base+1,base,
        ib,ic,base+2,
        ib,base+2,base+1,
        ic,ia,base,
        ic,base,base+2
    });

    GeometrySystem::calculateNormals(mesh);
    GeometrySystem::calculateBounds(mesh);

    return success("Triangle extrusion completed");
}

MeshOperationResult MeshOperations::insetTriangle(
    Mesh& mesh,std::size_t triangleIndex,float factor) {

    if (!std::isfinite(factor)||factor<0||factor>=1)
        return failure("Inset factor must be between zero and one");

    if (triangleIndex>=mesh.triangleCount())
        return failure("Triangle index out of range");

    const std::size_t offset=triangleIndex*3;
    const auto ia=mesh.indices[offset];
    const auto ib=mesh.indices[offset+1];
    const auto ic=mesh.indices[offset+2];

    if (ia>=mesh.vertices.size()||
        ib>=mesh.vertices.size()||
        ic>=mesh.vertices.size())
        return failure("Invalid triangle indices");

    const Vertex a=mesh.vertices[ia];
    const Vertex b=mesh.vertices[ib];
    const Vertex c=mesh.vertices[ic];

    const Vec3 center=mul(add(add(a.position,b.position),c.position),1.0f/3);

    Vertex na=a,nb=b,nc=c;

    na.position=add(mul(a.position,1-factor),mul(center,factor));
    nb.position=add(mul(b.position,1-factor),mul(center,factor));
    nc.position=add(mul(c.position,1-factor),mul(center,factor));

    const auto base=static_cast<std::uint32_t>(mesh.vertices.size());

    mesh.vertices.insert(mesh.vertices.end(),{na,nb,nc});

    mesh.indices.insert(mesh.indices.end(),{
        base,base+1,base+2
    });

    GeometrySystem::calculateNormals(mesh);
    GeometrySystem::calculateBounds(mesh);

    return success("Triangle inset completed");
}

bool MeshOperations::validateTopology(
    const Mesh& mesh,std::string& error) {

    if (mesh.vertices.empty()) {
        error="Mesh has no vertices";
        return false;
    }

    if (mesh.indices.empty()||mesh.indices.size()%3!=0) {
        error="Invalid triangle index count";
        return false;
    }

    for (auto index:mesh.indices) {
        if (index>=mesh.vertices.size()) {
            error="Index references missing vertex";
            return false;
        }
    }

    for (std::size_t i=0;i<mesh.indices.size();i+=3) {
        const auto a=mesh.indices[i];
        const auto b=mesh.indices[i+1];
        const auto c=mesh.indices[i+2];

        if (a==b||b==c||c==a) {
            error="Degenerate triangle index";
            return false;
        }
    }

    error.clear();
    return true;
}

}
