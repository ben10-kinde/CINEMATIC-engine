#include <jni.h>
#include <unordered_map>
#include <algorithm>
#include <limits>
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>

#include "gles_renderer.hpp"
#include "cinematic/scene.hpp"
#include "cinematic/scene_editor.hpp"
#include "cinematic/scene_hierarchy.hpp"
#include "cinematic/scene_editor_bridge.hpp"
#include "cinematic/asset.hpp"
#include "cinematic/material.hpp"
#include "cinematic/mesh.hpp"
#include "cinematic/scene_renderer.hpp"
#include "cinematic/viewport_controller.hpp"
#include "cinematic/raycast.hpp"
#include <sstream>
#include "cinematic/properties_inspector.hpp"
#include "cinematic/timeline.hpp"
#include "cinematic/world_fx.hpp"
#include "cinematic/project.hpp"
#include "cinematic/scripting_system.hpp"
#include "cinematic/obj_importer.hpp"
#include "cinematic/asset_formats.hpp"
#include "cinematic/diagnostics.hpp"
#include "cinematic/advanced_simulation.hpp"
#include "cinematic/ai_creation.hpp"
#include "cinematic/ai_engine.hpp"
#include "cinematic/ai_generation.hpp"
#include "cinematic/procedural_generation.hpp"
#include "cinematic/skinning.hpp"
#include "cinematic/animation.hpp"
#include "cinematic/animation_scene_runtime.hpp"
#include "cinematic/facial_rig.hpp"
#include "cinematic/physics.hpp"
#include "cinematic/node_graph.hpp"
#include "cinematic/node_graph_editor.hpp"

static cinematic::GLESRenderer renderer;
static cinematic::Camera camera;
static cinematic::ViewportController orbitCamera;
static cinematic::Scene scene;
static cinematic::Timeline transformTimeline{60.0f};
static cinematic::PropertiesInspector propertiesInspector(scene);
static cinematic::SceneEditor sceneEditor;
static cinematic::SceneHierarchy sceneHierarchy;
static cinematic::SceneEditorBridge sceneEditorBridge(
    scene, sceneEditor, sceneHierarchy);
static cinematic::ScriptingSystem scriptingSystem;
static bool scriptingInitialized = false;
static bool initializeScriptConsole();
static bool ensureVfxAssets();
static void updateVfx();
static void clearVfxEntities(bool synchronize);
static cinematic::MeshAssetLibrary meshLibrary;
static cinematic::MaterialLibrary materialLibrary;
static cinematic::SceneRenderFrame renderFrame;
static cinematic::PhysicsWorld physicsWorld;
static std::unordered_map<cinematic::EntityId, std::uint32_t> physicsBodies;
static bool physicsEnabled = false;
static std::uint32_t physicsGroundBody = 0;
static unsigned physicsCollisionCount = 0;


static std::unordered_map<cinematic::MeshAssetId,
                          cinematic::GpuMesh> gpuMeshes;

static cinematic::EntityId selectedEntity = 0;
static cinematic::MaterialId defaultMaterial = 0;
static int editMode = 0;
static int viewWidth = 1;
static int viewHeight = 1;
static bool ready = false;
static float volumetricDensity = 0.0f;
static float directionalLightIntensity = 1.0f;
static float volumetricWindX = 0.0f;
static float volumetricWindZ = 0.0f;
static float volumetricElapsed = 0.0f;
static int volumetricSteps = 6;
static cinematic::NodeGraph nodeGraph;
static cinematic::NodeGraphEditor nodeGraphEditor(nodeGraph);
static cinematic::ParticleEmitterConfig vfxConfig = [] {
    cinematic::ParticleEmitterConfig config;
    config.initialVelocity = {0.0f, 1.8f, 0.0f};
    config.gravity = {0.0f, -0.45f, 0.0f};
    config.emissionRate = 16.0f;
    config.particleLifetime = 1.6f;
    config.particleSize = 0.11f;
    config.maximumParticles = 48;
    config.seed = 73;
    return config;
}();
static cinematic::ParticleEmitter vfxEmitter;
static std::vector<cinematic::EntityId> vfxEntities;
static cinematic::MeshAssetId vfxMeshId = 0;
static cinematic::MaterialId vfxMaterialId = 0;
static bool vfxEnabled = false;
static cinematic::Diagnostics diagnostics{512};
static cinematic::Skeleton activeRig;
static cinematic::Mesh activeRigBindMesh;
static std::vector<cinematic::Transform> activeRigPose;
static cinematic::MeshAssetId activeRigMeshId = 0;
static cinematic::EntityId activeRigEntity = 0;
static std::uint64_t activeRigGeneration = 0;
static cinematic::AnimationClip activeRigClip;
static cinematic::AnimationClip rigBlendSourceClip;
static cinematic::Animator rigAnimator;
static cinematic::AnimationSceneRuntime animationRuntime;
static float rigBlendDurationSeconds = 0.25f;
static std::vector<cinematic::AnimationClip> rigAnimationClips;
static std::size_t activeRigClipIndex = 0;
static cinematic::FacialRig activeFacialRig;
static bool applyRigAnimationFrame(float frame);



static void resetPhysicsWorld() {
    physicsWorld = cinematic::PhysicsWorld{};
    physicsBodies.clear();
    physicsEnabled = false;
    physicsCollisionCount = 0;
    cinematic::RigidBody ground;
    ground.position = {0.0f, -0.5f, 0.0f};
    ground.halfExtents = {100.0f, 0.5f, 100.0f};
    ground.mass = 0.0f;
    ground.enabled = true;
    physicsGroundBody = physicsWorld.addBody(ground);
}

static void updatePhysics() {
    if (!physicsEnabled) return;
    const auto result = physicsWorld.step(1.0f / 60.0f);
    physicsCollisionCount = result.collisionCount;
    for (auto it = physicsBodies.begin(); it != physicsBodies.end();) {
        cinematic::SceneNode* node = scene.find(it->first);
        const cinematic::RigidBody* body = physicsWorld.findBody(it->second);
        if (!node || !body) {
            physicsWorld.removeBody(it->second);
            it = physicsBodies.erase(it);
            continue;
        }
        node->transform.position = {
            body->position.x, body->position.y, body->position.z};
        ++it;
    }
}

static const char* logLevelName(cinematic::LogLevel level) {
    switch (level) {
        case cinematic::LogLevel::Trace: return "TRACE";
        case cinematic::LogLevel::Debug: return "DEBUG";
        case cinematic::LogLevel::Info: return "INFO";
        case cinematic::LogLevel::Warning: return "WARN";
        case cinematic::LogLevel::Error: return "ERROR";
        case cinematic::LogLevel::Critical: return "CRITICAL";
    }
    return "UNKNOWN";
}

static void logMessage(cinematic::LogLevel level,
                       const std::string& category,
                       const std::string& message) {
    diagnostics.write(level, category, message);
}

static cinematic::Mesh makeSphere(
    const std::string& name, float radius = 1.0f) {

    using namespace cinematic;
    Mesh mesh;
    mesh.name = name;

    constexpr int rings = 16;
    constexpr int segments = 24;
    constexpr float pi = 3.14159265358979323846f;

    for (int y = 0; y <= rings; ++y) {
        const float v = static_cast<float>(y) / rings;
        const float phi = v * pi;

        for (int x = 0; x <= segments; ++x) {
            const float u = static_cast<float>(x) / segments;
            const float theta = u * 2.0f * pi;

            Vec3 normal{
                std::sin(phi) * std::cos(theta),
                std::cos(phi),
                std::sin(phi) * std::sin(theta)
            };

            MeshVertex vertex;
            vertex.position = {
                normal.x * radius,
                normal.y * radius,
                normal.z * radius
            };
            vertex.normal = normal;
            vertex.color = {1.0f, 1.0f, 1.0f};
            vertex.uv = {u, v};
            mesh.vertices.push_back(vertex);
        }
    }

    for (int y = 0; y < rings; ++y) {
        for (int x = 0; x < segments; ++x) {
            const std::uint32_t a =
                y * (segments + 1) + x;
            const std::uint32_t b = a + segments + 1;

            mesh.triangles.push_back({a, b, a + 1});
            mesh.triangles.push_back({a + 1, b, b + 1});
        }
    }

    return mesh;
}

static cinematic::Mesh makePlane() {
    using namespace cinematic;
    Mesh mesh;
    mesh.name = "Plane";

    const Vec3 positions[4] = {
        {-1, 0, -1}, {1, 0, -1},
        {1, 0, 1}, {-1, 0, 1}
    };

    const Vec2 uvs[4] = {
        {0, 0}, {1, 0}, {1, 1}, {0, 1}
    };

    for (int i = 0; i < 4; ++i) {
        MeshVertex vertex;
        vertex.position = positions[i];
        vertex.normal = {0, 1, 0};
        vertex.color = {1, 1, 1};
        vertex.uv = uvs[i];
        mesh.vertices.push_back(vertex);
    }

    mesh.triangles.push_back({0, 2, 1});
    mesh.triangles.push_back({0, 3, 2});
    return mesh;
}

static bool addObject(cinematic::Mesh mesh,
                      const std::string& objectName) {
    using namespace cinematic;

    if (!ready || !mesh.valid() || !defaultMaterial)
        return false;

    const MeshAssetId meshId = meshLibrary.create(mesh);
    if (!meshId) return false;

    GpuMesh gpu;
    if (!renderer.uploadMesh(mesh, gpu)) {
        meshLibrary.erase(meshId);
        return false;
    }

    EntityId entity = 0;
    if (!sceneEditorBridge.createSceneMeshEntity(
            objectName, 0, meshId, defaultMaterial, entity)) {
        renderer.releaseMesh(gpu);
        meshLibrary.erase(meshId);
        return false;
    }

    gpuMeshes.emplace(meshId, gpu);
    selectedEntity = entity;
    sceneEditorBridge.selectSceneEntity(entity);
    logMessage(cinematic::LogLevel::Info, "scene",
        "Created mesh object: " + objectName);
    return true;
}
 
static bool scriptNumber(const std::vector<cinematic::ScriptValue>& args,
                         std::size_t index, double& value) {
    if (index >= args.size()) return false;
    const auto* number = std::get_if<double>(&args[index]);
    if (!number || !std::isfinite(*number)) return false;
    value = *number;
    return true;
}

static bool scriptString(const std::vector<cinematic::ScriptValue>& args,
                         std::size_t index, std::string& value) {
    if (index >= args.size()) return false;
    const auto* string = std::get_if<std::string>(&args[index]);
    if (!string || string->empty()) return false;
    value = *string;
    return true;
}

static bool initializeScriptConsole() {
    if (scriptingInitialized) return true;
    const auto registerCommand = [](const std::string& name,
                                    std::uint64_t cost,
                                    std::function<bool(
                                        cinematic::ScriptInstance&,
                                        const std::vector<cinematic::ScriptValue>&)> execute) {
        cinematic::ScriptCommand command;
        command.name = name;
        command.cost = cost;
        command.execute = std::move(execute);
        return scriptingSystem.registerCommand(command);
    };

    if (!registerCommand("help", 1,
        [](cinematic::ScriptInstance&, const auto& args) {
            if (!args.empty()) return false;
            logMessage(cinematic::LogLevel::Info, "scripting",
                "Commands: help, create_cube, duplicate_selected, delete_selected, "
                "rename_selected NAME, select_next, set_light_intensity VALUE, "
                "start_vfx, stop_vfx, burst_particles");
            return true;
        }) ||
        !registerCommand("create_cube", 10,
        [](cinematic::ScriptInstance&, const auto& args) {
            if (!args.empty()) return false;
            return addObject(cinematic::makeBox("Script Cube", {0, 0, 0}, {1, 1, 1}),
                             "Script Cube");
        }) ||
        !registerCommand("create_sphere", 10,
        [](cinematic::ScriptInstance&, const auto& args) {
            if (!args.empty()) return false;
            return addObject(makeSphere("Script Sphere"), "Script Sphere");
        }) ||
        !registerCommand("create_plane", 10,
        [](cinematic::ScriptInstance&, const auto& args) {
            if (!args.empty()) return false;
            return addObject(makePlane(), "Script Plane");
        }) ||
        !registerCommand("duplicate_selected", 10,
        [](cinematic::ScriptInstance&, const auto& args) {
            if (!args.empty() || !selectedEntity) return false;
            cinematic::EntityId duplicate = 0;
            if (!sceneEditorBridge.duplicateSceneEntity(selectedEntity, duplicate))
                return false;
            selectedEntity = duplicate;
            sceneEditorBridge.selectSceneEntity(duplicate);
            return true;
        }) ||
        !registerCommand("delete_selected", 10,
        [](cinematic::ScriptInstance&, const auto& args) {
            if (!args.empty() || !selectedEntity ||
                !sceneEditorBridge.deleteSceneEntity(selectedEntity))
                return false;
            selectedEntity = 0;
            for (const auto& node : scene.nodes()) {
                if (node.kind == cinematic::NodeKind::Mesh) {
                    selectedEntity = node.id;
                    sceneEditorBridge.selectSceneEntity(selectedEntity);
                    break;
                }
            }
            return true;
        }) ||
        !registerCommand("rename_selected", 2,
        [](cinematic::ScriptInstance&, const auto& args) {
            std::string name;
            if (args.size() != 1 || !scriptString(args, 0, name) || !selectedEntity)
                return false;
            return sceneEditorBridge.renameSceneEntity(selectedEntity, name);
        }) ||
        !registerCommand("select_next", 1,
        [](cinematic::ScriptInstance&, const auto& args) {
            if (!args.empty()) return false;
            const auto& nodes = scene.nodes();
            std::size_t current = nodes.size();
            for (std::size_t i = 0; i < nodes.size(); ++i)
                if (nodes[i].id == selectedEntity) { current = i; break; }
            for (std::size_t offset = 1; offset <= nodes.size(); ++offset) {
                const std::size_t index = current == nodes.size()
                    ? offset - 1 : (current + offset) % nodes.size();
                if (nodes[index].kind != cinematic::NodeKind::Mesh) continue;
                if (!sceneEditorBridge.selectSceneEntity(nodes[index].id))
                    return false;
                selectedEntity = nodes[index].id;
                return true;
            }
            return false;
        }) ||
        !registerCommand("set_light_intensity", 1,
        [](cinematic::ScriptInstance&, const auto& args) {
            double value = 0.0;
            if (args.size() != 1 || !scriptNumber(args, 0, value) ||
                value < 0.0 || value > 3.0)
                return false;
            const float direction[3] = {-0.4f, -0.8f, -0.5f};
            const float color[3] = {1.0f, 0.92f, 0.80f};
            const float ambient[3] = {0.22f, 0.24f, 0.30f};
            directionalLightIntensity = static_cast<float>(value);
            renderer.setDirectionalLight(direction, color,
                directionalLightIntensity, ambient);
            return true;
        }) ||
        !registerCommand("start_vfx", 5,
        [](cinematic::ScriptInstance&, const auto& args) {
            if (!args.empty()) return false;
            if (vfxEnabled) return true;
            if (!ensureVfxAssets()) return false;
            auto config = vfxConfig;
            if (selectedEntity) {
                const auto* selected = scene.find(selectedEntity);
                if (selected) config.position = selected->transform.position;
            }
            vfxConfig = config;
            vfxEmitter = cinematic::ParticleEmitter(config);
            vfxEmitter.setEnabled(true);
            vfxEmitter.burst(20);
            vfxEnabled = true;
            updateVfx();
            return true;
        }) ||
        !registerCommand("stop_vfx", 2,
        [](cinematic::ScriptInstance&, const auto& args) {
            if (!args.empty()) return false;
            if (vfxEnabled) clearVfxEntities(true);
            return true;
        }) ||
        !registerCommand("burst_particles", 2,
        [](cinematic::ScriptInstance&, const auto& args) {
            if (!args.empty() || !vfxEnabled) return false;
            vfxEmitter.burst(16);
            updateVfx();
            return true;
        }))
        return false;

    cinematic::ScriptExtension extension;
    extension.name = "android_editor";
    extension.capabilities = {"scene.create", "scene.edit", "scene.select",
                              "lighting.configure", "vfx.control"};
    if (!scriptingSystem.registerExtension(extension) ||
        !scriptingSystem.createScript(1, "Android Editor Console", 10000) ||
        !scriptingSystem.start(1))
        return false;
    scriptingInitialized = true;
    return true;
}


static void clearVfxEntities(bool synchronize = true) {
    for (cinematic::EntityId id : vfxEntities) {
        scene.destroyNode(id, true);
        if (selectedEntity == id) {
            selectedEntity = 0;
            sceneEditor.clearSelection();
        }
    }
    vfxEntities.clear();
    vfxEmitter.clear();
    vfxEmitter.setEnabled(false);
    vfxEnabled = false;
    if (synchronize && ready)
        sceneEditorBridge.synchronize();
}

