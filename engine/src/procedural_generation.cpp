#include "cinematic/procedural_generation.hpp"

#include "cinematic/asset_formats.hpp"
#include "cinematic/mesh.hpp"

#include <algorithm>\n#include <cctype>\n#include <utility>
#include <cmath>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

namespace cinematic::ai {
namespace {
std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}
bool has(const std::string& s, const char* word) {
    return s.find(word) != std::string::npos;
}
std::uint32_t hashText(const std::string& s) {
    std::uint32_t h = 2166136261u;
    for (unsigned char c : s) { h ^= c; h *= 16777619u; }
    return h ? h : 1u;
}
std::uint32_t mix(std::uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15;
    x *= 0x846ca68bu; x ^= x >> 16; return x;
}
float random01(std::uint32_t x) {
    return static_cast<float>(mix(x) & 0x00ffffffu) / 16777215.0f;
}
void offset(cinematic::Mesh& mesh, const cinematic::Vec3& p) {
    for (auto& v : mesh.vertices) v.position = v.position + p;
}
cinematic::Mesh lowPolyRock(const std::string& name, std::uint32_t seed,
                            cinematic::Vec3 scale) {
    using namespace cinematic;
    const float t = (1.0f + std::sqrt(5.0f)) * 0.5f;
    std::vector<Vec3> points = {
        {-1,t,0},{1,t,0},{-1,-t,0},{1,-t,0},
        {0,-1,t},{0,1,t},{0,-1,-t},{0,1,-t},
        {t,0,-1},{t,0,1},{-t,0,-1},{-t,0,1}
    };
    const std::uint32_t faces[][3] = {
        {0,11,5},{0,5,1},{0,1,7},{0,7,10},{0,10,11},
        {1,5,9},{5,11,4},{11,10,2},{10,7,6},{7,1,8},
        {3,9,4},{3,4,2},{3,2,6},{3,6,8},{3,8,9},
        {4,9,5},{2,4,11},{6,2,10},{8,6,7},{9,8,1}
    };
    Mesh mesh; mesh.name = name;
    for (std::size_t i=0;i<points.size();++i) {
        Vec3 n = points[i].normalized();
        const float jitter = 0.82f + random01(seed + static_cast<std::uint32_t>(i)*91u)*0.36f;
        MeshVertex v;
        v.position = {n.x*jitter*scale.x,n.y*jitter*scale.y,n.z*jitter*scale.z};
        v.normal = n;
        v.uv = {0.5f + std::atan2(n.z,n.x)/6.2831853f,
                0.5f - std::asin(n.y)/3.1415926f};
        mesh.vertices.push_back(v);
    }
    for (const auto& f : faces) mesh.triangles.push_back({f[0],f[1],f[2]});
    mesh.recalculateNormals();
    return mesh;
}
cinematic::Mesh makeCrystal(const std::string& name) {
    using namespace cinematic;
    Mesh m; m.name=name;
    const float ring[6][2]={{1,0},{0.5f,0.8660254f},{-0.5f,0.8660254f},
        {-1,0},{-0.5f,-0.8660254f},{0.5f,-0.8660254f}};
    for (int i=0;i<6;++i) {
        MeshVertex v; v.position={ring[i][0]*0.62f,-0.25f,ring[i][1]*0.62f};
        v.uv={static_cast<float>(i)/6.0f,0.25f}; m.vertices.push_back(v);
    }
    MeshVertex top; top.position={0,1.45f,0}; top.uv={0.5f,1}; m.vertices.push_back(top);
    MeshVertex bottom; bottom.position={0,-0.9f,0}; bottom.uv={0.5f,0}; m.vertices.push_back(bottom);
    for (std::uint32_t i=0;i<6;++i) {
        const std::uint32_t j=(i+1)%6;
        m.triangles.push_back({i,j,6});
        m.triangles.push_back({j,i,7});
    }
    m.recalculateNormals(); return m;
}
cinematic::Mesh makeBarrel(const std::string& name) {
    using namespace cinematic;
    Mesh m; m.name=name;
    constexpr std::uint32_t sides=16;
    for (int ring=0;ring<3;++ring) {
        const float y=ring==0?-0.9f:(ring==1?0.0f:0.9f);
        const float radius=ring==1?0.62f:0.52f;
        for (std::uint32_t i=0;i<sides;++i) {
            const float angle=6.28318530718f*static_cast<float>(i)/sides;
            MeshVertex v;
            v.position={std::cos(angle)*radius,y,std::sin(angle)*radius};
            v.uv={static_cast<float>(i)/sides,static_cast<float>(ring)*0.5f};
            m.vertices.push_back(v);
        }
    }
    for (std::uint32_t r=0;r<2;++r) for(std::uint32_t i=0;i<sides;++i) {
        const std::uint32_t j=(i+1)%sides,a=r*sides+i,b=r*sides+j;
        const std::uint32_t c=(r+1)*sides+i,d=(r+1)*sides+j;
        m.triangles.push_back({a,c,b}); m.triangles.push_back({b,c,d});
    }
    MeshVertex top; top.position={0,0.9f,0}; m.vertices.push_back(top);
    MeshVertex bottom; bottom.position={0,-0.9f,0}; m.vertices.push_back(bottom);
    const auto ti=static_cast<std::uint32_t>(m.vertices.size()-2), bi=ti+1;
    for(std::uint32_t i=0;i<sides;++i) {
        const auto j=(i+1)%sides;
        m.triangles.push_back({2*sides+i,ti,2*sides+j});
        m.triangles.push_back({j,bi,i});
    }
    m.recalculateNormals(); return m;
}
bool meshToObj(const cinematic::Mesh& mesh, std::string& out) {
    if (!mesh.valid()) return false;
    std::ostringstream s;
    s.precision(7);
    s << "# CINEMATIC deterministic procedural mesh\n";
    for (const auto& v : mesh.vertices)
        s << "v " << v.position.x << " " << v.position.y << " " << v.position.z << "\n";
    for (const auto& v : mesh.vertices)
        s << "vt " << v.uv.x << " " << v.uv.y << "\n";
    for (const auto& v : mesh.vertices)
        s << "vn " << v.normal.x << " " << v.normal.y << " " << v.normal.z << "\n";
    for (const auto& f : mesh.triangles) {
        s << "f " << f.a+1 << "/" << f.a+1 << "/" << f.a+1 << " "
          << f.b+1 << "/" << f.b+1 << "/" << f.b+1 << " "
          << f.c+1 << "/" << f.c+1 << "/" << f.c+1 << "\n";
    }
    out=s.str(); return !out.empty();
}
bool generateMesh(const std::string& prompt, std::uint32_t seed,
                  cinematic::Mesh& output, std::string& error) {
    using namespace cinematic;
    std::vector<Mesh> parts;
    std::string name="Generated Asset";
    if (has(prompt,"character") || has(prompt,"humanoid") || has(prompt,"hero")) {
        output=makeStylizedHumanoid("Generated Character");
        if (!output.valid()) { error="Humanoid mesh generation failed"; return false; }
        return true;
    }
    if (has(prompt,"tree") || has(prompt,"pine") || has(prompt,"forest")) {
        name="Procedural Tree";
        auto trunk=makeBox("Tree Trunk",{0,0.55f,0},{0.28f,1.1f,0.28f});
        auto crown=lowPolyRock("Tree Crown",seed,{0.85f,1.05f,0.85f});
        offset(crown,{0,1.75f,0});
        parts.push_back(std::move(trunk)); parts.push_back(std::move(crown));
    } else if (has(prompt,"crystal") || has(prompt,"gem")) {
        name="Procedural Crystal"; parts.push_back(makeCrystal(name));
    } else if (has(prompt,"barrel") || has(prompt,"drum")) {
        name="Procedural Barrel"; parts.push_back(makeBarrel(name));
    } else if (has(prompt,"house") || has(prompt,"building")) {
        name="Procedural Building";
        auto body=makeBox("Building Body",{0,0,0},{1.4f,1.4f,1.2f});
        auto roof=makeBox("Building Roof",{0,0.92f,0},{1.65f,0.22f,1.4f});
        parts.push_back(std::move(body)); parts.push_back(std::move(roof));
    } else if (has(prompt,"rock") || has(prompt,"stone") || has(prompt,"boulder")) {
        name="Procedural Rock"; parts.push_back(lowPolyRock(name,seed,{1.0f,0.72f,0.88f}));
    } else {
        error="Try a low-poly tree, rock, crystal, barrel, building or humanoid character.";
        return false;
    }
    if (parts.size()==1) output=std::move(parts.front());
    else output=mergeMeshes(name,parts);
    output.name=name;
    if (!output.recalculateNormals() || !output.valid()) {
        error="Generated mesh failed topology validation"; return false;
    }
    return true;
}
bool generateTexture(const std::string& prompt, std::uint32_t seed,
                     cinematic::ImageData& image, std::string& error) {
    using namespace cinematic;
    constexpr std::uint32_t size=128;
    image.width=size; image.height=size; image.channels=3;
    image.pixels.resize(size*size*3);
    int base[3]={118,126,139};
    if(has(prompt,"wood")||has(prompt,"bark")) { base[0]=105;base[1]=62;base[2]=35; }
    else if(has(prompt,"leaf")||has(prompt,"grass")||has(prompt,"forest")) { base[0]=49;base[1]=112;base[2]=55; }
    else if(has(prompt,"fire")||has(prompt,"lava")) { base[0]=190;base[1]=68;base[2]=24; }
    else if(has(prompt,"gold")||has(prompt,"metal")) { base[0]=164;base[1]=126;base[2]=49; }
    else if(has(prompt,"blue")||has(prompt,"ice")) { base[0]=42;base[1]=104;base[2]=166; }
    for(std::uint32_t y=0;y<size;++y) for(std::uint32_t x=0;x<size;++x) {
        const float wave=std::sin(static_cast<float>(x)*0.19f+std::sin(static_cast<float>(y)*0.07f))*9.0f;
        const float noise=(random01(seed ^ (x*73856093u) ^ (y*19349663u))-0.5f)*32.0f;
        const float value=wave+noise;
        const std::size_t p=(static_cast<std::size_t>(y)*size+x)*3;
        for(int c=0;c<3;++c)
            image.pixels[p+c]=static_cast<std::uint8_t>(std::clamp(base[c]+value,0.0f,255.0f));
    }
    if(!image.valid()) { error="Generated texture failed image validation"; return false; }
    return true;
}
} // namespace

