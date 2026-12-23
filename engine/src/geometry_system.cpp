#include "cinematic/geometry_system.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cinematic {
namespace {

constexpr float PI = 3.14159265358979323846f;
constexpr float EPSILON = 1.0e-8f;

Vec3 add(Vec3 a, Vec3 b) {
    return {a.x+b.x, a.y+b.y, a.z+b.z};
}

Vec3 sub(Vec3 a, Vec3 b) {
    return {a.x-b.x, a.y-b.y, a.z-b.z};
}

Vec3 mul(Vec3 a, float s) {
    return {a.x*s, a.y*s, a.z*s};
}

float dot(Vec3 a, Vec3 b) {
    return a.x*b.x + a.y*b.y + a.z*b.z;
}

Vec3 cross(Vec3 a, Vec3 b) {
    return {
        a.y*b.z-a.z*b.y,
        a.z*b.x-a.x*b.z,
        a.x*b.y-a.y*b.x
    };
}

float length(Vec3 v) {
    return std::sqrt(dot(v,v));
}

Vec3 normalize(Vec3 v) {
    const float l = length(v);
    return l > EPSILON ? mul(v, 1.0f/l) : Vec3{};
}

bool finite(float v) {
    return std::isfinite(v);
}

bool finite(Vec3 v) {
    return finite(v.x) && finite(v.y) && finite(v.z);
}

bool finite(Vec2 v) {
    return finite(v.x) && finite(v.y);
}

Vertex midpoint(const Vertex& a, const Vertex& b) {
    Vertex v;
    v.position = mul(add(a.position,b.position),0.5f);
    v.normal = normalize(add(a.normal,b.normal));
    v.uv = {(a.uv.x+b.uv.x)*0.5f,(a.uv.y+b.uv.y)*0.5f};
    return v;
}

Vec3 rotateEuler(Vec3 v, Vec3 degrees) {
    const float x = degrees.x * PI / 180.0f;
    const float y = degrees.y * PI / 180.0f;
    const float z = degrees.z * PI / 180.0f;

    const float cx=std::cos(x), sx=std::sin(x);
    const float cy=std::cos(y), sy=std::sin(y);
    const float cz=std::cos(z), sz=std::sin(z);

    Vec3 rx{v.x, v.y*cx-v.z*sx, v.y*sx+v.z*cx};
    Vec3 ry{rx.x*cy+rx.z*sy, rx.y, -rx.x*sy+rx.z*cy};
    return {ry.x*cz-ry.y*sz, ry.x*sz+ry.y*cz, ry.z};
}

void appendQuad(Mesh& mesh, Vec3 a, Vec3 b, Vec3 c, Vec3 d,
                Vec3 normal) {
    const std::uint32_t base =
        static_cast<std::uint32_t>(mesh.vertices.size());

    mesh.vertices.push_back({a,normal,{0,0}});
    mesh.vertices.push_back({b,normal,{1,0}});
    mesh.vertices.push_back({c,normal,{1,1}});
    mesh.vertices.push_back({d,normal,{0,1}});

    mesh.indices.insert(mesh.indices.end(), {
        base,base+1,base+2,
        base,base+2,base+3
    });
}

} // namespace

bool Mesh::empty() const {
    return vertices.empty() || indices.empty();
}

std::size_t Mesh::triangleCount() const {
    return indices.size()/3;
}

Mesh GeometrySystem::makePlane(float width, float depth,
                               unsigned subdivisions) {
    Mesh mesh;
    mesh.name = "Plane";

    if (!finite(width) || !finite(depth) ||
        width <= 0 || depth <= 0) return mesh;

    subdivisions = std::max(1u,std::min(subdivisions,128u));
    const unsigned side = subdivisions+1;

    for (unsigned z=0; z<=subdivisions; ++z) {
        for (unsigned x=0; x<=subdivisions; ++x) {
            const float u=float(x)/subdivisions;
            const float v=float(z)/subdivisions;
            mesh.vertices.push_back({
                {(u-0.5f)*width,0,(v-0.5f)*depth},
                {0,1,0},{u,v}
            });
        }
    }

    for (unsigned z=0; z<subdivisions; ++z) {
        for (unsigned x=0; x<subdivisions; ++x) {
            const std::uint32_t a=z*side+x;
            const std::uint32_t b=a+1;
            const std::uint32_t c=a+side+1;
            const std::uint32_t d=a+side;
            mesh.indices.insert(mesh.indices.end(),{a,d,c,a,c,b});
        }
    }

    calculateBounds(mesh);
    return mesh;
}

