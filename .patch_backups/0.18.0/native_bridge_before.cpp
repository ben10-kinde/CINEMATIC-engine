#include <jni.h>
#include <unordered_map>

#include "gles_renderer.hpp"
#include "cinematic/scene.hpp"
#include "cinematic/asset.hpp"
#include "cinematic/material.hpp"
#include "cinematic/mesh.hpp"
#include "cinematic/scene_renderer.hpp"
#include "cinematic/viewport_controller.hpp"

static cinematic::GLESRenderer renderer;
static cinematic::Camera camera;
static cinematic::ViewportController orbitCamera;

static cinematic::Scene scene;
static cinematic::MeshAssetLibrary meshLibrary;
static cinematic::MaterialLibrary materialLibrary;
static cinematic::SceneRenderFrame renderFrame;

static std::unordered_map<cinematic::MeshAssetId,
                          cinematic::GpuMesh> gpuMeshes;

static int viewWidth = 1;
static int viewHeight = 1;
static bool ready = false;

static bool createDefaultScene() {
    using namespace cinematic;

    scene = Scene{};
    meshLibrary = MeshAssetLibrary{};
    materialLibrary = MaterialLibrary{};
    gpuMeshes.clear();
    renderFrame.clear();

    Mesh cube = makeBox(
        "Cinematic Cube",
        {0.0f, 0.0f, 0.0f},
        {2.0f, 2.0f, 2.0f}
    );

    if (!cube.valid())
        return false;

    const MeshAssetId meshId = meshLibrary.create(cube);
    if (!meshId)
        return false;

    Material material;
    material.name = "Painterly Blue";
    material.baseColor = {0.15f, 0.65f, 0.95f};
    material.roughness = 0.55f;
    material.metallic = 0.05f;

    const MaterialId materialId =
        materialLibrary.create("Painterly Blue", material);

    if (!materialId)
        return false;

    const EntityId entity =
        scene.createNode("Main Object", 0, NodeKind::Mesh);

    if (!entity ||
        !scene.setMeshAsset(entity, meshId) ||
        !scene.setMaterial(entity, materialId))
        return false;

    const Mesh* sourceMesh = meshLibrary.find(meshId);
    if (!sourceMesh)
        return false;

    GpuMesh gpuMesh;
    if (!renderer.uploadMesh(*sourceMesh, gpuMesh))
        return false;

    gpuMeshes.emplace(meshId, gpuMesh);

    return true;
}

extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_init(JNIEnv*, jclass) {
    ready = false;

    if (!renderer.initialize(viewWidth, viewHeight))
        return;

    const float lightDirection[3] = {-0.4f, -0.8f, -0.5f};
    const float lightColor[3] = {1.0f, 0.92f, 0.80f};
    const float ambient[3] = {0.22f, 0.24f, 0.30f};
    const float fogColor[3] = {0.035f, 0.045f, 0.065f};
    const float baseColor[3] = {1.0f, 1.0f, 1.0f};
    const float emission[3] = {0.0f, 0.0f, 0.0f};

    renderer.setMaterial(
        baseColor, 0.55f, 0.05f, emission, 0.0f
    );

    renderer.setDirectionalLight(
        lightDirection, lightColor, 1.2f, ambient
    );

    renderer.setPainterlyStyle(
        5.0f,
        0.35f,
        0.18f,
        fogColor,
        0.015f,
        1.08f,
        1.10f
    );

    if (!createDefaultScene()) {
        renderer.shutdown();
        return;
    }

    ready = true;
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
    if (!ready)
        return;

    renderer.beginFrame();

    const float aspect =
        static_cast<float>(viewWidth) /
        static_cast<float>(viewHeight);

    if (!renderFrame.build(
            scene,
            meshLibrary,
            materialLibrary,
            orbitCamera,
            camera,
            aspect))
        return;

    renderer.drawScene(renderFrame, gpuMeshes);
}

extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_orbit(
    JNIEnv*, jclass, jfloat dx, jfloat dy) {

    orbitCamera.orbit(dx, dy, 0.006f);
}

extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_zoom(
    JNIEnv*, jclass, jfloat factor) {

    orbitCamera.zoom(factor);
}