static bool ensureVfxAssets() {
    using namespace cinematic;
    if (!vfxMeshId) {
        Mesh mesh = makeBox("VFX Particle", {0, 0, 0}, {1, 1, 1});
        vfxMeshId = meshLibrary.create(mesh);
        if (!vfxMeshId) return false;
        GpuMesh gpu;
        const Mesh* stored = meshLibrary.find(vfxMeshId);
        if (!stored || !renderer.uploadMesh(*stored, gpu)) {
            meshLibrary.erase(vfxMeshId);
            vfxMeshId = 0;
            return false;
        }
        gpuMeshes.emplace(vfxMeshId, gpu);
    }
    if (!vfxMaterialId) {
        vfxMaterialId = materialLibrary.create(
            "VFX Ember",
            Material{0, "VFX Ember",
                {1.0f, 0.38f, 0.06f}, 0.35f, 0.0f,
                {1.0f, 0.12f, 0.01f}, 1.4f});
        if (!vfxMaterialId) return false;
    }
    return true;
}

static cinematic::EntityId createVfxEntity() {
    using namespace cinematic;
    const EntityId id = scene.createNode(
        "VFX Particle", 0, NodeKind::Mesh);
    if (!id || !scene.setMeshAsset(id, vfxMeshId) ||
        !scene.setMaterial(id, vfxMaterialId)) {
        if (id) scene.destroyNode(id, true);
        return 0;
    }
    return id;
}

static void updateVfx() {
    using namespace cinematic;
    if (!vfxEnabled) return;
    vfxEmitter.update(1.0f / 60.0f);
    const auto& particles = vfxEmitter.particles();
    bool hierarchyChanged = false;

    while (vfxEntities.size() > particles.size()) {
        const auto id = vfxEntities.back();
        scene.destroyNode(id, true);
        if (selectedEntity == id) {
            selectedEntity = 0;
            sceneEditor.clearSelection();
        }
        vfxEntities.pop_back();
        hierarchyChanged = true;
    }
    while (vfxEntities.size() < particles.size()) {
        const auto id = createVfxEntity();
        if (!id) break;
        vfxEntities.push_back(id);
        hierarchyChanged = true;
    }

    const std::size_t count = std::min(vfxEntities.size(), particles.size());
    for (std::size_t i = 0; i < count; ++i) {
        if (!scene.find(vfxEntities[i])) {
            if (selectedEntity == vfxEntities[i]) {
                selectedEntity = 0;
                sceneEditor.clearSelection();
            }
            const auto replacement = createVfxEntity();
            if (!replacement) continue;
            vfxEntities[i] = replacement;
            hierarchyChanged = true;
        }
        Transform transform;
        transform.position = particles[i].position;
        const float size = std::clamp(particles[i].size, 0.015f, 0.5f);
        transform.scale = {size, size, size};
        scene.setTransform(vfxEntities[i], transform);
    }

    if (hierarchyChanged)
        sceneEditorBridge.synchronize();
}

static bool createDefaultScene() {
    using namespace cinematic;

    scene = Scene{};
    meshLibrary = MeshAssetLibrary{};
    materialLibrary = MaterialLibrary{};
    gpuMeshes.clear();
    renderFrame.clear();
    selectedEntity = 0;
    activeRig = Skeleton{};
    activeRigBindMesh = Mesh{};
    activeRigPose.clear();
    activeRigMeshId = 0;
    activeRigEntity = 0;
    activeRigClip = cinematic::AnimationClip{};
    rigAnimator.stop();
    rigAnimationClips.clear();
    activeRigClipIndex = 0;
    ++activeRigGeneration;
    vfxEntities.clear();
    vfxEmitter.clear();
    vfxEmitter.setEnabled(false);
    vfxEnabled = false;
    vfxMeshId = 0;
    vfxMaterialId = 0;

    Mesh cube = makeBox("Cube", {0, 0, 0}, {2, 2, 2});
    if (!cube.valid()) return false;

    defaultMaterial = materialLibrary.create(
        "Painterly Blue",
        Material{
            0, "Painterly Blue",
            {0.15f, 0.65f, 0.95f},
            0.55f, 0.05f, {0, 0, 0}, 0
        }
    );

    if (!defaultMaterial) return false;

    const MeshAssetId meshId = meshLibrary.create(cube);
    if (!meshId) return false;

    selectedEntity =
        scene.createNode("Cube", 0, NodeKind::Mesh);

    if (!selectedEntity ||
        !scene.setMeshAsset(selectedEntity, meshId) ||
        !scene.setMaterial(selectedEntity, defaultMaterial))
        return false;

    const Mesh* source = meshLibrary.find(meshId);
    if (!source) return false;

    GpuMesh gpu;
    if (!renderer.uploadMesh(*source, gpu)) return false;

    gpuMeshes.emplace(meshId, gpu);

    if (!sceneEditorBridge.synchronize() ||
        !sceneEditorBridge.selectSceneEntity(selectedEntity))
        return false;

    return true;
}


static bool buildPickingWorldMatrix(
    cinematic::EntityId id,
    cinematic::Mat4& output,
    int depth = 0) {

    if (depth > 64) return false;

    const auto* node = scene.find(id);
    if (!node) return false;

    const cinematic::Mat4 local = node->transform.matrix();

    if (!node->parent) {
        output = local;
        return cinematic::finite(output);
    }

    cinematic::Mat4 parentWorld;
    if (!buildPickingWorldMatrix(
            node->parent, parentWorld, depth + 1))
        return false;

    output = parentWorld * local;
    return cinematic::finite(output);
}

static bool pickViewport(
    float screenX,
    float screenY,
    int selectionMode) {

    using namespace cinematic;

    if (!ready || viewWidth <= 0 || viewHeight <= 0 ||
        !std::isfinite(screenX) || !std::isfinite(screenY))
        return false;

    const float aspect =
        static_cast<float>(viewWidth) /
        static_cast<float>(viewHeight);
    const float ndcX = 2.0f * screenX /
        static_cast<float>(viewWidth) - 1.0f;
    const float ndcY = 1.0f - 2.0f * screenY /
        static_cast<float>(viewHeight);

    const Mat4 viewProjection =
        orbitCamera.viewProjection(camera, aspect);
    Mat4 inverseViewProjection;
    if (!finite(viewProjection) ||
        !inverse(viewProjection, inverseViewProjection))
        return false;

    const Vec3 nearPoint = transformPoint(
        inverseViewProjection, {ndcX, ndcY, -1.0f});
    const Vec3 farPoint = transformPoint(
        inverseViewProjection, {ndcX, ndcY, 1.0f});
    const Vec3 worldDirection =
        (farPoint - nearPoint).normalized();

    if (!finite(nearPoint) || !finite(worldDirection) ||
        worldDirection.length() < 1.0e-7f)
        return false;

    float closestDistance = 1.0e30f;
    EntityId closestEntity = 0;
    std::uint32_t closestFace = 0;
    Vec3 closestLocalHit{};

    for (const SceneNode& node : scene.nodes()) {
        if (node.kind != NodeKind::Mesh || !node.meshAsset)
            continue;

        const Mesh* mesh = meshLibrary.find(node.meshAsset);
        if (!mesh || !mesh->valid())
            continue;

        Mat4 world;
        if (!buildPickingWorldMatrix(node.id, world))
            continue;
        Mat4 inverseWorld;
        if (!inverse(world, inverseWorld))
            continue;

        const Vec3 localOrigin =
            transformPoint(inverseWorld, nearPoint);
        const Vec3 localFar =
            transformPoint(inverseWorld, farPoint);
        const Vec3 localDirection =
            (localFar - localOrigin).normalized();

        if (!finite(localOrigin) || !finite(localDirection) ||
            localDirection.length() < 1.0e-7f)
            continue;

        RayHit localHit{};
        if (!raycastMesh(
                *mesh, Ray{localOrigin, localDirection}, localHit))
            continue;

        const Vec3 worldHit =
            transformPoint(world, localHit.position);
        const float worldDistance =
            (worldHit - nearPoint).length();

        if (!std::isfinite(worldDistance) ||
            worldDistance >= closestDistance)
            continue;

        closestDistance = worldDistance;
        closestEntity = node.id;
        closestFace = localHit.faceIndex;
        closestLocalHit = localHit.position;
    }

    if (!closestEntity ||
        !sceneEditorBridge.selectSceneEntity(closestEntity))
        return false;

    selectedEntity = closestEntity;
    if (selectionMode < 0)
        return true;

    SceneNode* node = scene.find(closestEntity);
    if (!node || !node->meshAsset)
        return false;
    Mesh* mesh = meshLibrary.find(node->meshAsset);
    if (!mesh || closestFace >= mesh->triangles.size())
        return false;

    const MeshTriangle face = mesh->triangles[closestFace];
    auto distanceSquared = [](const Vec3& a, const Vec3& b) {
        const Vec3 d = a - b;
        return d.x*d.x + d.y*d.y + d.z*d.z;
    };

    if (selectionMode == 0) {
        const std::uint32_t indices[] = {face.a, face.b, face.c};
        std::uint32_t best = indices[0];
        float bestDistance = distanceSquared(
            mesh->vertices[best].position, closestLocalHit);
        for (std::uint32_t index : indices) {
            const float d = distanceSquared(
                mesh->vertices[index].position, closestLocalHit);
            if (d < bestDistance) {
                bestDistance = d;
                best = index;
            }
        }
        return mesh->selectVertex(best, false);
    }

    if (selectionMode == 1) {
        const auto edges = mesh->edges();
        if (edges.empty()) return false;
        std::uint32_t bestIndex = 0;
        float bestDistance = 1.0e30f;
        for (std::uint32_t i = 0; i < edges.size(); ++i) {
            const auto& edge = edges[i];
            const Vec3 a = mesh->vertices[edge.a].position;
            const Vec3 b = mesh->vertices[edge.b].position;
            const Vec3 ab = b - a;
            const float denominator =
                ab.x*ab.x + ab.y*ab.y + ab.z*ab.z;
            const Vec3 ap = closestLocalHit - a;
            const float numerator =
                ap.x*ab.x + ap.y*ab.y + ap.z*ab.z;
            const float t = denominator > 1.0e-12f
                ? std::clamp(numerator / denominator, 0.0f, 1.0f)
                : 0.0f;
            const Vec3 nearest = a + ab * t;
            const float d = distanceSquared(nearest, closestLocalHit);
            if (d < bestDistance) {
                bestDistance = d;
                bestIndex = i;
            }
        }
        return mesh->selectEdge(bestIndex, false);
    }

    if (selectionMode == 2)
        return mesh->selectFace(closestFace, false);

    return false;
}

extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_init(JNIEnv*, jclass) {
    ready = false;

    if (!renderer.initialize(viewWidth, viewHeight)) {
        logMessage(cinematic::LogLevel::Critical, "renderer",
            "OpenGL ES renderer initialization failed");
        return;
    }

    const float lightDirection[3] = {-0.4f, -0.8f, -0.5f};
    const float lightColor[3] = {1.0f, 0.92f, 0.80f};
    const float ambient[3] = {0.22f, 0.24f, 0.30f};
    const float fogColor[3] = {0.035f, 0.045f, 0.065f};
    const float baseColor[3] = {1, 1, 1};
    const float emission[3] = {0, 0, 0};

    renderer.setMaterial(baseColor, 0.55f, 0.05f, emission, 0);
    directionalLightIntensity = 1.2f;
    renderer.setDirectionalLight(
        lightDirection, lightColor, directionalLightIntensity, ambient);
    renderer.setPainterlyStyle(
        5.0f, 0.35f, 0.18f, fogColor,
        0.015f, 1.08f, 1.10f);
    volumetricElapsed = 0.0f;
    renderer.setVolumetricWeather(0.0f, 0.0f, 0.0f, 0.0f, 0);

    resetPhysicsWorld();
    ready = true;
    if (!createDefaultScene()) {
        logMessage(cinematic::LogLevel::Critical, "scene",
            "Default scene initialization failed");
        ready = false;
        renderer.shutdown();
    } else {
        logMessage(cinematic::LogLevel::Info, "engine",
            "CINEMATIC native renderer initialized");
        if (!initializeScriptConsole())
            logMessage(cinematic::LogLevel::Warning, "scripting",
                "Editor scripting commands could not be initialized");
    }
}

extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_resize(
    JNIEnv*, jclass, jint width, jint height) {

    viewWidth = width > 0 ? width : 1;
    viewHeight = height > 0 ? height : 1;

    if (ready)
        renderer.resize(viewWidth, viewHeight);
}

extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_render(JNIEnv*, jclass) {
    if (!ready) return;

    if (transformTimeline.playing()) {
        transformTimeline.advance(1.0f / 60.0f, scene);
        if (rigAnimator.playing() || rigAnimator.blending())
            rigAnimator.update(1.0f / 60.0f);
        const float frame = transformTimeline.currentFrame();
        if (!applyRigAnimationFrame(frame)) {
            logMessage(cinematic::LogLevel::Warning, "animation",
                "Rig animation pose could not be applied during playback");
        }
    }
    updatePhysics();
    updateVfx();

    volumetricElapsed += 1.0f / 60.0f;
    renderer.setVolumetricWeather(volumetricDensity, volumetricWindX,
        volumetricWindZ, volumetricElapsed, volumetricSteps);
    renderer.beginFrame();

    const float aspect =
        static_cast<float>(viewWidth) /
        static_cast<float>(viewHeight);

    if (!renderFrame.build(
            scene, meshLibrary, materialLibrary,
            orbitCamera, camera, aspect))
        return;

    renderer.drawScene(renderFrame, gpuMeshes);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_setCameraProjection(
    JNIEnv*, jclass, jint projection) {
    if (!ready || (projection != 0 && projection != 1))
        return JNI_FALSE;
    camera.orthographic = projection == 1;
    logMessage(cinematic::LogLevel::Info, "camera",
        camera.orthographic ? "Orthographic viewport projection enabled" :
                              "Perspective viewport projection enabled");
    return JNI_TRUE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_setCameraLens(
    JNIEnv*, jclass, jfloat fovDegrees, jfloat nearPlane,
    jfloat farPlane, jfloat orthographicHeight) {
    if (!ready || !std::isfinite(fovDegrees) ||
        !std::isfinite(nearPlane) || !std::isfinite(farPlane) ||
        !std::isfinite(orthographicHeight) ||
        fovDegrees < 5.0f || fovDegrees > 170.0f ||
        nearPlane < 0.01f || nearPlane > 10.0f ||
        farPlane <= nearPlane || farPlane > 100000.0f ||
        orthographicHeight < 0.1f || orthographicHeight > 1000.0f)
        return JNI_FALSE;

    camera.verticalFovRadians = fovDegrees * 0.01745329251994329577f;
    camera.nearPlane = nearPlane;
    camera.farPlane = farPlane;
    camera.orthographicHeight = orthographicHeight;
    logMessage(cinematic::LogLevel::Info, "camera",
        "Camera lens settings updated");
    return JNI_TRUE;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_getCameraLens(JNIEnv* env, jclass) {
    std::ostringstream output;
    output << camera.verticalFovRadians * 57.29577951308232f << "|"
           << camera.nearPlane << "|" << camera.farPlane << "|"
           << camera.orthographicHeight;
    const std::string values = output.str();
    return env->NewStringUTF(values.c_str());
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_frameSelected(JNIEnv*, jclass) {
    if (!ready || !selectedEntity) return JNI_FALSE;
    const cinematic::SceneNode* node = scene.find(selectedEntity);
    if (!node) return JNI_FALSE;
    const auto& scale = node->transform.scale;
    const float radius = std::max({std::fabs(scale.x),
        std::fabs(scale.y), std::fabs(scale.z), 1.0f});
    return orbitCamera.frame(node->transform.position, radius)
        ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_setCameraView(
    JNIEnv*, jclass, jint preset) {
    if (!ready || preset < 0 || preset > 5)
        return JNI_FALSE;
    return orbitCamera.setPreset(
        static_cast<cinematic::ViewPreset>(preset)) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_orbit(
    JNIEnv*, jclass, jfloat dx, jfloat dy) {
    orbitCamera.orbit(dx, dy, 0.006f);
}

extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_zoom(
    JNIEnv*, jclass, jfloat factor) {
    if (std::isfinite(factor) && factor > 0.0f)
        orbitCamera.zoom(factor);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_pickViewport(
    JNIEnv*, jclass, jfloat x, jfloat y, jint selectionMode) {
    return pickViewport(x, y, selectionMode) ? JNI_TRUE : JNI_FALSE;
}


extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_setEditMode(
    JNIEnv*, jclass, jint mode) {
    if (mode >= 0 && mode <= 2)
        editMode = mode;
}

extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_editSelected(
    JNIEnv*, jclass, jfloat x, jfloat y, jfloat z) {

    if (!ready || !selectedEntity ||
        !std::isfinite(x) || !std::isfinite(y) ||
        !std::isfinite(z))
        return;

    cinematic::SceneNode* node = scene.find(selectedEntity);
    if (!node) return;

    cinematic::Transform transform = node->transform;

    if (editMode == 0) {
        transform.position.x += x;
        transform.position.y += y;
        transform.position.z += z;
    } else if (editMode == 1) {
        transform.rotationEuler.x += x;
        transform.rotationEuler.y += y;
        transform.rotationEuler.z += z;
    } else {
        transform.scale.x = std::clamp(
            transform.scale.x * (1.0f + x), 0.05f, 100.0f);
        transform.scale.y = std::clamp(
            transform.scale.y * (1.0f + y), 0.05f, 100.0f);
        transform.scale.z = std::clamp(
            transform.scale.z * (1.0f + z), 0.05f, 100.0f);
    }

    if (std::isfinite(transform.position.x) &&
        std::isfinite(transform.position.y) &&
        std::isfinite(transform.position.z) &&
        std::isfinite(transform.rotationEuler.x) &&
        std::isfinite(transform.rotationEuler.y) &&
        std::isfinite(transform.rotationEuler.z) &&
        std::isfinite(transform.scale.x) &&
        std::isfinite(transform.scale.y) &&
        std::isfinite(transform.scale.z)) {

        const cinematic::EntityId entity = selectedEntity;
        const cinematic::Transform previous = node->transform;
        const cinematic::Transform updated = transform;

        cinematic::EditorCommand command;
        command.label = editMode == 0 ? "Move object" :
                        editMode == 1 ? "Rotate object" :
                                        "Scale object";

        command.redo = [entity, updated]() {
            return scene.setTransform(entity, updated);
        };

        command.undo = [entity, previous]() {
            return scene.setTransform(entity, previous);
        };

        sceneEditor.execute(std::move(command));
    }
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_createPrimitive(
    JNIEnv*, jclass, jint type) {

    if (!ready) return JNI_FALSE;

    if (type == 0)
        return addObject(
            cinematic::makeBox("Cube", {0, 0, 0}, {2, 2, 2}),
            "Cube") ? JNI_TRUE : JNI_FALSE;

    if (type == 1)
        return addObject(makeSphere("Sphere"), "Sphere")
            ? JNI_TRUE : JNI_FALSE;

    if (type == 2)
        return addObject(makePlane(), "Plane")
            ? JNI_TRUE : JNI_FALSE;

    return JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_selectSceneEntities(
    JNIEnv* env, jclass, jlongArray entityIds) {
    if (!ready || !entityIds) return JNI_FALSE;
    const jsize count = env->GetArrayLength(entityIds);
    if (count < 1 || count > 64) return JNI_FALSE;
    std::vector<jlong> raw(static_cast<std::size_t>(count));
    env->GetLongArrayRegion(entityIds, 0, count, raw.data());
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        return JNI_FALSE;
    }
    std::vector<cinematic::EntityId> ids;
    ids.reserve(static_cast<std::size_t>(count));
    for (jlong value : raw) {
        if (value <= 0) return JNI_FALSE;
        ids.push_back(static_cast<cinematic::EntityId>(value));
    }
    if (!sceneEditorBridge.selectSceneEntities(ids))
        return JNI_FALSE;
    selectedEntity = ids.back();
    return JNI_TRUE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_clearSceneSelection(JNIEnv*, jclass) {
    if (!ready) return JNI_FALSE;
    sceneEditor.clearSelection();
    selectedEntity = 0;
    return JNI_TRUE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_duplicateSelected(
    JNIEnv*, jclass) {

    if (!ready || !selectedEntity) return JNI_FALSE;

    cinematic::EntityId copy = 0;
    if (!sceneEditorBridge.duplicateSceneEntity(
            selectedEntity, copy))
        return JNI_FALSE;

    selectedEntity = copy;
    return sceneEditorBridge.selectSceneEntity(copy)
        ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_deleteSelected(
    JNIEnv*, jclass) {

    if (!ready || !selectedEntity) return JNI_FALSE;

    if (!sceneEditorBridge.deleteSceneEntity(selectedEntity))
        return JNI_FALSE;

    selectedEntity = 0;

    for (const auto& node : scene.nodes()) {
        if (node.kind == cinematic::NodeKind::Mesh) {
            selectedEntity = node.id;
            sceneEditorBridge.selectSceneEntity(selectedEntity);
            break;
        }
    }

    return JNI_TRUE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_selectNext(
    JNIEnv*, jclass) {

    if (!ready) return JNI_FALSE;

    const auto& nodes = scene.nodes();
    if (nodes.empty()) return JNI_FALSE;

    std::size_t current = nodes.size();

    for (std::size_t i = 0; i < nodes.size(); ++i) {
        if (nodes[i].id == selectedEntity) {
            current = i;
            break;
        }
    }

    for (std::size_t offset = 1; offset <= nodes.size(); ++offset) {
        const std::size_t i =
            current == nodes.size()
                ? offset - 1
                : (current + offset) % nodes.size();

        if (nodes[i].kind == cinematic::NodeKind::Mesh) {
            if (!sceneEditorBridge.selectSceneEntity(nodes[i].id))
                return JNI_FALSE;
            selectedEntity = nodes[i].id;
            return JNI_TRUE;
        }
    }

    return JNI_FALSE;
}


static bool applyMeshSnapshot(
    cinematic::MeshAssetId id,
    const cinematic::Mesh& snapshot) {

    if (!id || !snapshot.valid())
        return false;

    cinematic::GpuMesh replacement;
    if (!renderer.uploadMesh(snapshot, replacement))
        return false;

    if (!meshLibrary.update(id, snapshot)) {
        renderer.releaseMesh(replacement);
        return false;
    }

    auto found = gpuMeshes.find(id);
    if (found != gpuMeshes.end()) {
        renderer.releaseMesh(found->second);
        found->second = replacement;
    } else {
        gpuMeshes.emplace(id, replacement);
    }

    return true;
}

static bool commitEditedMesh(
    cinematic::SceneNode* node,
    const cinematic::Mesh& edited) {

    if (!node || !edited.valid())
        return false;

    const auto id = node->meshAsset;
    if (!id)
        return false;

    const auto* current = meshLibrary.find(id);
    if (!current)
        return false;

    const cinematic::Mesh before = *current;
    const cinematic::Mesh after = edited;

    cinematic::EditorCommand command;
    command.label = "Edit mesh";
    command.redo = [id, after]() {
        return applyMeshSnapshot(id, after);
    };
    command.undo = [id, before]() {
        return applyMeshSnapshot(id, before);
    };

    return sceneEditor.execute(std::move(command));
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_selectMeshElement(
    JNIEnv*, jclass, jint kind, jint index, jboolean additive) {

    if (!ready || !selectedEntity || index < 0)
        return JNI_FALSE;

    auto* node = scene.find(selectedEntity);
    if (!node || !node->meshAsset)
        return JNI_FALSE;

    auto* mesh = meshLibrary.find(node->meshAsset);
    if (!mesh) return JNI_FALSE;

    bool result = false;
    const auto i = static_cast<std::uint32_t>(index);

    if (kind == 0)
        result = mesh->selectVertex(i, additive == JNI_TRUE);
    else if (kind == 1)
        result = mesh->selectEdge(i, additive == JNI_TRUE);
    else if (kind == 2)
        result = mesh->selectFace(i, additive == JNI_TRUE);

    return result ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_clearMeshSelection(
    JNIEnv*, jclass) {

    if (!ready || !selectedEntity) return;

    auto* node = scene.find(selectedEntity);
    if (!node || !node->meshAsset) return;

    auto* mesh = meshLibrary.find(node->meshAsset);
    if (mesh) mesh->clearSelection();
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_moveMeshSelection(
    JNIEnv*, jclass, jfloat x, jfloat y, jfloat z) {

    if (!ready || !selectedEntity ||
        !std::isfinite(x) || !std::isfinite(y) ||
        !std::isfinite(z))
        return JNI_FALSE;

    auto* node = scene.find(selectedEntity);
    if (!node || !node->meshAsset) return JNI_FALSE;

    const auto* source = meshLibrary.find(node->meshAsset);
    if (!source) return JNI_FALSE;

    cinematic::Mesh edited = *source;
    if (!edited.moveSelected({x, y, z}))
        return JNI_FALSE;

    return commitEditedMesh(node, edited) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_extrudeSelectedFace(
    JNIEnv*, jclass, jfloat distance) {

    if (!ready || !selectedEntity || !std::isfinite(distance))
        return JNI_FALSE;

    auto* node = scene.find(selectedEntity);
    if (!node || !node->meshAsset) return JNI_FALSE;

    const auto* source = meshLibrary.find(node->meshAsset);
    if (!source) return JNI_FALSE;

    cinematic::Mesh edited = *source;
    if (edited.selectedFaces.empty() ||
        !edited.extrudeFace(
            edited.selectedFaces.front(), {0, distance, 0}))
        return JNI_FALSE;

    return commitEditedMesh(node, edited) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_insetSelectedFace(
    JNIEnv*, jclass, jfloat amount) {

    if (!ready || !selectedEntity || !std::isfinite(amount))
        return JNI_FALSE;

    auto* node = scene.find(selectedEntity);
    if (!node || !node->meshAsset) return JNI_FALSE;

    const auto* source = meshLibrary.find(node->meshAsset);
    if (!source) return JNI_FALSE;

    cinematic::Mesh edited = *source;
    if (edited.selectedFaces.empty() ||
        !edited.insetFace(edited.selectedFaces.front(), amount))
        return JNI_FALSE;

    return commitEditedMesh(node, edited) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_subdivideSelectedMesh(
    JNIEnv*, jclass) {

    if (!ready || !selectedEntity) return JNI_FALSE;

    auto* node = scene.find(selectedEntity);
    if (!node || !node->meshAsset) return JNI_FALSE;

    const auto* source = meshLibrary.find(node->meshAsset);
    if (!source) return JNI_FALSE;

    cinematic::Mesh edited = *source;
    if (!edited.subdivide())
        return JNI_FALSE;

    return commitEditedMesh(node, edited) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_recalculateMeshNormals(
    JNIEnv*, jclass) {

    if (!ready || !selectedEntity) return JNI_FALSE;

    auto* node = scene.find(selectedEntity);
    if (!node || !node->meshAsset) return JNI_FALSE;

    const auto* source = meshLibrary.find(node->meshAsset);
    if (!source) return JNI_FALSE;

    cinematic::Mesh edited = *source;
    if (!edited.recalculateNormals())
        return JNI_FALSE;

    return commitEditedMesh(node, edited) ? JNI_TRUE : JNI_FALSE;
}


static void recoverEditorSelection() {
    sceneEditorBridge.synchronize();

    if (selectedEntity && scene.find(selectedEntity)) {
        sceneEditorBridge.selectSceneEntity(selectedEntity);
        return;
    }

    selectedEntity = 0;

    for (const auto& node : scene.nodes()) {
        if (node.kind == cinematic::NodeKind::Mesh) {
            selectedEntity = node.id;
            sceneEditorBridge.selectSceneEntity(selectedEntity);
            break;
        }
    }
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_undo(JNIEnv*, jclass) {
    if (!ready || !sceneEditor.canUndo())
        return JNI_FALSE;

    if (!sceneEditor.undo())
        return JNI_FALSE;

    recoverEditorSelection();
    return JNI_TRUE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_redo(JNIEnv*, jclass) {
    if (!ready || !sceneEditor.canRedo())
        return JNI_FALSE;

    if (!sceneEditor.redo())
        return JNI_FALSE;

    recoverEditorSelection();
    return JNI_TRUE;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_getSelectedName(
    JNIEnv* env, jclass) {

    if (!ready || !selectedEntity)
        return env->NewStringUTF("No object selected");

    const cinematic::SceneNode* node =
        scene.find(selectedEntity);

    return env->NewStringUTF(
        node ? node->name.c_str() : "No object selected");
}


extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_addTransformKeyframe(
    JNIEnv*, jclass) {
    if (!ready || !selectedEntity)
        return JNI_FALSE;

    auto* node = scene.find(selectedEntity);
    if (!node)
        return JNI_FALSE;

    auto& track = transformTimeline.getOrCreateTrack(selectedEntity);
    cinematic::TransformKeyframe key;
    key.frame = transformTimeline.currentFrame();
    key.value = node->transform;
    key.interpolation = cinematic::KeyframeInterpolation::Linear;

    return track.setKeyframe(key) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_seekTimeline(
    JNIEnv*, jclass, jfloat frame) {
    if (!ready || !std::isfinite(frame) || frame < 0.0f)
        return JNI_FALSE;

    transformTimeline.seek(frame);
    transformTimeline.evaluate(scene);
    if (activeRigEntity && activeRigEntity == selectedEntity &&
        (rigAnimator.playing() || rigAnimator.blending())) {
        const float rate = transformTimeline.frameRate();
        if (rate > 0.0f) rigAnimator.seek(frame / rate);
    }
    return applyRigAnimationFrame(frame) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_playTimeline(
    JNIEnv*, jclass) {
    if (ready)
        transformTimeline.play();
}

extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_pauseTimeline(
    JNIEnv*, jclass) {
    transformTimeline.pause();
}

extern "C" JNIEXPORT jfloat JNICALL
Java_com_cinematic_engine_NativeBridge_advanceTimeline(
    JNIEnv*, jclass, jfloat deltaSeconds) {
    if (!ready || !std::isfinite(deltaSeconds) || deltaSeconds < 0.0f)
        return transformTimeline.currentFrame();

    transformTimeline.advance(deltaSeconds, scene);
    const float frame = transformTimeline.currentFrame();
    if (!applyRigAnimationFrame(frame))
        logMessage(cinematic::LogLevel::Warning, "animation",
            "Could not apply rig animation pose");
    return frame;
}

extern "C" JNIEXPORT jfloat JNICALL
Java_com_cinematic_engine_NativeBridge_getTimelineFrame(
    JNIEnv*, jclass) {
    return transformTimeline.currentFrame();
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_getSelectedProperties(
    JNIEnv* env, jclass) {
    if (!ready || !selectedEntity)
        return env->NewStringUTF("No object selected");

    propertiesInspector.select(selectedEntity);
    cinematic::SceneObjectProperties properties;
    if (!propertiesInspector.inspect(properties))
        return env->NewStringUTF("Object properties unavailable");

    std::ostringstream output;
    output << properties.name
           << " | ID: " << properties.id
           << " | Children: " << properties.childCount
           << " | Parent: " << properties.parent
           << " | Mesh: " << properties.meshAsset
           << " | Material: " << properties.material
           << "\nPosition: "
           << properties.transform.position.x << ", "
           << properties.transform.position.y << ", "
           << properties.transform.position.z
           << "\nRotation: "
           << properties.transform.rotationEuler.x << ", "
           << properties.transform.rotationEuler.y << ", "
           << properties.transform.rotationEuler.z
           << "\nScale: "
           << properties.transform.scale.x << ", "
           << properties.transform.scale.y << ", "
           << properties.transform.scale.z;

    const std::string value = output.str();
    return env->NewStringUTF(value.c_str());
}


extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_getSelectedMaterial(
    JNIEnv* env, jclass) {
    if (!ready || !selectedEntity)
        return env->NewStringUTF("");
    const auto* node = scene.find(selectedEntity);
    if (!node || !node->material)
        return env->NewStringUTF("");
    const auto* material = materialLibrary.find(node->material);
    if (!material) return env->NewStringUTF("");

    std::ostringstream output;
    output << material->baseColor.x << "|"
           << material->baseColor.y << "|"
           << material->baseColor.z << "|"
           << material->roughness << "|"
           << material->metallic;
    const std::string value = output.str();
    return env->NewStringUTF(value.c_str());
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_setSelectedMaterial(
    JNIEnv*, jclass,
    jfloat red, jfloat green, jfloat blue,
    jfloat roughness, jfloat metallic) {
    if (!ready || !selectedEntity)
        return JNI_FALSE;

    const float values[] = {red, green, blue, roughness, metallic};
    for (float value : values)
        if (!std::isfinite(value))
            return JNI_FALSE;

    const auto* node = scene.find(selectedEntity);
    if (!node || !node->material)
        return JNI_FALSE;
    const cinematic::MaterialId id = node->material;
    const auto* current = materialLibrary.find(id);
    if (!current) return JNI_FALSE;

    const cinematic::Material before = *current;
    cinematic::Material after = before;
    after.baseColor = {
        std::clamp(red, 0.0f, 1.0f),
        std::clamp(green, 0.0f, 1.0f),
        std::clamp(blue, 0.0f, 1.0f)
    };
    after.roughness = std::clamp(roughness, 0.0f, 1.0f);
    after.metallic = std::clamp(metallic, 0.0f, 1.0f);

    cinematic::EditorCommand command;
    command.label = "Edit material";
    command.redo = [id, after]() {
        return materialLibrary.update(id, after);
    };
    command.undo = [id, before]() {
        return materialLibrary.update(id, before);
    };
    return sceneEditor.execute(std::move(command))
        ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_getSelectedTransform(
    JNIEnv* env, jclass) {
    if (!ready || !selectedEntity)
        return env->NewStringUTF("");
    const auto* node = scene.find(selectedEntity);
    if (!node) return env->NewStringUTF("");

    const auto& t = node->transform;
    std::ostringstream output;
    output << t.position.x << "|" << t.position.y << "|" << t.position.z
           << "|" << t.rotationEuler.x << "|" << t.rotationEuler.y
           << "|" << t.rotationEuler.z << "|" << t.scale.x << "|"
           << t.scale.y << "|" << t.scale.z;
    const std::string value = output.str();
    return env->NewStringUTF(value.c_str());
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_setSelectedTransform(
    JNIEnv*, jclass,
    jfloat px, jfloat py, jfloat pz,
    jfloat rx, jfloat ry, jfloat rz,
    jfloat sx, jfloat sy, jfloat sz) {
    if (!ready || !selectedEntity)
        return JNI_FALSE;

    const float values[] = {px, py, pz, rx, ry, rz, sx, sy, sz};
    for (float value : values)
        if (!std::isfinite(value))
            return JNI_FALSE;

    auto* node = scene.find(selectedEntity);
    if (!node) return JNI_FALSE;

    const cinematic::EntityId entity = selectedEntity;
    const cinematic::Transform before = node->transform;
    cinematic::Transform after = before;
    after.position = {px, py, pz};
    after.rotationEuler = {rx, ry, rz};
    after.scale = {
        std::clamp(sx, 0.05f, 100.0f),
        std::clamp(sy, 0.05f, 100.0f),
        std::clamp(sz, 0.05f, 100.0f)
    };

    cinematic::EditorCommand command;
    command.label = "Edit transform properties";
    command.redo = [entity, after]() {
        return scene.setTransform(entity, after);
    };
    command.undo = [entity, before]() {
        return scene.setTransform(entity, before);
    };
    if (!sceneEditor.execute(std::move(command)))
        return JNI_FALSE;

    return JNI_TRUE;
}

static bool createGeneratedScene(
    const std::string& description, std::size_t count, float spacing) {
    cinematic::ai::SceneRequest request;
    request.description = description;
    request.objectCount = count;
    request.spacing = spacing;

    cinematic::ai::LayoutSettings layout;
    layout.spacing = spacing;
    layout.columns = std::min<std::size_t>(4, count);

    cinematic::ai::SceneGenerator generator;
    const auto suggestion = generator.generate(request, layout);
    if (!suggestion.valid()) return false;

    const cinematic::EntityId previousSelection = selectedEntity;
    std::vector<cinematic::EntityId> created;
    created.reserve(count * 2);

    const auto addGenerated = [&created](cinematic::Mesh mesh,
                                         const std::string& name) {
        if (!addObject(std::move(mesh), name)) return false;
        if (selectedEntity) created.push_back(selectedEntity);
        return true;
    };

    for (const auto& object : suggestion.objects) {
        const cinematic::Vec3 position{
            object.position.x, object.position.y, object.position.z};
        if (object.assetId == "tree") {
            auto trunk = cinematic::makeBox(
                object.name + "_Trunk",
                {position.x, position.y + 0.55f, position.z},
                {0.24f, 1.1f, 0.24f});
            if (!addGenerated(std::move(trunk), object.name + " Trunk"))
                goto rollback;

            auto canopy = makeSphere(object.name + "_Canopy");
            for (auto& vertex : canopy.vertices) {
                vertex.position.x += position.x;
                vertex.position.y += position.y + 1.45f;
                vertex.position.z += position.z;
                vertex.color = {0.18f, 0.48f, 0.22f};
            }
            if (!addGenerated(std::move(canopy), object.name + " Canopy"))
                goto rollback;
        } else if (object.assetId == "planet") {
            auto planet = makeSphere(object.name);
            for (auto& vertex : planet.vertices) {
                vertex.position.x += position.x;
                vertex.position.y += position.y;
                vertex.position.z += position.z;
                vertex.color = {0.24f, 0.42f, 0.72f};
            }
            if (!addGenerated(std::move(planet), object.name))
                goto rollback;
        } else {
            cinematic::Vec3 size{1.0f, 1.0f, 1.0f};
            if (object.assetId == "building")
                size = {1.4f, 2.6f, 1.4f};
            else if (object.assetId == "house")
                size = {1.6f, 1.25f, 1.6f};
            auto mesh = cinematic::makeBox(object.name, position, size);
            if (!addGenerated(std::move(mesh), object.name))
                goto rollback;
        }
    }

    logMessage(cinematic::LogLevel::Info, "scene_generator",
        suggestion.explanation);
    return !created.empty();

rollback:
    for (auto it = created.rbegin(); it != created.rend(); ++it)
        sceneEditorBridge.deleteSceneEntity(*it);
    selectedEntity = previousSelection;
    if (previousSelection && scene.find(previousSelection))
        sceneEditorBridge.selectSceneEntity(previousSelection);
    logMessage(cinematic::LogLevel::Error, "scene_generator",
        "Scene generation failed and was rolled back");
    return false;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_createGeneratedScene(
    JNIEnv* env, jclass, jstring jdescription, jint count, jfloat spacing) {
    if (!ready || !jdescription || count < 1 || count > 32 ||
        !std::isfinite(spacing) || spacing < 0.5f || spacing > 10.0f)
        return JNI_FALSE;
    const char* raw = env->GetStringUTFChars(jdescription, nullptr);
    if (!raw) return JNI_FALSE;
    const std::string description(raw);
    env->ReleaseStringUTFChars(jdescription, raw);
    if (description.empty() || description.size() > 256 ||
        description.find('\n') != std::string::npos ||
        description.find('\r') != std::string::npos)
        return JNI_FALSE;
    const bool created = createGeneratedScene(
        description, static_cast<std::size_t>(count), spacing);
    return created ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_generateProceduralMesh(
    JNIEnv* env, jclass, jstring jprompt) {
    if (!ready || !jprompt) return JNI_FALSE;
    const char* raw = env->GetStringUTFChars(jprompt, nullptr);
    if (!raw) return JNI_FALSE;
    const std::string prompt(raw);
    env->ReleaseStringUTFChars(jprompt, raw);
    if (prompt.empty() || prompt.size() > 512) return JNI_FALSE;
    cinematic::ai::ProceduralGenerationProvider provider;
    cinematic::ai::GenerationRouter router;
    router.addProvider(&provider);
    cinematic::ai::GeneratedAsset asset;
    std::string error;
    if (!router.generate({cinematic::ai::GeneratedAssetKind::Mesh,
        prompt, "obj", 8u * 1024u * 1024u}, asset, error)) {
        logMessage(cinematic::LogLevel::Warning, "asset_generation", error);
        return JNI_FALSE;
    }
    const std::string obj(asset.bytes.begin(), asset.bytes.end());
    cinematic::Mesh mesh;
    if (!cinematic::importWavefrontObj(obj, "Generated Asset", mesh, &error) ||
        !addObject(std::move(mesh), "Generated Asset")) {
        logMessage(cinematic::LogLevel::Error, "asset_generation",
            error.empty() ? "Generated mesh could not be added to the scene" : error);
        return JNI_FALSE;
    }
    logMessage(cinematic::LogLevel::Info, "asset_generation", asset.description);
    return JNI_TRUE;
}

extern "C" JNIEXPORT jbyteArray JNICALL
Java_com_cinematic_engine_NativeBridge_generateProceduralTexture(
    JNIEnv* env, jclass, jstring jprompt) {
    if (!jprompt) return nullptr;
    const char* raw = env->GetStringUTFChars(jprompt, nullptr);
    if (!raw) return nullptr;
    const std::string prompt(raw);
    env->ReleaseStringUTFChars(jprompt, raw);
    if (prompt.empty() || prompt.size() > 512) return nullptr;
    cinematic::ai::ProceduralGenerationProvider provider;
    cinematic::ai::GenerationRouter router;
    router.addProvider(&provider);
    cinematic::ai::GeneratedAsset asset;
    std::string error;
    if (!router.generate({cinematic::ai::GeneratedAssetKind::Texture,
        prompt, "ppm", 2u * 1024u * 1024u}, asset, error)) {
        logMessage(cinematic::LogLevel::Warning, "texture_generation", error);
        return nullptr;
    }
    if (asset.bytes.size() > static_cast<std::size_t>(std::numeric_limits<jsize>::max()))
        return nullptr;
    jbyteArray result = env->NewByteArray(static_cast<jsize>(asset.bytes.size()));
    if (!result) return nullptr;
    env->SetByteArrayRegion(result, 0, static_cast<jsize>(asset.bytes.size()),
        reinterpret_cast<const jbyte*>(asset.bytes.data()));
    return result;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_createCharacter(JNIEnv*, jclass) {
    if (!ready) return JNI_FALSE;
    cinematic::Mesh character = cinematic::makeStylizedHumanoid("Hero");
    cinematic::Skeleton rig = cinematic::makeStylizedHumanoidSkeleton();
    if (!character.valid() || !cinematic::bindMeshToSkeleton(character, rig))
        return JNI_FALSE;
    if (!addObject(std::move(character), "Hero")) return JNI_FALSE;
    const auto* node = scene.find(selectedEntity);
    if (!node || !node->meshAsset) return JNI_FALSE;
    const auto* stored = meshLibrary.find(node->meshAsset);
    if (!stored) return JNI_FALSE;
    activeRig = std::move(rig);
    activeRigBindMesh = *stored;
    if (!animationRuntime.attach(selectedEntity, activeRig, activeRigBindMesh))
        return JNI_FALSE;
    activeFacialRig = cinematic::FacialRig{};
    if (!activeFacialRig.initialize(activeRigBindMesh) ||
        !activeFacialRig.addShape("Smile") ||
        !activeFacialRig.addShape("JawOpen") ||
        !activeFacialRig.addShape("BlinkLeft") ||
        !activeFacialRig.addShape("BlinkRight"))
        return JNI_FALSE;
    for (const char* shape : {"Smile", "JawOpen", "BlinkLeft", "BlinkRight"})
        if (!animationRuntime.addFacialShape(activeRigEntity, shape))
            return JNI_FALSE;
    for (std::size_t i=0;i<activeRigBindMesh.vertices.size();++i) {
        const auto& p=activeRigBindMesh.vertices[i].position;
        if (p.z > 0.24f && p.y > 2.02f && p.y < 2.09f &&
            std::fabs(p.x) < 0.18f) {
            const auto vertex = static_cast<std::uint32_t>(i);
            activeFacialRig.setVertexDelta("Smile",vertex,{0.0f,0.035f,0.0f});
            activeFacialRig.setVertexDelta("JawOpen",vertex,{0.0f,-0.12f,0.025f});
            animationRuntime.setFacialVertexDelta(activeRigEntity,"Smile",vertex,{0.0f,0.035f,0.0f});
            animationRuntime.setFacialVertexDelta(activeRigEntity,"JawOpen",vertex,{0.0f,-0.12f,0.025f});
        }
        if (p.z > 0.24f && p.y > 2.20f && p.y < 2.30f) {
            if (p.x < 0.0f)
                {
                    activeFacialRig.setVertexDelta("BlinkLeft",static_cast<std::uint32_t>(i),
                        {0.0f,-0.045f,0.0f});
                    animationRuntime.setFacialVertexDelta(activeRigEntity,"BlinkLeft",
                        static_cast<std::uint32_t>(i),{0.0f,-0.045f,0.0f});
                }
            else if (p.x > 0.0f)
                {
                    activeFacialRig.setVertexDelta("BlinkRight",static_cast<std::uint32_t>(i),
                        {0.0f,-0.045f,0.0f});
                    animationRuntime.setFacialVertexDelta(activeRigEntity,"BlinkRight",
                        static_cast<std::uint32_t>(i),{0.0f,-0.045f,0.0f});
                }
        }
    }
    activeFacialRig.bindControl("Smile","Smile");
    activeFacialRig.bindControl("JawOpen","JawOpen");
    activeFacialRig.bindControl("BlinkLeft","BlinkLeft");
    activeFacialRig.bindControl("BlinkRight","BlinkRight");
    animationRuntime.bindFacialControl(activeRigEntity,"Smile","Smile");
    animationRuntime.bindFacialControl(activeRigEntity,"JawOpen","JawOpen");
    animationRuntime.bindFacialControl(activeRigEntity,"BlinkLeft","BlinkLeft");
    animationRuntime.bindFacialControl(activeRigEntity,"BlinkRight","BlinkRight");
    activeRigMeshId = node->meshAsset;
    activeRigEntity = selectedEntity;
    activeRigClip = cinematic::AnimationClip{};
    rigAnimator.stop();
    activeRigClip.name = "Hero Animation";
    rigAnimationClips.clear();
    rigAnimationClips.push_back(activeRigClip);
    activeRigClipIndex = 0;
    if (!animationRuntime.addClip(activeRigEntity, activeRigClip) ||
        !animationRuntime.play(activeRigEntity, activeRigClip.name, true))
        return JNI_FALSE;
    ++activeRigGeneration;
    activeRigPose.clear();
    for (const auto& bone : activeRig.bones)
        activeRigPose.push_back(bone.bindLocal);
    logMessage(cinematic::LogLevel::Info, "rig",
        "Created and bound generated humanoid skeleton (" +
        std::to_string(activeRig.bones.size()) + " bones)");
    return JNI_TRUE;
}

static bool createEnvironmentFromConfig(const cinematic::TerrainConfig& config) {
    if (config.width < 8 || config.depth < 8 ||
        config.width > 128 || config.depth > 128 ||
        !std::isfinite(config.spacing) || config.spacing < 0.1f ||
        config.spacing > 5.0f || !std::isfinite(config.amplitude) ||
        config.amplitude < 0.0f || config.amplitude > 20.0f ||
        !std::isfinite(config.frequency) || config.frequency < 0.01f ||
        config.frequency > 2.0f)
        return false;

    cinematic::ProceduralTerrain terrain(config);
    if (!terrain.generate()) return false;

    cinematic::Mesh mesh;
    mesh.name = "Procedural Terrain";
    const std::size_t width = config.width;
    const std::size_t depth = config.depth;
    mesh.vertices.reserve(width * depth);
    for (std::size_t z = 0; z < depth; ++z) {
        for (std::size_t x = 0; x < width; ++x) {
            cinematic::MeshVertex vertex;
            vertex.position = {
                (static_cast<float>(x) - static_cast<float>(width - 1) * 0.5f) * config.spacing,
                terrain.heightAt(x, z),
                (static_cast<float>(z) - static_cast<float>(depth - 1) * 0.5f) * config.spacing
            };
            vertex.color = {0.24f, 0.42f, 0.22f};
            vertex.uv = {
                static_cast<float>(x) / static_cast<float>(width - 1),
                static_cast<float>(z) / static_cast<float>(depth - 1)
            };
            mesh.vertices.push_back(vertex);
        }
    }
    for (std::size_t z = 0; z + 1 < depth; ++z) {
        for (std::size_t x = 0; x + 1 < width; ++x) {
            const std::uint32_t a = static_cast<std::uint32_t>(z * width + x);
            const std::uint32_t b = a + static_cast<std::uint32_t>(width);
            mesh.triangles.push_back({a, b, a + 1});
            mesh.triangles.push_back({a + 1, b, b + 1});
        }
    }
    if (!mesh.recalculateNormals() || !mesh.valid()) return false;
    return addObject(std::move(mesh), "Procedural Terrain");
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_createEnvironment(JNIEnv*, jclass) {
    if (!ready) return JNI_FALSE;
    cinematic::TerrainConfig config;
    config.width = 25;
    config.depth = 25;
    config.spacing = 0.5f;
    config.amplitude = 1.4f;
    config.frequency = 0.16f;
    config.seed = 17;
    return createEnvironmentFromConfig(config) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_createEnvironmentConfigured(
    JNIEnv*, jclass, jint resolution, jfloat spacing,
    jfloat amplitude, jfloat frequency, jint seed) {
    if (!ready || resolution < 8 || resolution > 128 || seed < 0 ||
        !std::isfinite(spacing) || spacing < 0.1f || spacing > 5.0f ||
        !std::isfinite(amplitude) || amplitude < 0.0f || amplitude > 20.0f ||
        !std::isfinite(frequency) || frequency < 0.01f || frequency > 2.0f)
        return JNI_FALSE;
    cinematic::TerrainConfig config;
    config.width = static_cast<std::size_t>(resolution);
    config.depth = static_cast<std::size_t>(resolution);
    config.spacing = spacing;
    config.amplitude = amplitude;
    config.frequency = frequency;
    config.seed = static_cast<std::uint32_t>(seed);
    const bool created = createEnvironmentFromConfig(config);
    logMessage(created ? cinematic::LogLevel::Info : cinematic::LogLevel::Error,
        "environment", created ? "Generated configured procedural terrain" :
        "Procedural terrain generation failed");
    return created ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_getSceneHierarchy(JNIEnv* env, jclass) {
    if (!ready) return env->NewStringUTF("");
    std::ostringstream output;
    for (const auto& node : scene.nodes()) {
        output << node.id << "|" << node.parent << "|" << node.name << "|"
               << static_cast<int>(node.kind) << "\n";
    }
    const std::string value = output.str();
    return env->NewStringUTF(value.c_str());
}

static std::string jsonEscapeText(const std::string& value) {
    static const char hex[] = "0123456789abcdef";
    std::string escaped;
    escaped.reserve(value.size() + 8);
    for (unsigned char c : value) {
        switch (c) {
            case '"': escaped += "\\\""; break;
            case '\\': escaped += "\\\\"; break;
            case '\b': escaped += "\\b"; break;
            case '\f': escaped += "\\f"; break;
            case '\n': escaped += "\\n"; break;
            case '\r': escaped += "\\r"; break;
            case '\t': escaped += "\\t"; break;
            default:
                if (c < 0x20) {
                    escaped += "\\u00";
                    escaped += hex[(c >> 4) & 0x0f];
                    escaped += hex[c & 0x0f];
                } else escaped += static_cast<char>(c);
                break;
        }
    }
    return escaped;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_getMcpSceneSnapshot(JNIEnv* env, jclass) {
    if (!ready) return env->NewStringUTF("{}");
    std::ostringstream output;
    output << "{\"source\":\"live_editor\",\"live_editor_state\":true,"
           << "\"mode\":\"read-only snapshot\",\"entity_count\":"
           << scene.nodes().size() << ",\"entities\":[";
    bool first = true;
    for (const auto& node : scene.nodes()) {
        if (!first) output << ",";
        first = false;
        const auto& t = node.transform;
        output << "{\"id\":" << node.id
               << ",\"parent_id\":" << node.parent
               << ",\"name\":\"" << jsonEscapeText(node.name) << "\""
               << ",\"kind\":\"" << (node.kind == cinematic::NodeKind::Mesh ? "mesh" :
                    node.kind == cinematic::NodeKind::Camera ? "camera" :
                    node.kind == cinematic::NodeKind::Light ? "light" : "empty") << "\""
               << ",\"position\":[" << t.position.x << "," << t.position.y << "," << t.position.z << "]"
               << ",\"rotation_euler_radians\":[" << t.rotationEuler.x << "," << t.rotationEuler.y << "," << t.rotationEuler.z << "]"
               << ",\"scale\":[" << t.scale.x << "," << t.scale.y << "," << t.scale.z << "]"
               << ",\"material_id\":" << node.material
               << ",\"mesh_asset_id\":" << node.meshAsset << "}";
    }
    output << "]}";
    const std::string value = output.str();
    return env->NewStringUTF(value.c_str());
}


extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_selectSceneEntity(
    JNIEnv*, jclass, jlong entityId) {
    if (!ready || entityId <= 0)
        return JNI_FALSE;

    const auto id = static_cast<cinematic::EntityId>(entityId);
    if (!scene.find(id) || !sceneEditorBridge.selectSceneEntity(id))
        return JNI_FALSE;

    selectedEntity = id;
    return JNI_TRUE;
}

static cinematic::EntityId groupSelectedSceneEntities() {
    const auto& selection = sceneEditor.selection().objects();
    if (selection.size() < 2 || !sceneEditorBridge.selectionMatchesScene())
        return 0;

    std::vector<cinematic::EntityId> ids;
    ids.reserve(selection.size());
    cinematic::EntityId parent = 0;
    bool first = true;
    for (cinematic::EditorObjectId selected : selection) {
        if (selected == 0 ||
            selected > std::numeric_limits<cinematic::EntityId>::max())
            return 0;
        const auto id = static_cast<cinematic::EntityId>(selected);
        const cinematic::SceneNode* node = scene.find(id);
        if (!node) return 0;
        if (first) {
            parent = node->parent;
            first = false;
        } else if (node->parent != parent) {
            return 0;
        }
        ids.push_back(id);
    }

    std::string groupName = "Group";
    unsigned int suffix = 1;
    const auto nameExists = [&groupName](const std::string& candidate) {
        for (const auto& node : scene.nodes())
            if (node.name == candidate) return true;
        return false;
    };
    while (nameExists(groupName))
        groupName = "Group " + std::to_string(suffix++);

    cinematic::EntityId groupId = 0;
    if (!sceneEditorBridge.createSceneEntity(
            groupName, parent, cinematic::NodeKind::Empty, groupId))
        return 0;

    std::vector<cinematic::EntityId> moved;
    moved.reserve(ids.size());
    for (cinematic::EntityId id : ids) {
        if (!sceneEditorBridge.reparentSceneEntity(id, groupId)) {
            for (auto it = moved.rbegin(); it != moved.rend(); ++it)
                sceneEditorBridge.reparentSceneEntity(*it, parent);
            sceneEditorBridge.deleteSceneEntity(groupId);
            sceneEditorBridge.selectSceneEntities(ids);
            return 0;
        }
        moved.push_back(id);
    }

    if (!sceneEditorBridge.selectSceneEntity(groupId)) {
        for (auto it = moved.rbegin(); it != moved.rend(); ++it)
            sceneEditorBridge.reparentSceneEntity(*it, parent);
        sceneEditorBridge.deleteSceneEntity(groupId);
        sceneEditorBridge.selectSceneEntities(ids);
        return 0;
    }

    selectedEntity = groupId;
    logMessage(cinematic::LogLevel::Info, "hierarchy",
        "Grouped selected scene entities");
    return groupId;
}

static bool ungroupSceneEntity(cinematic::EntityId groupId) {
    const cinematic::SceneNode* group = scene.find(groupId);
    if (!group || group->kind != cinematic::NodeKind::Empty ||
        group->children.empty())
        return false;

    const cinematic::EntityId parent = group->parent;
    const std::vector<cinematic::EntityId> children = group->children;
    std::vector<cinematic::EntityId> moved;
    moved.reserve(children.size());

    for (cinematic::EntityId child : children) {
        if (!sceneEditorBridge.reparentSceneEntity(child, parent)) {
            for (auto it = moved.rbegin(); it != moved.rend(); ++it)
                sceneEditorBridge.reparentSceneEntity(*it, groupId);
            return false;
        }
        moved.push_back(child);
    }

    if (!sceneEditorBridge.deleteSceneEntity(groupId)) {
        for (auto it = moved.rbegin(); it != moved.rend(); ++it)
            sceneEditorBridge.reparentSceneEntity(*it, groupId);
        return false;
    }

    selectedEntity = children.front();
    sceneEditorBridge.selectSceneEntity(selectedEntity);
    logMessage(cinematic::LogLevel::Info, "hierarchy",
        "Ungrouped scene entities");
    return true;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_applyGroupTransform(
    JNIEnv*, jclass, jint pivotMode,
    jfloat tx, jfloat ty, jfloat tz,
    jfloat rx, jfloat ry, jfloat rz,
    jfloat sx, jfloat sy, jfloat sz) {
    if (!ready || pivotMode < 0 || pivotMode > 2 ||
        !std::isfinite(tx) || !std::isfinite(ty) || !std::isfinite(tz) ||
        !std::isfinite(rx) || !std::isfinite(ry) || !std::isfinite(rz) ||
        !std::isfinite(sx) || !std::isfinite(sy) || !std::isfinite(sz) ||
        sx == 0.0f || sy == 0.0f || sz == 0.0f)
        return JNI_FALSE;
    cinematic::EditorTransformDelta delta;
    delta.translation = {tx, ty, tz};
    delta.rotation = {rx, ry, rz};
    delta.scaleFactor = {sx, sy, sz};
    const bool applied = sceneEditorBridge.applyGroupTransform(
        static_cast<cinematic::EditorPivotMode>(pivotMode),
        delta, "Android group transform");
    logMessage(applied ? cinematic::LogLevel::Info : cinematic::LogLevel::Warning,
        "editor", applied ? "Group transform applied" :
                            "Group transform rejected");
    return applied ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jlong JNICALL
Java_com_cinematic_engine_NativeBridge_groupSelectedSceneEntities(
    JNIEnv*, jclass) {
    if (!ready) return 0;
    return static_cast<jlong>(groupSelectedSceneEntities());
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_ungroupSceneEntity(
    JNIEnv*, jclass, jlong groupId) {
    if (!ready || groupId <= 0 ||
        groupId > std::numeric_limits<cinematic::EntityId>::max())
        return JNI_FALSE;
    return ungroupSceneEntity(static_cast<cinematic::EntityId>(groupId))
        ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jlong JNICALL
Java_com_cinematic_engine_NativeBridge_duplicateSceneEntity(
    JNIEnv* env, jclass, jlong entityId) {
    if (!ready || entityId <= 0) return 0;
    cinematic::EntityId duplicateId = 0;
    if (!sceneEditorBridge.duplicateSceneEntity(
            static_cast<cinematic::EntityId>(entityId), duplicateId))
        return 0;
    selectedEntity = duplicateId;
    return static_cast<jlong>(duplicateId);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_deleteSceneEntity(
    JNIEnv*, jclass, jlong entityId) {
    if (!ready || entityId <= 0) return JNI_FALSE;
    const auto id = static_cast<cinematic::EntityId>(entityId);
    const bool deleted = sceneEditorBridge.deleteSceneEntity(id);
    if (deleted && selectedEntity == id) selectedEntity = 0;
    return deleted ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_reparentSceneEntity(
    JNIEnv*, jclass, jlong entityId, jlong parentId) {
    if (!ready || entityId <= 0 || parentId < 0) return JNI_FALSE;
    return sceneEditorBridge.reparentSceneEntity(
        static_cast<cinematic::EntityId>(entityId),
        static_cast<cinematic::EntityId>(parentId)) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_renameSceneEntity(
    JNIEnv* env, jclass, jlong entityId, jstring name) {
    if (!ready || entityId <= 0 || !name)
        return JNI_FALSE;

    const char* text = env->GetStringUTFChars(name, nullptr);
    if (!text) return JNI_FALSE;
    const std::string newName(text);
    env->ReleaseStringUTFChars(name, text);

    if (newName.empty() || newName.size() > 128)
        return JNI_FALSE;

    const auto id = static_cast<cinematic::EntityId>(entityId);
    if (!scene.find(id) ||
        !sceneEditorBridge.renameSceneEntity(id, newName))
        return JNI_FALSE;

    return JNI_TRUE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_saveProject(
    JNIEnv* env, jclass, jstring directory) {
    if (!ready || !directory) return JNI_FALSE;
    const char* path = env->GetStringUTFChars(directory, nullptr);
    if (!path) return JNI_FALSE;
    clearVfxEntities();
    cinematic::Project project;
    project.name = "CINEMATIC Project";
    project.scene = scene;
    project.meshes = meshLibrary;
    project.materials = materialLibrary;
    project.vfxEmitter = vfxConfig;
    bool rigReady = true;
    if (activeRigEntity && scene.find(activeRigEntity) &&
        activeRig.valid() && !activeRig.bones.empty()) {
        project.skeletons.push_back(activeRig);
        // Persist the bind mesh and skin weights; transient preview pose resets on reload.
        rigReady = project.meshes.update(activeRigMeshId, activeRigBindMesh);
        if (rigAnimationClips.empty()) {
            if (!activeRigClip.name.empty())
                rigAnimationClips.push_back(activeRigClip);
            activeRigClipIndex = 0;
        } else if (activeRigClipIndex < rigAnimationClips.size()) {
            rigAnimationClips[activeRigClipIndex] = activeRigClip;
        }
        project.animations = rigAnimationClips;
    }
    const bool saved = rigReady && project.save(path);
    env->ReleaseStringUTFChars(directory, path);
    logMessage(saved ? cinematic::LogLevel::Info : cinematic::LogLevel::Error,
        "project", saved ? "Project saved successfully" : "Project save failed");
    return saved ? JNI_TRUE : JNI_FALSE;
}


extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_toggleVfx(JNIEnv*, jclass) {
    if (!ready) return JNI_FALSE;
    if (vfxEnabled) {
        clearVfxEntities();
        logMessage(cinematic::LogLevel::Info, "vfx", "Particle preview stopped");
        return JNI_FALSE;
    }
    if (!ensureVfxAssets())
        return JNI_FALSE;

    cinematic::ParticleEmitterConfig config = vfxConfig;
    if (selectedEntity) {
        const auto* selected = scene.find(selectedEntity);
        if (selected) config.position = selected->transform.position;
    }
    vfxConfig = config;
    vfxEmitter = cinematic::ParticleEmitter(config);
    vfxEmitter.setEnabled(true);
    vfxEmitter.burst(20);
    vfxEnabled = true;
    updateVfx();
    logMessage(cinematic::LogLevel::Info, "vfx", "Particle preview started");
    return JNI_TRUE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_burstVfx(JNIEnv*, jclass) {
    if (ready && vfxEnabled)
        vfxEmitter.burst(16);
}

extern "C" JNIEXPORT jint JNICALL
Java_com_cinematic_engine_NativeBridge_getVfxCount(JNIEnv*, jclass) {
    return ready && vfxEnabled
        ? static_cast<jint>(vfxEmitter.aliveCount()) : 0;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_addRigidBodyForSelected(
    JNIEnv*, jclass) {
    if (!ready || !selectedEntity) return JNI_FALSE;
    if (physicsBodies.find(selectedEntity) != physicsBodies.end())
        return JNI_TRUE;
    const cinematic::SceneNode* node = scene.find(selectedEntity);
    if (!node) return JNI_FALSE;

    cinematic::RigidBody body;
    body.position = {node->transform.position.x,
                     node->transform.position.y,
                     node->transform.position.z};
    body.halfExtents = {
        std::max(0.05f, std::fabs(node->transform.scale.x) * 0.5f),
        std::max(0.05f, std::fabs(node->transform.scale.y) * 0.5f),
        std::max(0.05f, std::fabs(node->transform.scale.z) * 0.5f)};
    body.mass = 1.0f;
    body.restitution = 0.12f;
    body.enabled = true;
    const std::uint32_t bodyId = physicsWorld.addBody(body);
    if (!bodyId) return JNI_FALSE;
    physicsBodies.emplace(selectedEntity, bodyId);
    logMessage(cinematic::LogLevel::Info, "physics",
        "Rigid body added to selected scene entity");
    return JNI_TRUE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_setPhysicsSimulationEnabled(
    JNIEnv*, jclass, jboolean enabled) {
    if (!ready) return JNI_FALSE;
    physicsEnabled = enabled == JNI_TRUE;
    return JNI_TRUE;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_getPhysicsStatus(JNIEnv* env, jclass) {
    std::ostringstream output;
    output << (physicsEnabled ? "RUNNING" : "PAUSED") << "|"
           << physicsBodies.size() << "|" << physicsCollisionCount;
    const std::string statusText = output.str();
    return env->NewStringUTF(statusText.c_str());
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_setLightingIntensity(
    JNIEnv*, jclass, jfloat intensity) {
    if (!ready || !std::isfinite(intensity) || intensity < 0.0f || intensity > 3.0f)
        return JNI_FALSE;
    const float before = directionalLightIntensity;
    const float after = intensity;
    cinematic::EditorCommand command;
    command.label = "Set directional light intensity";
    command.redo = [after]() {
        const float direction[3] = {-0.4f, -0.8f, -0.5f};
        const float color[3] = {1.0f, 0.92f, 0.80f};
        const float ambient[3] = {0.22f, 0.24f, 0.30f};
        directionalLightIntensity = after;
        renderer.setDirectionalLight(direction, color, after, ambient);
        return true;
    };
    command.undo = [before]() {
        const float direction[3] = {-0.4f, -0.8f, -0.5f};
        const float color[3] = {1.0f, 0.92f, 0.80f};
        const float ambient[3] = {0.22f, 0.24f, 0.30f};
        directionalLightIntensity = before;
        renderer.setDirectionalLight(direction, color, before, ambient);
        return true;
    };
    return sceneEditor.execute(std::move(command)) ? JNI_TRUE : JNI_FALSE;
}


extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_loadProject(
    JNIEnv* env, jclass, jstring directory) {
    if (!ready || !directory) return JNI_FALSE;
    const char* path = env->GetStringUTFChars(directory, nullptr);
    if (!path) return JNI_FALSE;

    cinematic::Project parsed;
    const bool loaded = parsed.load(path);
    env->ReleaseStringUTFChars(directory, path);
    if (!loaded) {
        logMessage(cinematic::LogLevel::Error, "project", "Project load failed");
        return JNI_FALSE;
    }

    resetPhysicsWorld();
    clearVfxEntities(false);
    for (const auto entity : animationRuntime.entities())
        animationRuntime.detach(entity);
    vfxConfig = parsed.vfxEmitter;
    vfxEmitter.setConfig(vfxConfig);
    vfxMeshId = 0;
    vfxMaterialId = 0;
    std::unordered_map<cinematic::MeshAssetId, cinematic::GpuMesh> replacement;
    for (const auto& asset : parsed.meshes.all()) {
        cinematic::GpuMesh gpu;
        if (!renderer.uploadMesh(asset.mesh, gpu)) {
            for (auto& entry : replacement) renderer.releaseMesh(entry.second);
            return JNI_FALSE;
        }
        replacement.emplace(asset.id, gpu);
    }

    for (auto& entry : gpuMeshes) renderer.releaseMesh(entry.second);
    gpuMeshes = std::move(replacement);
    scene = std::move(parsed.scene);
    activeRig = cinematic::Skeleton{};
    activeRigBindMesh = cinematic::Mesh{};
    activeRigPose.clear();
    activeRigMeshId = 0;
    activeRigEntity = 0;
    activeRigClip = cinematic::AnimationClip{};
    rigAnimator.stop();
    rigAnimationClips.clear();
    activeRigClipIndex = 0;
    ++activeRigGeneration;
    meshLibrary = std::move(parsed.meshes);
    materialLibrary = std::move(parsed.materials);
    defaultMaterial = materialLibrary.all().empty() ? 0 : materialLibrary.all().front().id;

    rigAnimationClips = parsed.animations;
    if (!rigAnimationClips.empty()) {
        activeRigClip = rigAnimationClips.front();
        if (!rigAnimator.play(&activeRigClip, true)) return JNI_FALSE;
    } else {
        activeRigClip = cinematic::AnimationClip{};
        rigAnimator.stop();
    }
    if (!parsed.skeletons.empty()) {
        activeRig = parsed.skeletons.front();
        ++activeRigGeneration;
        for (const auto& node : scene.nodes()) {
            if (node.kind != cinematic::NodeKind::Mesh || !node.meshAsset) continue;
            const auto* mesh = meshLibrary.find(node.meshAsset);
            if (!mesh || mesh->vertices.empty()) continue;
            const bool hasSkin = std::any_of(mesh->vertices.begin(),
                mesh->vertices.end(), [](const cinematic::MeshVertex& vertex) {
                    return vertex.skin.count > 0;
                });
            if (!hasSkin) continue;
            activeRigBindMesh = *mesh;
            activeRigMeshId = node.meshAsset;
            activeRigEntity = node.id;
            for (const auto& bone : activeRig.bones)
                activeRigPose.push_back(bone.bindLocal);
            if (!animationRuntime.attach(activeRigEntity, activeRig, activeRigBindMesh))
                return JNI_FALSE;
            for (const auto& clip : rigAnimationClips)
                if (!animationRuntime.addClip(activeRigEntity, clip))
                    return JNI_FALSE;
            if (!rigAnimationClips.empty() &&
                !animationRuntime.play(activeRigEntity, activeRigClip.name, true))
                return JNI_FALSE;
            break;
        }
    }

    sceneEditor.clearHistory();
    sceneEditor.clearSelection();
    sceneHierarchy.clear();
    selectedEntity = 0;
    if (!sceneEditorBridge.synchronize()) return JNI_FALSE;

    if (activeRigEntity && scene.find(activeRigEntity)) {
        selectedEntity = activeRigEntity;
        sceneEditorBridge.selectSceneEntity(selectedEntity);
    } else {
        for (const auto& node : scene.nodes()) {
            if (node.kind == cinematic::NodeKind::Mesh) {
                selectedEntity = node.id;
                sceneEditorBridge.selectSceneEntity(selectedEntity);
                break;
            }
        }
    }
    logMessage(cinematic::LogLevel::Info, "project", "Project loaded successfully");
    return JNI_TRUE;
}


extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_getAssetList(JNIEnv* env, jclass) {
    if (!ready) return env->NewStringUTF("");
    std::ostringstream output;
    for (const auto& asset : meshLibrary.all()) {
        output << asset.id << "|" << asset.mesh.name << "|"
               << asset.mesh.vertices.size() << "|"
               << asset.mesh.triangles.size() << "\n";
    }
    const std::string value = output.str();
    return env->NewStringUTF(value.c_str());
}


extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_importObjMesh(
    JNIEnv* env, jclass, jstring jname, jstring jcontents) {
    if (!ready || !jcontents) return JNI_FALSE;
    const char* raw = env->GetStringUTFChars(jcontents, nullptr);
    if (!raw) return JNI_FALSE;
    const std::string source(raw);
    env->ReleaseStringUTFChars(jcontents, raw);

    std::string name = "Imported OBJ";
    if (jname) {
        const char* rawName = env->GetStringUTFChars(jname, nullptr);
        if (rawName) {
            name.assign(rawName);
            env->ReleaseStringUTFChars(jname, rawName);
        }
    }

    cinematic::Mesh mesh;
    std::string error;
    if (!cinematic::importWavefrontObj(source, name, mesh, &error)) {
        logMessage(cinematic::LogLevel::Error, "asset",
            "OBJ import rejected: " + error);
        return JNI_FALSE;
    }
    const bool imported = addObject(std::move(mesh), name);
    logMessage(imported ? cinematic::LogLevel::Info : cinematic::LogLevel::Error,
        "asset", imported ? "OBJ mesh imported: " + name : "OBJ mesh upload failed: " + name);
    return imported ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_importStlMesh(
    JNIEnv* env, jclass, jstring jname, jbyteArray jcontents) {
    if (!ready || !jcontents) return JNI_FALSE;
    const jsize length = env->GetArrayLength(jcontents);
    if (length <= 0 || length > 64 * 1024 * 1024) return JNI_FALSE;
    std::string source(static_cast<std::size_t>(length), '\0');
    env->GetByteArrayRegion(jcontents, 0, length,
        reinterpret_cast<jbyte*>(source.data()));
    if (env->ExceptionCheck()) { env->ExceptionClear(); return JNI_FALSE; }
    std::string name = "Imported STL";
    if (jname) {
        const char* rawName = env->GetStringUTFChars(jname, nullptr);
        if (rawName) { name.assign(rawName); env->ReleaseStringUTFChars(jname, rawName); }
    }
    cinematic::Mesh mesh; std::string error;
    if (!cinematic::importStl(source, name, mesh, &error)) {
        logMessage(cinematic::LogLevel::Error, "asset", "STL import rejected: " + error);
        return JNI_FALSE;
    }
    const bool imported = addObject(std::move(mesh), name);
    logMessage(imported ? cinematic::LogLevel::Info : cinematic::LogLevel::Error,
        "asset", imported ? "STL mesh imported: " + name : "STL mesh upload failed: " + name);
    return imported ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jbyteArray JNICALL
Java_com_cinematic_engine_NativeBridge_exportSelectedStl(JNIEnv* env, jclass) {
    if (!ready || !selectedEntity) return env->NewByteArray(0);
    const auto* node = scene.find(selectedEntity);
    if (!node || !node->meshAsset) return env->NewByteArray(0);
    const auto* mesh = meshLibrary.find(node->meshAsset);
    if (!mesh) return env->NewByteArray(0);
    std::string bytes, error;
    if (!cinematic::exportBinaryStl(*mesh, bytes, &error) ||
        bytes.size() > static_cast<std::size_t>(std::numeric_limits<jsize>::max())) {
        logMessage(cinematic::LogLevel::Error, "asset", "STL export failed: " + error);
        return env->NewByteArray(0);
    }
    jbyteArray result = env->NewByteArray(static_cast<jsize>(bytes.size()));
    if (!result) return nullptr;
    env->SetByteArrayRegion(result, 0, static_cast<jsize>(bytes.size()),
        reinterpret_cast<const jbyte*>(bytes.data()));
    return result;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_exportSelectedObj(JNIEnv* env, jclass) {
    if (!ready || !selectedEntity) return env->NewStringUTF("");
    const auto* node = scene.find(selectedEntity);
    if (!node || !node->meshAsset) return env->NewStringUTF("");
    const auto* mesh = meshLibrary.find(node->meshAsset);
    if (!mesh) return env->NewStringUTF("");

    std::string result;
    std::string error;
    if (!cinematic::exportWavefrontObj(*mesh, result, &error)) {
        logMessage(cinematic::LogLevel::Error, "asset",
            "OBJ export failed: " + error);
        return env->NewStringUTF("");
    }
    logMessage(cinematic::LogLevel::Info, "asset",
        "Exported selected mesh as OBJ");
    return env->NewStringUTF(result.c_str());
}


static bool applyRigPoseSnapshot(
    const std::vector<cinematic::Transform>& pose,
    std::uint64_t generation) {
    if (generation != activeRigGeneration || !scene.find(activeRigEntity) ||
        pose.size() != activeRig.bones.size())
        return false;
    cinematic::Mesh facialMesh = activeRigBindMesh;
    if (activeFacialRig.valid() && !activeFacialRig.evaluate(facialMesh))
        return false;
    cinematic::Mesh deformed;
    if (!cinematic::deformMeshCPU(facialMesh, activeRig, pose, deformed))
        return false;
    if (!applyMeshSnapshot(activeRigMeshId, deformed)) return false;
    activeRigPose = pose;
    return true;
}

static bool applyRigAnimationFrame(float frame) {
    if (!std::isfinite(frame) || frame < 0.0f) return false;
    const float frameRate = transformTimeline.frameRate();
    if (!std::isfinite(frameRate) || frameRate <= 0.0f) return false;
    const float time = frame / frameRate;

    // Every registered character advances on the same editor timeline. Each
    // entity owns its skeleton, clip library and animator independently.
    bool appliedAny = false;
    const auto animatedEntities = animationRuntime.entities();
    for (const auto entity : animatedEntities) {
        const auto* node = scene.find(entity);
        if (!node || !node->meshAsset) {
            animationRuntime.detach(entity);
            continue;
        }
        if (entity == activeRigEntity) {
            if (!activeRigClip.name.empty() &&
                !animationRuntime.addClip(entity, activeRigClip))
                return false;
            cinematic::AnimationSceneRuntime::CharacterView view;
            if (animationRuntime.inspect(entity, view) && !view.playing &&
                !view.blending && !activeRigClip.name.empty() &&
                !animationRuntime.play(entity, activeRigClip.name, true))
                return false;
        }
        if (!animationRuntime.seek(entity, time)) continue;
        cinematic::Mesh deformed;
        if (!animationRuntime.evaluate(entity, deformed)) return false;

        // Keep the selected character's authored facial controls layered on
        // top of its skeletal deformation without coupling other characters.
        if (entity == activeRigEntity && activeFacialRig.valid()) {
            cinematic::Mesh facial;
            if (!activeFacialRig.evaluate(facial) ||
                facial.vertices.size() != deformed.vertices.size())
                return false;
            for (std::size_t i = 0; i < deformed.vertices.size(); ++i)
                deformed.vertices[i].position =
                    deformed.vertices[i].position +
                    (facial.vertices[i].position - activeRigBindMesh.vertices[i].position);
            if (!deformed.recalculateNormals()) return false;
        }
        if (!applyMeshSnapshot(node->meshAsset, deformed)) return false;
        appliedAny = true;
    }
    if (!activeRigEntity || !scene.find(activeRigEntity)) return true;
    if (activeFacialRig.hasKeyframes() &&
        !activeFacialRig.evaluateControlsAtTime(time)) return false;
    if (rigAnimator.playing() || rigAnimator.blending()) {
        if (!rigAnimator.seek(time)) return false;
        std::vector<cinematic::Transform> pose;
        if (!rigAnimator.pose(activeRig, pose) || pose.size() != activeRig.bones.size())
            return false;
        activeRigPose = pose;
    }
    return appliedAny || activeRigEntity == 0;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_getRigHierarchy(JNIEnv* env, jclass) {
    if (!ready || !activeRigEntity || activeRigEntity != selectedEntity ||
        activeRig.bones.empty())
        return env->NewStringUTF("");
    std::ostringstream output;
    for (std::size_t i = 0; i < activeRig.bones.size(); ++i) {
        const auto& bone = activeRig.bones[i];
        const auto& rotation = activeRigPose[i].rotationEuler;
        output << i << "|" << bone.parent << "|" << bone.name << "|"
               << rotation.x << "|" << rotation.y << "|" << rotation.z << "\n";
    }
    const std::string value = output.str();
    return env->NewStringUTF(value.c_str());
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_addRigKeyframe(JNIEnv*, jclass) {
    if (!ready || !activeRigEntity || activeRigEntity != selectedEntity ||
        activeRig.bones.empty() || activeRigPose.size() != activeRig.bones.size())
        return JNI_FALSE;

    const float frameRate = transformTimeline.frameRate();
    if (frameRate <= 0.0f) return JNI_FALSE;
    const float time = transformTimeline.currentFrame() / frameRate;
    const cinematic::AnimationClip before = activeRigClip;
    cinematic::AnimationClip after = activeRigClip;
    if (after.name.empty()) after.name = "Character Animation";
    for (std::size_t i = 0; i < activeRigPose.size(); ++i) {
        if (!after.addKey(static_cast<cinematic::BoneId>(i), time,
                          activeRigPose[i], activeRig.bones.size()))
            return JNI_FALSE;
    }

    const std::uint64_t generation = activeRigGeneration;
    const std::size_t clipIndex = activeRigClipIndex;
    cinematic::EditorCommand command;
    command.label = "Add rig keyframe";
    command.redo = [after, generation, clipIndex]() {
        if (generation != activeRigGeneration || clipIndex >= rigAnimationClips.size())
            return false;
        rigAnimationClips[clipIndex] = after;
        if (activeRigClipIndex != clipIndex) return true;
        activeRigClip = after;
        return applyRigAnimationFrame(transformTimeline.currentFrame());
    };
    command.undo = [before, generation, clipIndex]() {
        if (generation != activeRigGeneration || clipIndex >= rigAnimationClips.size())
            return false;
        rigAnimationClips[clipIndex] = before;
        if (activeRigClipIndex != clipIndex) return true;
        activeRigClip = before;
        return applyRigAnimationFrame(transformTimeline.currentFrame());
    };
    const bool added = sceneEditor.execute(std::move(command));
    logMessage(added ? cinematic::LogLevel::Info : cinematic::LogLevel::Error,
        "animation", added ? "Recorded rig pose keyframe" : "Rig keyframe failed");
    return added ? JNI_TRUE : JNI_FALSE;
}


static bool applyRigBoneRotationSnapshot(std::size_t boneIndex,
                                            const cinematic::Vec3& rotation,
                                            std::uint64_t generation) {
    if (generation != activeRigGeneration || !scene.find(activeRigEntity) ||
        boneIndex >= activeRigPose.size()) return false;
    auto pose = activeRigPose;
    pose[boneIndex].rotationEuler = rotation;
    return applyRigPoseSnapshot(pose, generation);
}

static bool applyRigBonePairSnapshot(
    std::size_t firstIndex, const cinematic::Vec3& firstRotation,
    std::size_t secondIndex, const cinematic::Vec3& secondRotation,
    std::uint64_t generation) {
    if (generation != activeRigGeneration || !scene.find(activeRigEntity) ||
        firstIndex >= activeRigPose.size() || secondIndex >= activeRigPose.size())
        return false;
    auto pose = activeRigPose;
    pose[firstIndex].rotationEuler = firstRotation;
    pose[secondIndex].rotationEuler = secondRotation;
    return applyRigPoseSnapshot(pose, generation);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_setRigBoneRotation(
    JNIEnv*, jclass, jint boneIndex, jfloat x, jfloat y, jfloat z) {
    if (!ready || !activeRigEntity || activeRigEntity != selectedEntity ||
        boneIndex < 0 || static_cast<std::size_t>(boneIndex) >= activeRig.bones.size() ||
        !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
        return JNI_FALSE;

    const auto index = static_cast<std::size_t>(boneIndex);
    const cinematic::Vec3 before = activeRigPose[index].rotationEuler;
    const cinematic::Vec3 after{x, y, z};
    const std::uint64_t generation = activeRigGeneration;
    cinematic::EditorCommand command;
    command.label = "Rotate rig bone";
    command.redo = [index, after, generation]() {
        return applyRigBoneRotationSnapshot(index, after, generation);
    };
    command.undo = [index, before, generation]() {
        return applyRigBoneRotationSnapshot(index, before, generation);
    };
    const bool applied = sceneEditor.execute(std::move(command));
    logMessage(applied ? cinematic::LogLevel::Info : cinematic::LogLevel::Error,
        "rig", applied ? "Bone rotation applied" : "Bone rotation failed");
    return applied ? JNI_TRUE : JNI_FALSE;
}


extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_getConsoleLog(JNIEnv* env, jclass) {
    const auto entries = diagnostics.snapshot();
    if (entries.empty()) return env->NewStringUTF("No diagnostic events yet.\n");
    std::ostringstream output;
    for (const auto& entry : entries) {
        output << "#" << entry.sequence << " "
               << logLevelName(entry.level) << " ["
               << entry.category << "] " << entry.message << "\n";
    }
    const std::string result = output.str();
    return env->NewStringUTF(result.c_str());
}

extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_clearConsoleLog(JNIEnv*, jclass) {
    diagnostics.clear();
}


extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_solveRigTwoBoneIK(
    JNIEnv*, jclass, jint rootBone, jint jointBone, jint endBone,
    jfloat targetX, jfloat targetY, jfloat targetZ, jboolean bendPositive) {
    if (!ready || !activeRigEntity || activeRigEntity != selectedEntity ||
        rootBone < 0 || jointBone < 0 || endBone < 0 ||
        !std::isfinite(targetX) || !std::isfinite(targetY) ||
        !std::isfinite(targetZ))
        return JNI_FALSE;

    const auto rootIndex = static_cast<std::size_t>(rootBone);
    const auto jointIndex = static_cast<std::size_t>(jointBone);
    const auto endIndex = static_cast<std::size_t>(endBone);
    if (rootIndex >= activeRig.bones.size() ||
        jointIndex >= activeRig.bones.size() ||
        endIndex >= activeRig.bones.size() ||
        activeRig.bones[jointIndex].parent != rootBone ||
        activeRig.bones[endIndex].parent != jointBone)
        return JNI_FALSE;

    std::vector<cinematic::Mat4> global;
    if (!cinematic::buildGlobalBoneMatrices(activeRig, activeRigPose, global))
        return JNI_FALSE;
    const cinematic::Vec3 rootPosition =
        cinematic::transformPoint(global[rootIndex], {});
    const cinematic::Vec3 target{targetX, targetY, targetZ};
    if (std::fabs(target.z - rootPosition.z) > 1e-4f)
        return JNI_FALSE;

    float parentAngle = 0.0f;
    int parent = activeRig.bones[rootIndex].parent;
    while (parent >= 0) {
        const auto& rotation = activeRigPose[static_cast<std::size_t>(parent)].rotationEuler;
        if (std::fabs(rotation.x) > 1e-4f || std::fabs(rotation.y) > 1e-4f)
            return JNI_FALSE;
        parentAngle += rotation.z;
        parent = activeRig.bones[static_cast<std::size_t>(parent)].parent;
    }

    const auto& rootRotation = activeRigPose[rootIndex].rotationEuler;
    const auto& jointRotation = activeRigPose[jointIndex].rotationEuler;
    if (std::fabs(rootRotation.x) > 1e-4f || std::fabs(rootRotation.y) > 1e-4f ||
        std::fabs(jointRotation.x) > 1e-4f || std::fabs(jointRotation.y) > 1e-4f)
        return JNI_FALSE;

    const auto& firstOffset = activeRig.bones[jointIndex].bindLocal.position;
    const auto& secondOffset = activeRig.bones[endIndex].bindLocal.position;
    const float firstLength = firstOffset.length();
    const float secondLength = secondOffset.length();
    if (firstLength <= 1e-5f || secondLength <= 1e-5f)
        return JNI_FALSE;

    const cinematic::simulation::Vec3 ikRoot{
        rootPosition.x, rootPosition.y, rootPosition.z};
    const cinematic::simulation::Vec3 ikTarget{
        target.x, target.y, target.z};
    const auto solved = cinematic::simulation::TwoBoneIK::solve(
        ikRoot, ikTarget, firstLength, secondLength, bendPositive == JNI_TRUE);
    if (!solved.reachable) {
        logMessage(cinematic::LogLevel::Warning, "ik",
            "Two-bone IK target is outside the arm reach");
        return JNI_FALSE;
    }

    const float firstBaseAngle = std::atan2(firstOffset.y, firstOffset.x);
    const float secondBaseAngle = std::atan2(secondOffset.y, secondOffset.x);
    const float firstTargetAngle = std::atan2(
        solved.joint.y - rootPosition.y, solved.joint.x - rootPosition.x);
    const float secondTargetAngle = std::atan2(
        solved.end.y - solved.joint.y, solved.end.x - solved.joint.x);

    cinematic::Vec3 firstAfter = rootRotation;
    cinematic::Vec3 secondAfter = jointRotation;
    firstAfter.z = firstTargetAngle - parentAngle - firstBaseAngle;
    secondAfter.z = secondTargetAngle - parentAngle - firstAfter.z - secondBaseAngle;
    const cinematic::Vec3 firstBefore = rootRotation;
    const cinematic::Vec3 secondBefore = jointRotation;
    const std::uint64_t generation = activeRigGeneration;

    cinematic::EditorCommand command;
    command.label = "Solve two-bone arm IK";
    command.redo = [rootIndex, firstAfter, jointIndex, secondAfter, generation]() {
        return applyRigBonePairSnapshot(rootIndex, firstAfter,
                                        jointIndex, secondAfter, generation);
    };
    command.undo = [rootIndex, firstBefore, jointIndex, secondBefore, generation]() {
        return applyRigBonePairSnapshot(rootIndex, firstBefore,
                                        jointIndex, secondBefore, generation);
    };
    const bool applied = sceneEditor.execute(std::move(command));
    logMessage(applied ? cinematic::LogLevel::Info : cinematic::LogLevel::Error,
        "ik", applied ? "Two-bone arm IK solved" : "Two-bone arm IK failed");
    return applied ? JNI_TRUE : JNI_FALSE;
}


extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_getRigAnimationClips(JNIEnv* env, jclass) {
    if (!ready || !activeRigEntity || activeRigEntity != selectedEntity)
        return env->NewStringUTF("");
    std::ostringstream output;
    for (std::size_t i = 0; i < rigAnimationClips.size(); ++i) {
        const auto& clip = rigAnimationClips[i];
        output << i << "|" << clip.name << "|" << clip.duration << "|"
               << clip.tracks.size() << "\n";
    }
    const std::string value = output.str();
    return env->NewStringUTF(value.c_str());
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_createRigAnimationClip(
    JNIEnv* env, jclass, jstring jname) {
    if (!ready || !activeRigEntity || activeRigEntity != selectedEntity || !jname)
        return JNI_FALSE;
    const char* raw = env->GetStringUTFChars(jname, nullptr);
    if (!raw) return JNI_FALSE;
    std::string name(raw);
    env->ReleaseStringUTFChars(jname, raw);
    if (name.empty() || name.size() > 64 || rigAnimationClips.size() >= 64 ||
        name.find('|') != std::string::npos ||
        name.find('\n') != std::string::npos ||
        name.find('\r') != std::string::npos)
        return JNI_FALSE;
    for (const auto& existing : rigAnimationClips)
        if (existing.name == name) return JNI_FALSE;

    if (activeRigClipIndex < rigAnimationClips.size())
        rigAnimationClips[activeRigClipIndex] = activeRigClip;
    cinematic::AnimationClip clip;
    clip.name = name;
    rigAnimationClips.push_back(clip);
    activeRigClipIndex = rigAnimationClips.size() - 1;
    activeRigClip = std::move(clip);
    if (!rigAnimator.play(&activeRigClip, true) ||
        !animationRuntime.addClip(activeRigEntity, activeRigClip) ||
        !animationRuntime.play(activeRigEntity, activeRigClip.name, true))
        return JNI_FALSE;
    logMessage(cinematic::LogLevel::Info, "animation",
        "Created animation clip: " + name);
    return JNI_TRUE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_generateRigWalkCycle(JNIEnv*,jclass) {
    if(!ready || !activeRigEntity || activeRigEntity!=selectedEntity ||
       activeRig.bones.size()<11 || activeRigPose.size()!=activeRig.bones.size() ||
       rigAnimationClips.size()>=64) return JNI_FALSE;
    const cinematic::AnimationClip previousClip=activeRigClip;
    const std::size_t previousIndex=activeRigClipIndex;
    if(activeRigClipIndex<rigAnimationClips.size())
        rigAnimationClips[activeRigClipIndex]=activeRigClip;
    cinematic::AnimationClip clip;
    clip.name="Generated Walk Cycle";
    unsigned suffix=1;
    auto exists=[&](const std::string& name) {
        return std::any_of(rigAnimationClips.begin(),rigAnimationClips.end(),
            [&](const cinematic::AnimationClip& item){return item.name==name;});
    };
    while(exists(clip.name) && suffix<1000)
        clip.name="Generated Walk Cycle "+std::to_string(++suffix);
    clip.duration=1.0f;
    constexpr float pi=3.14159265358979323846f;
    const float times[5]={0.0f,0.25f,0.5f,0.75f,1.0f};
    for(float time:times) {
        const float phase=(time>=0.999f)?0.0f:std::sin(2.0f*pi*time);
        const float bounce=0.035f*(1.0f-std::cos(4.0f*pi*time))*0.5f;
        auto pose=activeRigPose;
        pose[1].position.y=activeRig.bones[1].bindLocal.position.y+bounce;
        pose[2].rotationEuler.z=activeRig.bones[2].bindLocal.rotationEuler.z-phase*0.055f;
        pose[3].rotationEuler.z=activeRig.bones[3].bindLocal.rotationEuler.z+phase*0.42f;
        pose[4].rotationEuler.z=activeRig.bones[4].bindLocal.rotationEuler.z+
            std::max(0.0f,-phase)*0.22f;
        pose[6].rotationEuler.z=activeRig.bones[6].bindLocal.rotationEuler.z-phase*0.42f;
        pose[7].rotationEuler.z=activeRig.bones[7].bindLocal.rotationEuler.z+
            std::max(0.0f,phase)*0.22f;
        pose[9].rotationEuler.z=activeRig.bones[9].bindLocal.rotationEuler.z-phase*0.58f;
        pose[10].rotationEuler.z=activeRig.bones[10].bindLocal.rotationEuler.z+phase*0.58f;
        for(std::size_t bone=0;bone<pose.size();++bone)
            if(!clip.addKey(static_cast<cinematic::BoneId>(bone),time,
                pose[bone],activeRig.bones.size())) return JNI_FALSE;
    }
    rigAnimationClips.push_back(clip);
    activeRigClipIndex=rigAnimationClips.size()-1;
    activeRigClip=std::move(clip);
    if (!rigAnimator.play(&activeRigClip, true) ||
        !animationRuntime.addClip(activeRigEntity, activeRigClip) ||
        !animationRuntime.play(activeRigEntity, activeRigClip.name, true)) {
        rigAnimationClips.pop_back();
        activeRigClip=previousClip;
        activeRigClipIndex=previousIndex;
        return JNI_FALSE;
    }
    if(!applyRigAnimationFrame(transformTimeline.currentFrame())) {
        rigAnimationClips.pop_back();
        activeRigClip=previousClip;
        activeRigClipIndex=previousIndex;
        return JNI_FALSE;
    }
    logMessage(cinematic::LogLevel::Info,"animation",
        "Generated a one-second cyclic walk animation with all rig bone tracks");
    return JNI_TRUE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_selectRigAnimationClip(
    JNIEnv*, jclass, jint clipIndex) {
    if (!ready || !activeRigEntity || activeRigEntity != selectedEntity ||
        clipIndex < 0 || static_cast<std::size_t>(clipIndex) >= rigAnimationClips.size())
        return JNI_FALSE;
    if (activeRigClipIndex < rigAnimationClips.size())
        rigAnimationClips[activeRigClipIndex] = activeRigClip;
    const auto previous = activeRigClip;
    const std::size_t previousIndex = activeRigClipIndex;
    const std::size_t nextIndex = static_cast<std::size_t>(clipIndex);
    const auto next = rigAnimationClips[nextIndex];
    const std::uint64_t generation = activeRigGeneration;
    cinematic::EditorCommand command;
    command.label = "Select animation clip";
    command.redo = [previousIndex, nextIndex, next, generation]() {
        if (generation != activeRigGeneration || nextIndex >= rigAnimationClips.size())
            return false;
        if (previousIndex < rigAnimationClips.size())
            rigAnimationClips[previousIndex] = activeRigClip;
        const float previousTime = rigAnimator.time();
        rigBlendSourceClip = activeRigClip;
        activeRigClipIndex = nextIndex;
        activeRigClip = next;
        const bool started = animationRuntime.addClip(activeRigEntity, activeRigClip) &&
            animationRuntime.blendTo(activeRigEntity, activeRigClip.name,
                                     rigBlendDurationSeconds, true) &&
            rigAnimator.play(&rigBlendSourceClip, true) &&
            rigAnimator.seek(previousTime) &&
            rigAnimator.blendTo(&activeRigClip, rigBlendDurationSeconds, true);
        if (started && applyRigAnimationFrame(transformTimeline.currentFrame()))
            return true;
        activeRigClipIndex = previousIndex;
        activeRigClip = rigAnimationClips[previousIndex];
        return false;
    };
    command.undo = [previous, previousIndex, nextIndex, generation]() {
        if (generation != activeRigGeneration || previousIndex >= rigAnimationClips.size() ||
            nextIndex >= rigAnimationClips.size())
            return false;
        rigAnimationClips[nextIndex] = activeRigClip;
        activeRigClipIndex = previousIndex;
        activeRigClip = previous;
        rigBlendSourceClip = rigAnimationClips[nextIndex];
        if (!animationRuntime.addClip(activeRigEntity, activeRigClip) ||
            !animationRuntime.blendTo(activeRigEntity, activeRigClip.name,
                                      rigBlendDurationSeconds, true) ||
            !rigAnimator.play(&rigBlendSourceClip, true) ||
            !rigAnimator.blendTo(&activeRigClip, rigBlendDurationSeconds, true)) return false;
        return applyRigAnimationFrame(transformTimeline.currentFrame());
    };
    const bool selected = sceneEditor.execute(std::move(command));
    if (selected) logMessage(cinematic::LogLevel::Info, "animation",
        "Selected animation clip: " + activeRigClip.name);
    return selected ? JNI_TRUE : JNI_FALSE;
}


extern "C" JNIEXPORT jfloat JNICALL
Java_com_cinematic_engine_NativeBridge_getRigBlendDuration(JNIEnv*, jclass) {
    return rigBlendDurationSeconds;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_setRigBlendDuration(JNIEnv*, jclass, jfloat seconds) {
    if (!std::isfinite(seconds) || seconds < 0.0f || seconds > 5.0f)
        return JNI_FALSE;
    rigBlendDurationSeconds = seconds;
    logMessage(cinematic::LogLevel::Info, "animation",
        "Clip cross-fade duration set to " + std::to_string(seconds) + " seconds");
    return JNI_TRUE;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_getFacialRigControls(JNIEnv* env, jclass) {
    if (!ready || !activeRigEntity || activeRigEntity != selectedEntity ||
        !activeFacialRig.valid()) return env->NewStringUTF("");
    std::ostringstream output;
    for (const char* name : {"Smile","JawOpen","BlinkLeft","BlinkRight"})
        output << name << "|" << activeFacialRig.controlValue(name) << "|"
               << activeFacialRig.keyframeCount(name) << "\n";
    const std::string value=output.str();
    return env->NewStringUTF(value.c_str());
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_setFacialRigControl(
    JNIEnv* env, jclass, jstring jname, jfloat value) {
    if (!ready || !activeRigEntity || activeRigEntity != selectedEntity ||
        !jname || !std::isfinite(value) || value<0.0f || value>1.0f)
        return JNI_FALSE;
    const char* raw=env->GetStringUTFChars(jname,nullptr);
    if(!raw) return JNI_FALSE;
    const std::string name(raw);
    env->ReleaseStringUTFChars(jname,raw);
    const float before=activeFacialRig.controlValue(name);
    const std::uint64_t generation=activeRigGeneration;
    cinematic::EditorCommand command;
    command.label="Adjust facial control: "+name;
    command.redo=[name,value,generation]() {
        if(generation!=activeRigGeneration || !activeFacialRig.setControl(name,value) ||
           !animationRuntime.setFacialControl(activeRigEntity,name,value))
            return false;
        return applyRigPoseSnapshot(activeRigPose,generation);
    };
    command.undo=[name,before,generation]() {
        if(generation!=activeRigGeneration || !activeFacialRig.setControl(name,before) ||
           !animationRuntime.setFacialControl(activeRigEntity,name,before))
            return false;
        return applyRigPoseSnapshot(activeRigPose,generation);
    };
    return sceneEditor.execute(std::move(command)) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_addFacialKeyframes(JNIEnv*, jclass) {
    if (!ready || !activeRigEntity || activeRigEntity != selectedEntity ||
        !activeFacialRig.valid()) return JNI_FALSE;
    const float rate=transformTimeline.frameRate();
    if(rate<=0.0f) return JNI_FALSE;
    const float time=transformTimeline.currentFrame()/rate;
    bool added=false;
    for(const char* name:{"Smile","JawOpen","BlinkLeft","BlinkRight"}) {
        const float value = activeFacialRig.controlValue(name);
        if(!activeFacialRig.addControlKeyframe(name,time,value) ||
           !animationRuntime.addFacialKeyframe(activeRigEntity,name,time,value))
            return JNI_FALSE;
        added=true;
    }
    logMessage(cinematic::LogLevel::Info,"facial_animation",
        "Recorded facial controls at timeline frame "+
        std::to_string(transformTimeline.currentFrame()));
    return added ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_getVolumetricWeather(JNIEnv* env,jclass) {
    std::ostringstream out;
    out << volumetricDensity << "|" << volumetricWindX << "|"
        << volumetricWindZ << "|" << volumetricSteps;
    return env->NewStringUTF(out.str().c_str());
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_setVolumetricWeather(
    JNIEnv*,jclass,jfloat density,jfloat windX,jfloat windZ,jint steps) {
    if(!ready || !std::isfinite(density) || !std::isfinite(windX) ||
       !std::isfinite(windZ) || density<0.0f || density>1.0f ||
       windX < -3.0f || windX > 3.0f || windZ < -3.0f || windZ > 3.0f ||
       steps<0 || steps>8) return JNI_FALSE;
    const float beforeDensity=volumetricDensity, beforeWindX=volumetricWindX,
        beforeWindZ=volumetricWindZ;
    const int beforeSteps=volumetricSteps;
    cinematic::EditorCommand command;
    command.label="Set volumetric weather";
    command.redo=[density,windX,windZ,steps]() {
        volumetricDensity=density; volumetricWindX=windX;
        volumetricWindZ=windZ; volumetricSteps=steps;
        return true;
    };
    command.undo=[beforeDensity,beforeWindX,beforeWindZ,beforeSteps]() {
        volumetricDensity=beforeDensity; volumetricWindX=beforeWindX;
        volumetricWindZ=beforeWindZ; volumetricSteps=beforeSteps;
        return true;
    };
    const bool changed=sceneEditor.execute(std::move(command));
    if(changed) logMessage(cinematic::LogLevel::Info,"volumetric_weather",
        "GPU volumetric weather updated");
    return changed ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_getVfxConfig(JNIEnv* env, jclass) {
    std::ostringstream output;
    output << vfxConfig.emissionRate << "|"
           << vfxConfig.particleLifetime << "|"
           << vfxConfig.particleSize << "|"
           << vfxConfig.gravity.y << "|"
           << vfxConfig.maximumParticles << "|"
           << vfxConfig.initialVelocity.x << "|"
           << vfxConfig.initialVelocity.y << "|"
           << vfxConfig.initialVelocity.z;
    const std::string value = output.str();
    return env->NewStringUTF(value.c_str());
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_setVfxConfig(
    JNIEnv*, jclass, jfloat emissionRate, jfloat lifetime,
    jfloat particleSize, jfloat gravityY, jint maximumParticles,
    jfloat velocityX, jfloat velocityY, jfloat velocityZ) {
    if (!ready || !std::isfinite(emissionRate) || !std::isfinite(lifetime) ||
        !std::isfinite(particleSize) || !std::isfinite(gravityY) ||
        !std::isfinite(velocityX) || !std::isfinite(velocityY) ||
        !std::isfinite(velocityZ) || emissionRate < 0.0f ||
        emissionRate > 240.0f || lifetime < 0.1f || lifetime > 10.0f ||
        particleSize < 0.01f || particleSize > 1.0f ||
        gravityY < -20.0f || gravityY > 20.0f ||
        maximumParticles < 1 || maximumParticles > 256 ||
        std::fabs(velocityX) > 20.0f || std::fabs(velocityY) > 20.0f ||
        std::fabs(velocityZ) > 20.0f)
        return JNI_FALSE;

    const cinematic::ParticleEmitterConfig before = vfxConfig;
    cinematic::ParticleEmitterConfig after = before;
    after.emissionRate = emissionRate;
    after.particleLifetime = lifetime;
    after.particleSize = particleSize;
    after.gravity.y = gravityY;
    after.maximumParticles = static_cast<std::size_t>(maximumParticles);
    after.initialVelocity = {velocityX, velocityY, velocityZ};
    const auto applyConfig = [](const cinematic::ParticleEmitterConfig& config) {
        vfxConfig = config;
        if (vfxEnabled) {
            vfxEmitter.setConfig(vfxConfig);
            vfxEmitter.setEnabled(true);
            updateVfx();
        }
        return true;
    };
    cinematic::EditorCommand command;
    command.label = "Set particle emitter";
    command.redo = [after, applyConfig]() { return applyConfig(after); };
    command.undo = [before, applyConfig]() { return applyConfig(before); };
    const bool changed = sceneEditor.execute(std::move(command));
    if (changed) logMessage(cinematic::LogLevel::Info, "vfx",
        "Particle emitter settings updated");
    return changed ? JNI_TRUE : JNI_FALSE;
}


extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_runScriptCommand(
    JNIEnv* env, jclass, jstring source) {
    if (!ready || !scriptingInitialized || !source)
        return env->NewStringUTF("ERROR: scripting runtime is unavailable");
    const char* raw = env->GetStringUTFChars(source, nullptr);
    if (!raw) return env->NewStringUTF("ERROR: could not read command text");
    const std::string script(raw);
    env->ReleaseStringUTFChars(source, raw);
    if (script.size() > 4096)
        return env->NewStringUTF("ERROR: command text exceeds 4096 bytes");

    std::istringstream input(script);
    std::ostringstream output;
    std::string line;
    std::size_t lineNumber = 0;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (++lineNumber > 64) {
            output << "ERROR: maximum 64 commands per run\n";
            break;
        }
        std::istringstream tokens(line);
        std::string commandName;
        if (!(tokens >> commandName)) continue;
        std::vector<cinematic::ScriptValue> arguments;
        if (commandName == "rename_selected") {
            std::string name;
            std::getline(tokens, name);
            const auto first = name.find_first_not_of(" \t");
            if (first != std::string::npos) name.erase(0, first);
            const auto last = name.find_last_not_of(" \t");
            if (last != std::string::npos) name.erase(last + 1);
            if (name.size() >= 2 && name.front() == '"' && name.back() == '"')
                name = name.substr(1, name.size() - 2);
            arguments.emplace_back(name);
        } else {
            std::string token;
            while (tokens >> token) {
                char* end = nullptr;
                const double number = std::strtod(token.c_str(), &end);
                if (end && end != token.c_str() && *end == '\0')
                    arguments.emplace_back(number);
                else
                    arguments.emplace_back(token);
            }
        }
        const bool success = scriptingSystem.execute(1, commandName, arguments);
        if (commandName == "help" && success)
            output << "Commands: help, create_cube, duplicate_selected, delete_selected, "
                   << "rename_selected NAME, select_next, set_light_intensity VALUE, "
                   << "start_vfx, stop_vfx, burst_particles\n";
        else
            output << (success ? "OK: " : "ERROR: ") << commandName << "\n";
        logMessage(success ? cinematic::LogLevel::Info : cinematic::LogLevel::Warning,
            "scripting", (success ? "Executed " : "Rejected ") + commandName);
    }
    const std::string result = output.str().empty()
        ? "No commands supplied" : output.str();
    return env->NewStringUTF(result.c_str());
}


extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_previewAiPrompt(
    JNIEnv* env, jclass, jstring promptText) {
    if (!promptText)
        return env->NewStringUTF("ERROR: enter an instruction");
    const char* raw = env->GetStringUTFChars(promptText, nullptr);
    if (!raw) return env->NewStringUTF("ERROR: could not read instruction");
    const std::string request(raw);
    env->ReleaseStringUTFChars(promptText, raw);

    cinematic::ai::AIEngine engine;
    cinematic::ai::Plan plan;
    std::string error;
    if (!engine.createPlan({request, cinematic::ai::ProviderKind::Local},
                           plan, error))
        return env->NewStringUTF(("AI could not prepare an action: " + error).c_str());

    std::ostringstream preview;
    preview << "PROVIDER: LOCAL OFFLINE\n"
            << plan.explanation << "\n\nPROPOSED ACTIONS";
    for (const auto& item : plan.actions)
        preview << "\n• " << item.label;
    preview << "\n\nNothing has changed yet. Choose APPLY to execute.";
    return env->NewStringUTF(preview.str().c_str());
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_applyAiPrompt(
    JNIEnv* env, jclass, jstring promptText) {
    if (!ready || !scriptingInitialized || !promptText)
        return env->NewStringUTF("ERROR: editor scripting runtime is unavailable");
    const char* raw = env->GetStringUTFChars(promptText, nullptr);
    if (!raw) return env->NewStringUTF("ERROR: could not read instruction");
    const std::string request(raw);
    env->ReleaseStringUTFChars(promptText, raw);

    cinematic::ai::AIEngine engine;
    cinematic::ai::Plan plan;
    std::string error;
    if (!engine.createPlan({request, cinematic::ai::ProviderKind::Local},
                           plan, error))
        return env->NewStringUTF(("ERROR: " + error).c_str());

    std::ostringstream output;
    for (const auto& item : plan.actions) {
        if (item.kind == cinematic::ai::ActionKind::Help) {
            output << plan.explanation;
            continue;
        }
        if (item.script.empty()) {
            output << "ERROR: action has no registered editor operation";
            return env->NewStringUTF(output.str().c_str());
        }
        const bool ok = scriptingSystem.execute(
            1, item.script, std::vector<cinematic::ScriptValue>{});
        if (!ok) {
            output << "ERROR: editor rejected action: " << item.label;
            logMessage(cinematic::LogLevel::Warning, "ai",
                "AI action rejected: " + item.label);
            return env->NewStringUTF(output.str().c_str());
        }
        output << "Applied: " << item.label << "\n";
        logMessage(cinematic::LogLevel::Info, "ai",
            "AI applied editor action: " + item.label);
    }
    return env->NewStringUTF(output.str().c_str());
}


extern "C" JNIEXPORT jlong JNICALL
Java_com_cinematic_engine_NativeBridge_nodeGraphCreateNode(
    JNIEnv*, jclass, jint kind, jfloat x, jfloat y) {
    if (!std::isfinite(x) || !std::isfinite(y) ||
        std::fabs(x) > 100000.0f || std::fabs(y) > 100000.0f) return 0;
    cinematic::NodeDefinition definition;
    switch (kind) {
        case 0:
            definition.name = "Float Value"; definition.category = "Input";
            definition.outputs = {{"Value", cinematic::NodePinType::Float}}; break;
        case 1:
            definition.name = "Add"; definition.category = "Math";
            definition.inputs = {{"A", cinematic::NodePinType::Float}, {"B", cinematic::NodePinType::Float}};
            definition.outputs = {{"Value", cinematic::NodePinType::Float}}; break;
        case 2:
            definition.name = "Multiply"; definition.category = "Math";
            definition.inputs = {{"A", cinematic::NodePinType::Float}, {"B", cinematic::NodePinType::Float}};
            definition.outputs = {{"Value", cinematic::NodePinType::Float}}; break;
        case 3:
            definition.name = "Float Output"; definition.category = "Output";
            definition.inputs = {{"Value", cinematic::NodePinType::Float}}; break;
        default: return 0;
    }
    return static_cast<jlong>(nodeGraphEditor.createNode(definition, {x, y}));
}
extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_nodeGraphMoveNode(JNIEnv*, jclass, jlong id, jfloat x, jfloat y) {
    if (id <= 0 || !std::isfinite(x) || !std::isfinite(y) ||
        std::fabs(x) > 100000.0f || std::fabs(y) > 100000.0f) return JNI_FALSE;
    return nodeGraphEditor.moveNode(static_cast<std::uint64_t>(id), {x, y}) ? JNI_TRUE : JNI_FALSE;
}
extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_nodeGraphSelectNode(JNIEnv*, jclass, jlong id) {
    if (id <= 0) return JNI_FALSE;
    return nodeGraphEditor.select(static_cast<std::uint64_t>(id)) ? JNI_TRUE : JNI_FALSE;
}
extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_nodeGraphConnect(
    JNIEnv*, jclass, jlong source, jlong destination, jint inputIndex) {
    if (source <= 0 || destination <= 0 || inputIndex < 0) return JNI_FALSE;
    const auto* node = nodeGraph.findNode(static_cast<std::uint64_t>(destination));
    if (!node || static_cast<std::size_t>(inputIndex) >= node->definition.inputs.size()) return JNI_FALSE;
    const auto& input = node->definition.inputs[static_cast<std::size_t>(inputIndex)].name;
    return nodeGraphEditor.connect(static_cast<std::uint64_t>(source), "Value",
        static_cast<std::uint64_t>(destination), input) ? JNI_TRUE : JNI_FALSE;
}
extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_nodeGraphDeleteSelected(JNIEnv*, jclass) {
    return nodeGraphEditor.deleteSelection() ? JNI_TRUE : JNI_FALSE;
}
extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_nodeGraphClearSelection(JNIEnv*, jclass) {
    nodeGraphEditor.clearSelection();
}
extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_nodeGraphGetSnapshot(JNIEnv* env, jclass) {
    std::ostringstream out;
    for (const auto& node : nodeGraph.nodes()) {
        cinematic::GraphPoint p{};
        nodeGraphEditor.nodePosition(node.id, p);
        out << "N|" << node.id << "|" << node.definition.name << "|" << node.definition.category
            << "|" << p.x << "|" << p.y << "|";
        for (std::size_t i=0;i<node.definition.inputs.size();++i) { if(i) out << ","; out << node.definition.inputs[i].name; }
        out << "|";
        for (std::size_t i=0;i<node.definition.outputs.size();++i) { if(i) out << ","; out << node.definition.outputs[i].name; }
        out << "\n";
    }
    for (const auto& edge : nodeGraph.connections())
        out << "E|" << edge.sourceNode << "|" << edge.sourcePin << "|"
            << edge.destinationNode << "|" << edge.destinationPin << "\n";
    return env->NewStringUTF(out.str().c_str());
}
extern "C" JNIEXPORT jstring JNICALL
Java_com_cinematic_engine_NativeBridge_nodeGraphSaveState(JNIEnv* env, jclass) {
    std::vector<std::uint8_t> bytes;
    std::string layout;
    if (!nodeGraph.serialize(bytes) || !nodeGraphEditor.saveLayout(layout, 4u*1024u*1024u))
        return env->NewStringUTF("");
    static const char hex[] = "0123456789abcdef";
    auto encode = [&](const std::uint8_t* data, std::size_t size) {
        std::string out; out.reserve(size * 2);
        for (std::size_t i=0;i<size;++i) {
            out.push_back(hex[data[i] >> 4]);
            out.push_back(hex[data[i] & 15]);
        }
        return out;
    };
    const std::string graphHex = encode(bytes.data(), bytes.size());
    const std::string layoutHex = encode(
        reinterpret_cast<const std::uint8_t*>(layout.data()), layout.size());
    const std::string result = graphHex + "\n--LAYOUT--\n" + layoutHex;
    return env->NewStringUTF(result.c_str());
}
extern "C" JNIEXPORT jboolean JNICALL
Java_com_cinematic_engine_NativeBridge_nodeGraphLoadState(JNIEnv* env, jclass, jstring text) {
    if (!text) return JNI_FALSE;
    const char* chars = env->GetStringUTFChars(text, nullptr);
    if (!chars) return JNI_FALSE;
    const std::string state(chars); env->ReleaseStringUTFChars(text, chars);
    const std::string marker = "\n--LAYOUT--\n";
    const auto split = state.find(marker);
    if (split == std::string::npos || split > 128u*1024u*1024u) return JNI_FALSE;
    const std::string graphHex = state.substr(0, split);
    const std::string layoutHex = state.substr(split + marker.size());
    if ((graphHex.size()&1u) || (layoutHex.size()&1u) ||
        graphHex.size()>128u*1024u*1024u || layoutHex.size()>8u*1024u*1024u)
        return JNI_FALSE;
    auto nibble=[](char c)->int {
        if(c>='0'&&c<='9') return c-'0';
        if(c>='a'&&c<='f') return c-'a'+10;
        if(c>='A'&&c<='F') return c-'A'+10;
        return -1;
    };
    auto decode=[&](const std::string& hex, std::vector<std::uint8_t>& out)->bool {
        out.clear(); out.reserve(hex.size()/2);
        for(std::size_t i=0;i<hex.size();i+=2) {
            const int hi=nibble(hex[i]), lo=nibble(hex[i+1]);
            if(hi<0 || lo<0) return false;
            out.push_back(static_cast<std::uint8_t>((hi<<4)|lo));
        }
        return true;
    };
    std::vector<std::uint8_t> bytes, layoutBytes;
    if(!decode(graphHex,bytes) || !decode(layoutHex,layoutBytes)) return JNI_FALSE;
    const std::string layout(reinterpret_cast<const char*>(layoutBytes.data()), layoutBytes.size());
    cinematic::NodeGraph staged;
    if(!staged.deserialize(bytes)) return JNI_FALSE;
    cinematic::NodeGraphEditor stagedEditor(staged);
    if(!stagedEditor.loadLayout(layout,4u*1024u*1024u)) return JNI_FALSE;
    nodeGraph=std::move(staged);
    if(!nodeGraphEditor.loadLayout(layout,4u*1024u*1024u)) return JNI_FALSE;
    return JNI_TRUE;
}