Mesh GeometrySystem::makeCube(float size) {
    Mesh mesh;
    mesh.name = "Cube";
    if (!finite(size) || size <= 0) return mesh;

    const float h=size*0.5f;

    appendQuad(mesh,{-h,-h,h},{h,-h,h},{h,h,h},{-h,h,h},{0,0,1});
    appendQuad(mesh,{h,-h,-h},{-h,-h,-h},{-h,h,-h},{h,h,-h},{0,0,-1});
    appendQuad(mesh,{-h,-h,-h},{-h,-h,h},{-h,h,h},{-h,h,-h},{-1,0,0});
    appendQuad(mesh,{h,-h,h},{h,-h,-h},{h,h,-h},{h,h,h},{1,0,0});
    appendQuad(mesh,{-h,h,h},{h,h,h},{h,h,-h},{-h,h,-h},{0,1,0});
    appendQuad(mesh,{-h,-h,-h},{h,-h,-h},{h,-h,h},{-h,-h,h},{0,-1,0});

    calculateBounds(mesh);
    return mesh;
}

Mesh GeometrySystem::makeSphere(float radius, unsigned rings,
                                unsigned segments) {
    Mesh mesh;
    mesh.name = "Sphere";
    if (!finite(radius) || radius <= 0) return mesh;

    rings=std::max(3u,std::min(rings,256u));
    segments=std::max(3u,std::min(segments,512u));

    for (unsigned r=0; r<=rings; ++r) {
        const float v=float(r)/rings;
        const float phi=v*PI;

        for (unsigned s=0; s<=segments; ++s) {
            const float u=float(s)/segments;
            const float theta=u*2.0f*PI;
            Vec3 n{
                std::sin(phi)*std::cos(theta),
                std::cos(phi),
                std::sin(phi)*std::sin(theta)
            };
            mesh.vertices.push_back({mul(n,radius),n,{u,v}});
        }
    }

    const unsigned stride=segments+1;
    for (unsigned r=0; r<rings; ++r) {
        for (unsigned s=0; s<segments; ++s) {
            const std::uint32_t a=r*stride+s;
            const std::uint32_t b=a+stride;
            mesh.indices.insert(mesh.indices.end(),{
                a,b,a+1,
                a+1,b,b+1
            });
        }
    }

    calculateBounds(mesh);
    return mesh;
}

Mesh GeometrySystem::makeCylinder(float radius, float height,
                                  unsigned segments) {
    Mesh mesh;
    mesh.name = "Cylinder";
    if (!finite(radius) || !finite(height) ||
        radius <= 0 || height <= 0) return mesh;

    segments=std::max(3u,std::min(segments,512u));
    const float half=height*0.5f;

    for (unsigned i=0; i<=segments; ++i) {
        const float u=float(i)/segments;
        const float angle=u*2.0f*PI;
        const float x=std::cos(angle), z=std::sin(angle);
        Vec3 n{x,0,z};

        mesh.vertices.push_back({{x*radius,-half,z*radius},n,{u,0}});
        mesh.vertices.push_back({{x*radius, half,z*radius},n,{u,1}});
    }

    for (unsigned i=0; i<segments; ++i) {
        const std::uint32_t a=i*2;
        mesh.indices.insert(mesh.indices.end(),{
            a,a+1,a+2,
            a+2,a+1,a+3
        });
    }

    const std::uint32_t bottom =
        static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back({{0,-half,0},{0,-1,0},{0.5f,0.5f}});
    const std::uint32_t top =
        static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back({{0,half,0},{0,1,0},{0.5f,0.5f}});

    for (unsigned i=0; i<segments; ++i) {
        const float a=float(i)*2.0f*PI/segments;
        const float b=float(i+1)*2.0f*PI/segments;
        const std::uint32_t base=bottom+1;
        mesh.vertices.push_back({
            {radius*std::cos(a),-half,radius*std::sin(a)},
            {0,-1,0},{0,0}
        });
        mesh.vertices.push_back({
            {radius*std::cos(b),-half,radius*std::sin(b)},
            {0,-1,0},{1,0}
        });
        const std::uint32_t q=base+i*2;
        mesh.indices.insert(mesh.indices.end(),{bottom,q+1,q});

        mesh.vertices.push_back({
            {radius*std::cos(a),half,radius*std::sin(a)},
            {0,1,0},{0,0}
        });
        mesh.vertices.push_back({
            {radius*std::cos(b),half,radius*std::sin(b)},
            {0,1,0},{1,0}
        });
        const std::uint32_t t=base+segments*2+i*2;
        mesh.indices.insert(mesh.indices.end(),{top,t,t+1});
    }

    calculateBounds(mesh);
    return mesh;
}

void GeometrySystem::calculateNormals(Mesh& mesh) {
    for (auto& v : mesh.vertices) v.normal={};

    for (std::size_t i=0; i+2<mesh.indices.size(); i+=3) {
        const auto ia=mesh.indices[i];
        const auto ib=mesh.indices[i+1];
        const auto ic=mesh.indices[i+2];
        if (ia>=mesh.vertices.size() || ib>=mesh.vertices.size() ||
            ic>=mesh.vertices.size()) continue;

        const Vec3 a=mesh.vertices[ia].position;
        const Vec3 b=mesh.vertices[ib].position;
        const Vec3 c=mesh.vertices[ic].position;
        const Vec3 n=cross(sub(b,a),sub(c,a));

        mesh.vertices[ia].normal=add(mesh.vertices[ia].normal,n);
        mesh.vertices[ib].normal=add(mesh.vertices[ib].normal,n);
        mesh.vertices[ic].normal=add(mesh.vertices[ic].normal,n);
    }

    for (auto& v : mesh.vertices) v.normal=normalize(v.normal);
}

