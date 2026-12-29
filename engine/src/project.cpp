#include "cinematic/project.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <string>
#include <vector>
#include <utility>

namespace cinematic {
namespace fs = std::filesystem;

namespace {

bool finiteVec(const Vec3& v) {
    return std::isfinite(v.x) &&
           std::isfinite(v.y) &&
           std::isfinite(v.z);
}

bool finiteTransform(const Transform& t) {
    return finiteVec(t.position) &&
           finiteVec(t.rotationEuler) &&
           finiteVec(t.scale);
}

bool validMaterial(const Material& m) {
    return finiteVec(m.baseColor) &&
           finiteVec(m.emission) &&
           std::isfinite(m.roughness) &&
           std::isfinite(m.metallic) &&
           std::isfinite(m.emissionStrength);
}

bool validLight(const Light& l) {
    return finiteVec(l.position) &&
           finiteVec(l.direction) &&
           finiteVec(l.color) &&
           std::isfinite(l.intensity) &&
           std::isfinite(l.range) &&
           std::isfinite(l.innerConeRadians) &&
           std::isfinite(l.outerConeRadians) &&
           static_cast<unsigned>(l.type) <= 2;
}

bool validVfxConfig(const ParticleEmitterConfig& config) {
    return finiteVec(config.position) &&
           finiteVec(config.initialVelocity) &&
           finiteVec(config.gravity) &&
           std::isfinite(config.emissionRate) &&
           std::isfinite(config.particleLifetime) &&
           std::isfinite(config.particleSize) &&
           config.emissionRate >= 0.0f && config.emissionRate <= 240.0f &&
           config.particleLifetime >= 0.1f && config.particleLifetime <= 10.0f &&
           config.particleSize >= 0.01f && config.particleSize <= 1.0f &&
           config.maximumParticles >= 1 && config.maximumParticles <= 256 &&
           std::fabs(config.initialVelocity.x) <= 20.0f &&
           std::fabs(config.initialVelocity.y) <= 20.0f &&
           std::fabs(config.initialVelocity.z) <= 20.0f &&
           std::fabs(config.gravity.x) <= 20.0f &&
           std::fabs(config.gravity.y) <= 20.0f &&
           std::fabs(config.gravity.z) <= 20.0f;
}

bool writeMaterials(const MaterialLibrary& library,
                    const fs::path& path) {
    std::ofstream out(path);
    if (!out) return false;

    out << "CINEMATIC_MATERIALS 1\n";
    out << library.all().size() << '\n';
    out << std::setprecision(
        std::numeric_limits<float>::max_digits10);

    for (const auto& m : library.all()) {
        out << m.id << ' ' << std::quoted(m.name) << ' '
            << m.baseColor.x << ' ' << m.baseColor.y << ' '
            << m.baseColor.z << ' '
            << m.roughness << ' ' << m.metallic << ' '
            << m.emission.x << ' ' << m.emission.y << ' '
            << m.emission.z << ' '
            << m.emissionStrength << '\n';
    }

    return static_cast<bool>(out);
}

bool readMaterials(MaterialLibrary& library,
                   const fs::path& path) {
    std::ifstream in(path);
    if (!in) return false;

    std::string magic;
    int version = 0;
    std::size_t count = 0;

    if (!(in >> magic >> version >> count) ||
        magic != "CINEMATIC_MATERIALS" ||
        version != 1 || count > 100000)
        return false;

    for (std::size_t i = 0; i < count; ++i) {
        Material m;

        if (!(in >> m.id >> std::quoted(m.name)
              >> m.baseColor.x >> m.baseColor.y
              >> m.baseColor.z
              >> m.roughness >> m.metallic
              >> m.emission.x >> m.emission.y
              >> m.emission.z
              >> m.emissionStrength))
            return false;

        if (!library.insert(m.id, m)) return false;
    }

    in >> std::ws;
    return in.eof();
}

bool writeLighting(const LightingRig& rig,
                   const fs::path& path) {
    std::ofstream out(path);
    if (!out) return false;

    out << "CINEMATIC_LIGHTING 1\n";
    out << rig.ambient.x << ' '
        << rig.ambient.y << ' '
        << rig.ambient.z << '\n';
    out << rig.size() << '\n';

    out << std::setprecision(
        std::numeric_limits<float>::max_digits10);

    for (const auto& l : rig.all()) {
        out << std::quoted(l.name) << ' '
            << static_cast<unsigned>(l.type) << ' '
            << l.position.x << ' ' << l.position.y << ' '
            << l.position.z << ' '
            << l.direction.x << ' ' << l.direction.y << ' '
            << l.direction.z << ' '
            << l.color.x << ' ' << l.color.y << ' '
            << l.color.z << ' '
            << l.intensity << ' ' << l.range << ' '
            << l.innerConeRadians << ' '
            << l.outerConeRadians << ' '
            << l.enabled << '\n';
    }

    return static_cast<bool>(out);
}

bool readLighting(LightingRig& rig,
                  const fs::path& path) {
    std::ifstream in(path);
    if (!in) return false;

    std::string magic;
    int version = 0;
    std::size_t count = 0;

    if (!(in >> magic >> version) ||
        magic != "CINEMATIC_LIGHTING" ||
        version != 1)
        return false;

    if (!(in >> rig.ambient.x >> rig.ambient.y
          >> rig.ambient.z >> count) || count > 16)
        return false;

    for (std::size_t i = 0; i < count; ++i) {
        Light l;
        unsigned type = 0;

        if (!(in >> std::quoted(l.name) >> type
              >> l.position.x >> l.position.y
              >> l.position.z
              >> l.direction.x >> l.direction.y
              >> l.direction.z
              >> l.color.x >> l.color.y >> l.color.z
              >> l.intensity >> l.range
              >> l.innerConeRadians >> l.outerConeRadians
              >> l.enabled))
            return false;

        if (type > 2) return false;
        l.type = static_cast<LightType>(type);

        if (!validLight(l) || !rig.add(l)) return false;
    }

    in >> std::ws;
    return in.eof();
}

bool writeVfxConfig(const ParticleEmitterConfig& config,
                    const fs::path& path) {
    if (!validVfxConfig(config)) return false;
    std::ofstream out(path);
    if (!out) return false;
    out << "CINEMATIC_VFX 1\n"
        << std::setprecision(std::numeric_limits<float>::max_digits10)
        << config.emissionRate << ' ' << config.particleLifetime << ' '
        << config.particleSize << ' ' << config.maximumParticles << ' '
        << config.initialVelocity.x << ' ' << config.initialVelocity.y << ' '
        << config.initialVelocity.z << ' '
        << config.gravity.x << ' ' << config.gravity.y << ' '
        << config.gravity.z << ' '
        << config.position.x << ' ' << config.position.y << ' '
        << config.position.z << ' ' << config.seed << '\n';
    return static_cast<bool>(out);
}

bool readVfxConfig(ParticleEmitterConfig& config,
                   const fs::path& path) {
    std::ifstream in(path);
    if (!in) return false;
    std::string magic;
    int version = 0;
    ParticleEmitterConfig parsed;
    if (!(in >> magic >> version
          >> parsed.emissionRate >> parsed.particleLifetime
          >> parsed.particleSize >> parsed.maximumParticles
          >> parsed.initialVelocity.x >> parsed.initialVelocity.y
          >> parsed.initialVelocity.z
          >> parsed.gravity.x >> parsed.gravity.y >> parsed.gravity.z
          >> parsed.position.x >> parsed.position.y >> parsed.position.z
          >> parsed.seed) ||
        magic != "CINEMATIC_VFX" || version != 1 ||
        !validVfxConfig(parsed))
        return false;
    in >> std::ws;
    if (!in.eof()) return false;
    config = parsed;
    return true;
}

bool writeTransform(std::ostream& out, const Transform& t) {
    out << t.position.x << ' ' << t.position.y << ' ' << t.position.z << ' '
        << t.rotationEuler.x << ' ' << t.rotationEuler.y << ' '
        << t.rotationEuler.z << ' '
        << t.scale.x << ' ' << t.scale.y << ' ' << t.scale.z;
    return static_cast<bool>(out);
}

bool readTransform(std::istream& in, Transform& t) {
    return static_cast<bool>(
        in >> t.position.x >> t.position.y >> t.position.z
           >> t.rotationEuler.x >> t.rotationEuler.y
           >> t.rotationEuler.z
           >> t.scale.x >> t.scale.y >> t.scale.z
    ) && finiteTransform(t);
}

bool writeSkeletons(const std::vector<Skeleton>& skeletons,
                    const fs::path& path) {
    std::ofstream out(path);
    if (!out) return false;

    out << "CINEMATIC_SKELETONS 1\n" << skeletons.size() << '\n';
    out << std::setprecision(std::numeric_limits<float>::max_digits10);

    for (const auto& skeleton : skeletons) {
        if (!skeleton.valid() || skeleton.bones.size() > 32768)
            return false;

        out << skeleton.bones.size() << '\n';

        for (const auto& bone : skeleton.bones) {
            out << std::quoted(bone.name) << ' '
                << bone.parent << ' ';
            if (!writeTransform(out, bone.bindLocal)) return false;
            out << '\n';
        }
    }

    return static_cast<bool>(out);
}

bool readSkeletons(std::vector<Skeleton>& skeletons,
                   const fs::path& path) {
    std::ifstream in(path);
    if (!in) return false;

    std::string magic;
    int version = 0;
    std::size_t count = 0;

    if (!(in >> magic >> version >> count) ||
        magic != "CINEMATIC_SKELETONS" ||
        version != 1 || count > 10000)
        return false;

    for (std::size_t i = 0; i < count; ++i) {
        std::size_t boneCount = 0;
        if (!(in >> boneCount) || boneCount > 32768)
            return false;

        Skeleton skeleton;

        for (std::size_t j = 0; j < boneCount; ++j) {
            std::string name;
            int parent = -1;
            Transform bind;

            if (!(in >> std::quoted(name) >> parent) ||
                parent < -1 || parent > 32767 ||
                !readTransform(in, bind))
                return false;

            if (!skeleton.addBone(
                    std::move(name),
                    static_cast<std::int16_t>(parent),
                    bind))
                return false;
        }

        if (!skeleton.valid()) return false;
        skeletons.push_back(std::move(skeleton));
    }

    in >> std::ws;
    return in.eof();
}

bool writeAnimations(const std::vector<AnimationClip>& clips,
                     const fs::path& path) {
    std::ofstream out(path);
    if (!out) return false;

    out << "CINEMATIC_ANIMATIONS 1\n" << clips.size() << '\n';
    out << std::setprecision(std::numeric_limits<float>::max_digits10);

    for (const auto& clip : clips) {
        if (!std::isfinite(clip.duration) || clip.duration < 0 ||
            clip.tracks.size() > 65536)
            return false;

        out << std::quoted(clip.name) << ' '
            << clip.duration << ' '
            << clip.tracks.size() << '\n';

        for (const auto& track : clip.tracks) {
            if (track.keys.empty() || track.keys.size() > 1000000)
                return false;

            out << track.bone << ' ' << track.keys.size() << '\n';

            float previous = -1.0f;

            for (const auto& key : track.keys) {
                if (!std::isfinite(key.time) || key.time < 0 ||
                    key.time <= previous || key.time > clip.duration + 1e-5f ||
                    !finiteTransform(key.local))
                    return false;

                out << key.time << ' ';
                if (!writeTransform(out, key.local)) return false;
                out << '\n';
                previous = key.time;
            }
        }
    }

    return static_cast<bool>(out);
}

bool readAnimations(std::vector<AnimationClip>& clips,
                    const fs::path& path) {
    std::ifstream in(path);
    if (!in) return false;

    std::string magic;
    int version = 0;
    std::size_t count = 0;

    if (!(in >> magic >> version >> count) ||
        magic != "CINEMATIC_ANIMATIONS" ||
        version != 1 || count > 10000)
        return false;

    std::size_t totalKeys = 0;

    for (std::size_t i = 0; i < count; ++i) {
        AnimationClip clip;
        std::size_t trackCount = 0;

        if (!(in >> std::quoted(clip.name)
              >> clip.duration >> trackCount) ||
            !std::isfinite(clip.duration) ||
            clip.duration < 0 || trackCount > 65536)
            return false;

        std::vector<bool> seen(65536, false);

        for (std::size_t j = 0; j < trackCount; ++j) {
            unsigned bone = 0;
            std::size_t keyCount = 0;

            if (!(in >> bone >> keyCount) ||
                bone > 65535 || keyCount == 0 ||
                keyCount > 1000000 ||
                totalKeys > 1000000 - keyCount ||
                seen[bone])
                return false;

            seen[bone] = true;
            totalKeys += keyCount;

            BoneTrack track;
            track.bone = static_cast<BoneId>(bone);
            track.keys.reserve(keyCount);

            float previous = -1.0f;

            for (std::size_t k = 0; k < keyCount; ++k) {
                BoneKeyframe key;

                if (!(in >> key.time) ||
                    !std::isfinite(key.time) ||
                    key.time < 0 || key.time <= previous ||
                    key.time > clip.duration + 1e-5f ||
                    !readTransform(in, key.local))
                    return false;

                previous = key.time;
                track.keys.push_back(key);
            }

            clip.tracks.push_back(std::move(track));
        }

        clips.push_back(std::move(clip));
    }

    in >> std::ws;
    return in.eof();
}

bool writeNodeGraph(const NodeGraph& graph, const fs::path& path) {
    if (!graph.validate() || graph.nodeCount() > 4096 ||
        graph.connectionCount() > 8192)
        return false;
    std::ofstream out(path);
    if (!out) return false;
    out << "CINEMATIC_NODE_GRAPH 1\n"
        << graph.nodeCount() << ' ' << graph.connectionCount() << '\n';
    for (const auto& node : graph.nodes()) {
        if (node.definition.inputs.size() > 64 ||
            node.definition.outputs.size() > 64)
            return false;
        out << node.id << ' ' << std::quoted(node.definition.name) << ' '
            << std::quoted(node.definition.category) << ' '
            << node.definition.inputs.size() << ' '
            << node.definition.outputs.size() << '\n';
        for (const auto& pin : node.definition.inputs)
            out << std::quoted(pin.name) << ' '
                << static_cast<unsigned>(pin.type) << '\n';
        for (const auto& pin : node.definition.outputs)
            out << std::quoted(pin.name) << ' '
                << static_cast<unsigned>(pin.type) << '\n';
    }
    for (const auto& connection : graph.connections())
        out << connection.sourceNode << ' '
            << std::quoted(connection.sourcePin) << ' '
            << connection.destinationNode << ' '
            << std::quoted(connection.destinationPin) << '\n';
    return static_cast<bool>(out);
}

bool readNodeGraph(NodeGraph& graph, const fs::path& path) {
    std::ifstream in(path);
    if (!in) return false;
    std::string magic;
    int version = 0;
    std::size_t nodeCount = 0, connectionCount = 0;
    if (!(in >> magic >> version >> nodeCount >> connectionCount) ||
        magic != "CINEMATIC_NODE_GRAPH" || version != 1 ||
        nodeCount > 4096 || connectionCount > 8192)
        return false;

    NodeGraph parsed;
    std::vector<std::pair<std::uint64_t, std::uint64_t>> idMap;
    idMap.reserve(nodeCount);
    const auto mapId = [&idMap](std::uint64_t oldId, std::uint64_t& newId) {
        for (const auto& pair : idMap) {
            if (pair.first == oldId) {
                newId = pair.second;
                return true;
            }
        }
        return false;
    };

    for (std::size_t i = 0; i < nodeCount; ++i) {
        std::uint64_t oldId = 0;
        std::string name, category;
        std::size_t inputCount = 0, outputCount = 0;
        if (!(in >> oldId >> std::quoted(name) >> std::quoted(category)
              >> inputCount >> outputCount) ||
            oldId == 0 || name.empty() || name.size() > 256 ||
            category.size() > 128 || inputCount > 64 || outputCount > 64)
            return false;
        for (const auto& pair : idMap)
            if (pair.first == oldId) return false;

        NodeDefinition definition;
        definition.name = std::move(name);
        definition.category = std::move(category);
        const auto readPins = [&in](std::vector<NodePin>& pins,
                                    std::size_t count) {
            pins.reserve(count);
            for (std::size_t p = 0; p < count; ++p) {
                NodePin pin;
                unsigned type = 0;
                if (!(in >> std::quoted(pin.name) >> type) ||
                    pin.name.empty() || pin.name.size() > 64 ||
                    type > static_cast<unsigned>(NodePinType::Shader))
                    return false;
                pin.type = static_cast<NodePinType>(type);
                pins.push_back(std::move(pin));
            }
            return true;
        };
        if (!readPins(definition.inputs, inputCount) ||
            !readPins(definition.outputs, outputCount))
            return false;
        const std::uint64_t newId = parsed.addNode(definition);
        if (!newId) return false;
        idMap.emplace_back(oldId, newId);
    }

    for (std::size_t i = 0; i < connectionCount; ++i) {
        std::uint64_t oldSource = 0, oldDestination = 0;
        std::string sourcePin, destinationPin;
        std::uint64_t source = 0, destination = 0;
        if (!(in >> oldSource >> std::quoted(sourcePin)
              >> oldDestination >> std::quoted(destinationPin)) ||
            !mapId(oldSource, source) || !mapId(oldDestination, destination) ||
            !parsed.connect(source, sourcePin, destination, destinationPin))
            return false;
    }
    in >> std::ws;
    if (!in.eof() || !parsed.validate()) return false;
    graph = std::move(parsed);
    return true;
}

}

bool Project::valid() const {
    if (name.empty() || name.size() > 1024) return false;

    for (const auto& node : scene.nodes()) {
        if (!finiteTransform(node.transform)) return false;

        if (node.material && !materials.find(node.material))
            return false;

        if (node.meshAsset && !meshes.find(node.meshAsset))
            return false;

        if (node.kind == NodeKind::Mesh && !node.meshAsset)
            return false;
    }

    for (const auto& m : materials.all()) {
        if (!m.id || !validMaterial(m)) return false;
    }

    if (!finiteVec(lighting.ambient) || !validVfxConfig(vfxEmitter) ||
        !materialGraph.validate()) return false;

    for (const auto& l : lighting.all()) {
        if (!validLight(l)) return false;
    }

    for (const auto& skeleton : skeletons) {
        if (!skeleton.valid() || skeleton.bones.size() > 32768)
            return false;

        for (const auto& bone : skeleton.bones) {
            if (!finiteTransform(bone.bindLocal)) return false;
        }
    }

    constexpr std::size_t maxTracks = 65536;
    constexpr std::size_t maxKeys = 1000000;

    for (const auto& clip : animations) {
        if (clip.name.empty() ||
            !std::isfinite(clip.duration) ||
            clip.duration < 0 ||
            clip.tracks.size() > maxTracks)
            return false;

        std::vector<bool> seen(65536, false);
        std::size_t totalKeys = 0;

        for (const auto& track : clip.tracks) {
            if (seen[track.bone] || track.keys.empty())
                return false;

            seen[track.bone] = true;

            if (track.keys.size() > maxKeys - totalKeys)
                return false;

            totalKeys += track.keys.size();

            float previous = -1.0f;

            for (const auto& key : track.keys) {
                if (!std::isfinite(key.time) ||
                    key.time < 0 ||
                    key.time <= previous ||
                    !finiteTransform(key.local))
                    return false;

                previous = key.time;
            }

            if (track.keys.back().time > clip.duration + 1e-5f)
                return false;
        }
    }

    return true;
}

bool Project::save(const std::string& directory) const {
    if (!valid() || directory.empty()) return false;

    const fs::path root(directory);
    const fs::path staging(root.string() + ".staging");
    const fs::path backup(root.string() + ".backup");

    std::error_code ec;

    fs::remove_all(staging, ec);
    if (ec) return false;

    const fs::path directories[] = {
        staging / "scene",
        staging / "assets" / "meshes",
        staging / "materials",
        staging / "lighting",
        staging / "animation",
        staging / "vfx",
        staging / "nodes"
    };

    for (const auto& dir : directories) {
        fs::create_directories(dir, ec);
        if (ec) {
            fs::remove_all(staging, ec);
            return false;
        }
    }

    if (!scene.save((staging / "scene" / "main.scene").string()))
        goto staging_failed;

    for (const auto& asset : meshes.all()) {
        const auto file = staging / "assets" / "meshes" /
            (std::to_string(asset.id) + ".mesh");

        if (!meshes.save(asset.id, file.string()))
            goto staging_failed;
    }

    if (!writeMaterials(materials,
                        staging / "materials" / "materials.dat"))
        goto staging_failed;

    if (!writeLighting(lighting,
                       staging / "lighting" / "lighting.dat"))
        goto staging_failed;

    if (!writeSkeletons(skeletons,
                        staging / "animation" / "skeletons.dat"))
        goto staging_failed;

    if (!writeAnimations(animations,
                         staging / "animation" / "clips.dat"))
        goto staging_failed;

    if (!writeVfxConfig(vfxEmitter,
                        staging / "vfx" / "emitter.dat"))
        goto staging_failed;

    if (!writeNodeGraph(materialGraph,
                        staging / "nodes" / "material_graph.dat"))
        goto staging_failed;

    {
        std::ofstream meta(staging / "project.meta");
        if (!meta) goto staging_failed;

        meta << "CINEMATIC_PROJECT 1\n"
             << std::quoted(name) << '\n';

        if (!meta) goto staging_failed;
    }

    // The new project is complete. Only now touch the old project.
    fs::remove_all(backup, ec);
    if (ec) goto staging_failed;

    {
        const bool hadOriginal = fs::exists(root, ec);
        if (ec) goto staging_failed;

        if (hadOriginal) {
            fs::rename(root, backup, ec);
            if (ec) goto staging_failed;
        }

        fs::rename(staging, root, ec);

        if (ec) {
            // Restore the previous project if replacement failed.
            if (hadOriginal) {
                std::error_code restoreError;
                fs::rename(backup, root, restoreError);
            }
            std::error_code cleanupError;
            fs::remove_all(staging, cleanupError);
            return false;
        }

        // Backup cleanup is best-effort after successful replacement.
        if (hadOriginal) {
            std::error_code cleanupError;
            fs::remove_all(backup, cleanupError);
        }
    }

    return true;

staging_failed:
    {
        std::error_code cleanupError;
        fs::remove_all(staging, cleanupError);
    }
    return false;
}

bool Project::load(const std::string& directory) {
    if (directory.empty()) return false;

    const fs::path root(directory);
    if (!fs::is_directory(root)) return false;

    Project parsed;

    {
        std::ifstream meta(root / "project.meta");
        std::string magic;
        int version = 0;

        if (!(meta >> magic >> version >>
              std::quoted(parsed.name)) ||
            magic != "CINEMATIC_PROJECT" ||
            version != 1)
            return false;

        meta >> std::ws;
        if (!meta.eof()) return false;
    }

    if (!parsed.scene.load(
            (root / "scene" / "main.scene").string()))
        return false;

    if (!readMaterials(parsed.materials,
            root / "materials" / "materials.dat"))
        return false;

    if (!readLighting(parsed.lighting,
            root / "lighting" / "lighting.dat"))
        return false;

    if (!readSkeletons(parsed.skeletons,
            root / "animation" / "skeletons.dat"))
        return false;

    if (!readAnimations(parsed.animations,
            root / "animation" / "clips.dat"))
        return false;

    const fs::path vfxFile = root / "vfx" / "emitter.dat";
    if (fs::exists(vfxFile) && !readVfxConfig(parsed.vfxEmitter, vfxFile))
        return false;

    const fs::path graphFile = root / "nodes" / "material_graph.dat";
    if (fs::exists(graphFile) &&
        !readNodeGraph(parsed.materialGraph, graphFile))
        return false;

    const fs::path meshDir = root / "assets" / "meshes";
    if (!fs::is_directory(meshDir)) return false;

    std::size_t meshCount = 0;

    for (const auto& entry : fs::directory_iterator(meshDir)) {
        if (!entry.is_regular_file()) continue;
        if (entry.path().extension() != ".mesh") continue;

        if (++meshCount > 100000) return false;

        std::ifstream in(entry.path());
        std::string magic;
        int version = 0;
        std::string meshName;
        std::size_t vertices = 0, triangles = 0;

        if (!(in >> magic >> version >>
              std::quoted(meshName) >> vertices >> triangles) ||
            magic != "CINEMATIC_MESH" || version != 1)
            return false;

        // Reuse the validated standalone mesh reader.
        // Parse the ID from the project filename.
        const std::string stem = entry.path().stem().string();
        std::uint32_t id = 0;

        try {
            std::size_t used = 0;
            const auto value = std::stoull(stem, &used);
            if (used != stem.size() ||
                value == 0 ||
                value > std::numeric_limits<std::uint32_t>::max())
                return false;
            id = static_cast<std::uint32_t>(value);
        } catch (...) {
            return false;
        }

        MeshAssetLibrary temporary;
        const auto imported = temporary.load(entry.path().string());
        const Mesh* mesh = temporary.find(imported);

        if (!mesh || !parsed.meshes.insert(id, *mesh))
            return false;
    }

    if (!parsed.valid()) return false;

    // Commit only after the complete project has passed validation.
    *this = std::move(parsed);
    return true;
}

}
