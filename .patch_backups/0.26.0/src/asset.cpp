#include "cinematic/asset.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <limits>
#include <utility>

namespace cinematic {
namespace {
constexpr std::size_t MAX_VERTICES = 1000000;
constexpr std::size_t MAX_TRIANGLES = 2000000;

bool finiteVec3(const Vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) &&
           std::isfinite(v.z);
}

bool validAssetMesh(const Mesh& mesh) {
    if (!mesh.valid()) return false;
    if (mesh.vertices.size() > MAX_VERTICES ||
        mesh.triangles.size() > MAX_TRIANGLES) return false;

    for (const auto& v : mesh.vertices) {
        if (!finiteVec3(v.position) || !finiteVec3(v.normal) ||
            !finiteVec3(v.color) || !std::isfinite(v.uv.x) ||
            !std::isfinite(v.uv.y)) return false;

        if (v.skin.count > 4) return false;

        float total = 0.0f;
        for (std::size_t i = 0; i < 4; ++i) {
            const auto& influence = v.skin.influences[i];
            if (!std::isfinite(influence.weight) ||
                influence.weight < 0.0f) return false;

            if (i < v.skin.count) {
                if (influence.weight <= 0.0f) return false;
                total += influence.weight;
            }
        }

        if (v.skin.count > 0 &&
            (!std::isfinite(total) || std::fabs(total - 1.0f) > 0.01f))
            return false;
    }

    return true;
}
}


bool MeshAssetLibrary::insert(MeshAssetId id, const Mesh& mesh) {
    if (id == 0 || !validAssetMesh(mesh)) return false;

    if (std::any_of(assets_.begin(), assets_.end(),
        [id](const MeshAsset& a) { return a.id == id; }))
        return false;

    assets_.push_back({id, mesh});

    if (id >= nextId_) {
        nextId_ = (id == UINT32_MAX) ? 0 : id + 1;
    }

    return true;
}

MeshAssetId MeshAssetLibrary::create(const Mesh& mesh) {
    if (!validAssetMesh(mesh) || nextId_ == 0) return 0;
    const MeshAssetId id = nextId_++;
    assets_.push_back({id, mesh});
    return id;
}

bool MeshAssetLibrary::erase(MeshAssetId id) {
    auto it = std::find_if(assets_.begin(), assets_.end(),
        [id](const MeshAsset& a) { return a.id == id; });
    if (it == assets_.end()) return false;
    assets_.erase(it);
    return true;
}

Mesh* MeshAssetLibrary::find(MeshAssetId id) {
    for (auto& a : assets_)
        if (a.id == id) return &a.mesh;
    return nullptr;
}

const Mesh* MeshAssetLibrary::find(MeshAssetId id) const {
    for (const auto& a : assets_)
        if (a.id == id) return &a.mesh;
    return nullptr;
}

bool MeshAssetLibrary::update(MeshAssetId id, const Mesh& mesh) {
    if (!validAssetMesh(mesh)) return false;
    Mesh* target = find(id);
    if (!target) return false;
    *target = mesh;
    return true;
}

bool MeshAssetLibrary::save(MeshAssetId id,
                            const std::string& path) const {
    const Mesh* mesh = find(id);
    if (!mesh || !validAssetMesh(*mesh) || path.empty()) return false;

    const std::string temporary = path + ".tmp";
    std::ofstream out(temporary, std::ios::out | std::ios::trunc);
    if (!out) return false;

    out << "CINEMATIC_MESH 1\n";
    out << std::quoted(mesh->name) << '\n';
    out << mesh->vertices.size() << ' '
        << mesh->triangles.size() << '\n';
    out << std::setprecision(std::numeric_limits<float>::max_digits10);

    for (const auto& v : mesh->vertices) {
        out << v.position.x << ' ' << v.position.y << ' '
            << v.position.z << ' '
            << v.normal.x << ' ' << v.normal.y << ' '
            << v.normal.z << ' '
            << v.color.x << ' ' << v.color.y << ' '
            << v.color.z << ' '
            << v.uv.x << ' ' << v.uv.y << ' '
            << static_cast<unsigned>(v.skin.count);

        for (const auto& influence : v.skin.influences)
            out << ' ' << influence.bone << ' ' << influence.weight;

        out << '\n';
    }

    for (const auto& t : mesh->triangles)
        out << t.a << ' ' << t.b << ' ' << t.c << '\n';

    out.flush();
    const bool written = static_cast<bool>(out);
    out.close();

    if (!written) {
        std::remove(temporary.c_str());
        return false;
    }

    if (std::rename(temporary.c_str(), path.c_str()) != 0) {
        std::remove(temporary.c_str());
        return false;
    }

    return true;
}

MeshAssetId MeshAssetLibrary::load(const std::string& path) {
    if (path.empty()) return 0;

    std::ifstream in(path);
    if (!in) return 0;

    std::string magic;
    int version = 0;
    if (!(in >> magic >> version) ||
        magic != "CINEMATIC_MESH" || version != 1) return 0;

    Mesh mesh;
    std::size_t vertexCount = 0;
    std::size_t triangleCount = 0;

    if (!(in >> std::quoted(mesh.name))) return 0;
    if (!(in >> vertexCount >> triangleCount)) return 0;

    if (vertexCount == 0 || triangleCount == 0 ||
        vertexCount > MAX_VERTICES ||
        triangleCount > MAX_TRIANGLES) return 0;

    mesh.vertices.reserve(vertexCount);
    mesh.triangles.reserve(triangleCount);

    for (std::size_t i = 0; i < vertexCount; ++i) {
        MeshVertex v;
        unsigned count = 0;

        if (!(in >> v.position.x >> v.position.y >> v.position.z
              >> v.normal.x >> v.normal.y >> v.normal.z
              >> v.color.x >> v.color.y >> v.color.z
              >> v.uv.x >> v.uv.y >> count)) return 0;

        if (count > 4) return 0;
        v.skin.count = static_cast<std::uint8_t>(count);

        for (auto& influence : v.skin.influences) {
            unsigned bone = 0;
            if (!(in >> bone >> influence.weight)) return 0;
            if (bone > std::numeric_limits<std::uint16_t>::max())
                return 0;
            influence.bone = static_cast<std::uint16_t>(bone);
        }

        mesh.vertices.push_back(v);
    }

    for (std::size_t i = 0; i < triangleCount; ++i) {
        MeshTriangle t;
        if (!(in >> t.a >> t.b >> t.c)) return 0;
        mesh.triangles.push_back(t);
    }

    // Reject trailing non-whitespace data.
    in >> std::ws;
    if (!in.eof()) return 0;

    if (!validAssetMesh(mesh)) return 0;

    // The library assigns a fresh local ID to imported assets.
    return create(mesh);
}
}