bool ProceduralGenerationProvider::supports(GeneratedAssetKind kind) const {
    return kind==GeneratedAssetKind::Mesh || kind==GeneratedAssetKind::Texture;
}

bool ProceduralGenerationProvider::generate(const GenerationRequest& request,
                                            GeneratedAsset& result,
                                            std::string& error) {
    if(request.prompt.empty() || request.prompt.size()>4096 ||
       request.maximumBytes==0 || request.maximumBytes>64u*1024u*1024u) {
        error="Invalid prompt or generated asset byte limit"; return false;
    }
    const std::string prompt=lower(request.prompt);
    const std::uint32_t seed=hashText(prompt);
    GeneratedAsset candidate;
    candidate.kind=request.kind;
    if(request.kind==GeneratedAssetKind::Mesh) {
        if(!request.format.empty() && request.format!="obj") {
            error="Procedural mesh provider supports OBJ output"; return false;
        }
        cinematic::Mesh mesh;
        if(!generateMesh(prompt,seed,mesh,error)) return false;
        std::string bytes;
        if(!meshToObj(mesh,bytes) || bytes.size()>request.maximumBytes) {
            error="Generated OBJ is invalid or exceeds the requested size limit"; return false;
        }
        candidate.format="obj";
        candidate.bytes.assign(bytes.begin(),bytes.end());
        candidate.description=mesh.name+" • "+std::to_string(mesh.vertices.size())+
            " vertices • "+std::to_string(mesh.triangles.size())+" triangles";
    } else if(request.kind==GeneratedAssetKind::Texture) {
        if(!request.format.empty() && request.format!="ppm") {
            error="Procedural texture provider supports PPM output"; return false;
        }
        cinematic::ImageData image;
        if(!generateTexture(prompt,seed,image,error)) return false;
        std::string bytes;
        if(!cinematic::exportPpm(image,bytes,&error,request.maximumBytes)) return false;
        candidate.format="ppm";
        candidate.bytes.assign(bytes.begin(),bytes.end());
        candidate.description="Generated 128x128 RGB texture • deterministic prompt seed";
    } else {
        error="This provider generates mesh and texture assets only"; return false;
    }
    if(!validateGeneratedAsset(request,candidate,error)) return false;
    result=std::move(candidate);
    error.clear();
    return true;
}

} // namespace cinematic::ai