void GeometrySystem::calculateBounds(Mesh& mesh) {
    mesh.bounds={};
    if (mesh.vertices.empty()) return;

    const float inf=std::numeric_limits<float>::infinity();
    mesh.bounds.minimum={inf,inf,inf};
    mesh.bounds.maximum={-inf,-inf,-inf};

    for (const auto& v : mesh.vertices) {
        const Vec3 p=v.position;
        mesh.bounds.minimum.x=std::min(mesh.bounds.minimum.x,p.x);
        mesh.bounds.minimum.y=std::min(mesh.bounds.minimum.y,p.y);
        mesh.bounds.minimum.z=std::min(mesh.bounds.minimum.z,p.z);
        mesh.bounds.maximum.x=std::max(mesh.bounds.maximum.x,p.x);
        mesh.bounds.maximum.y=std::max(mesh.bounds.maximum.y,p.y);
        mesh.bounds.maximum.z=std::max(mesh.bounds.maximum.z,p.z);
    }
    mesh.bounds.valid=true;
}

void GeometrySystem::transform(Mesh& mesh,const Transform& t) {
    for (auto& v : mesh.vertices) {
        Vec3 p{
            v.position.x*t.scale.x,
            v.position.y*t.scale.y,
            v.position.z*t.scale.z
        };
        p=rotateEuler(p,t.rotationDegrees);
        v.position=add(p,t.position);

        Vec3 n{
            t.scale.x!=0 ? v.normal.x/t.scale.x : 0,
            t.scale.y!=0 ? v.normal.y/t.scale.y : 0,
            t.scale.z!=0 ? v.normal.z/t.scale.z : 0
        };
        v.normal=normalize(rotateEuler(n,t.rotationDegrees));
    }
    calculateBounds(mesh);
}

bool GeometrySystem::merge(Mesh& destination,const Mesh& source) {
    if (source.vertices.empty()) return true;

    if (destination.vertices.size()+source.vertices.size() >
        std::numeric_limits<std::uint32_t>::max()) return false;

    const auto offset=static_cast<std::uint32_t>(
        destination.vertices.size());

    destination.vertices.insert(destination.vertices.end(),
                                source.vertices.begin(),
                                source.vertices.end());

    for (auto index : source.indices) {
        if (index>=source.vertices.size()) return false;
        destination.indices.push_back(offset+index);
    }

    if (destination.name.empty()) destination.name="MergedMesh";
    calculateBounds(destination);
    return true;
}

Mesh GeometrySystem::subdivide(const Mesh& source,unsigned levels) {
    Mesh current=source;
    levels=std::min(levels,4u);

    for (unsigned level=0; level<levels; ++level) {
        Mesh next;
        next.name=source.name+"_Subdivided";

        for (std::size_t i=0; i+2<current.indices.size(); i+=3) {
            const auto ia=current.indices[i];
            const auto ib=current.indices[i+1];
            const auto ic=current.indices[i+2];
            if (ia>=current.vertices.size() ||
                ib>=current.vertices.size() ||
                ic>=current.vertices.size()) continue;

            const Vertex a=current.vertices[ia];
            const Vertex b=current.vertices[ib];
            const Vertex c=current.vertices[ic];
            const Vertex ab=midpoint(a,b);
            const Vertex bc=midpoint(b,c);
            const Vertex ca=midpoint(c,a);

            const std::uint32_t base=
                static_cast<std::uint32_t>(next.vertices.size());

            next.vertices.insert(next.vertices.end(),
                {a,b,c,ab,bc,ca});

            next.indices.insert(next.indices.end(),{
                base,base+3,base+5,
                base+3,base+1,base+4,
                base+5,base+4,base+2,
                base+3,base+4,base+5
            });
        }

        calculateNormals(next);
        calculateBounds(next);
        current=std::move(next);
    }

    return current;
}

MeshValidation GeometrySystem::validate(const Mesh& mesh) {
    MeshValidation result;

    auto error=[&](const std::string& message) {
        result.valid=false;
        result.errors.push_back(message);
    };

    if (mesh.vertices.empty()) error("Mesh has no vertices");
    if (mesh.indices.empty()) error("Mesh has no indices");
    if (mesh.indices.size()%3!=0) error("Index count is not divisible by 3");

    for (std::size_t i=0; i<mesh.vertices.size(); ++i) {
        const auto& v=mesh.vertices[i];
        if (!finite(v.position)) error("Non-finite vertex position");
        if (!finite(v.normal)) error("Non-finite vertex normal");
        if (!finite(v.uv)) error("Non-finite UV coordinate");
    }

    for (auto index : mesh.indices) {
        if (index>=mesh.vertices.size()) {
            error("Index references a missing vertex");
            break;
        }
    }

    if (!mesh.vertices.empty() && !mesh.bounds.valid)
        error("Mesh bounds have not been calculated");

    return result;
}

} // namespace cinematic
