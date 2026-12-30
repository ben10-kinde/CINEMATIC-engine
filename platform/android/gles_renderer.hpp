#pragma once
#if defined(__ANDROID__)

#include <GLES3/gl3.h>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <string>

#include "cinematic/mesh.hpp"
#include "cinematic/material.hpp"
#include "cinematic/render_queue.hpp"
#include "cinematic/scene_renderer.hpp"

namespace cinematic {

struct Vertex {
    float position[3];
    float normal[3];
    float color[3];
};

struct SceneDrawStats {
    std::size_t submitted{};
    std::size_t drawn{};
    std::size_t skippedMissingGpuMesh{};
    std::size_t skippedInvalidNormalMatrix{};
};

struct GpuMesh {
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint ebo = 0;
    GLsizei indexCount = 0;

    bool valid() const {
        return vao && vbo && ebo && indexCount > 0;
    }
};

class GLESRenderer {
public:
    GLESRenderer() = default;
    ~GLESRenderer();

    GLESRenderer(const GLESRenderer&) = delete;
    GLESRenderer& operator=(const GLESRenderer&) = delete;

    bool initialize(int width, int height);
    void resize(int width, int height);
    void beginFrame(float r=0.035f, float g=0.045f,
                    float b=0.065f, float a=1.0f);

    bool createCube();
    void drawCube(const float* mvp);

    bool uploadMesh(const Mesh& mesh, GpuMesh& destination,
                    GLenum usage = GL_STATIC_DRAW);
    void releaseMesh(GpuMesh& mesh);

    void drawMesh(const GpuMesh& mesh, const float* mvp);
    void drawMesh(const GpuMesh& mesh, const float* mvp,
                  const Material& material);

    void drawRenderItem(const GpuMesh& mesh,
                        const RenderItem& item,
                        const Mat4& viewProjection);
    bool drawRenderItem(const GpuMesh& mesh,
                        const RenderItem& item,
                        const Mat4& viewProjection,
                        const Vec3& cameraPosition);
    SceneDrawStats drawScene(
        const SceneRenderFrame& frame,
        const std::unordered_map<MeshAssetId, GpuMesh>& gpuMeshes);

    void setMaterial(const float* baseColor, float roughness,
                     float metallic, const float* emission,
                     float emissionStrength);

    void setDirectionalLight(const float* direction,
                             const float* color, float intensity,
                             const float* ambient);

    void setPainterlyStyle(float bandCount, float outlineStrength,
                           float rimStrength, const float* fogColor,
                           float fogDensity, float saturation,
                           float contrast);

    void setVolumetricWeather(float density, float windX, float windZ,
                             float timeSeconds, int steps);

    void shutdown();
    const char* lastError() const { return error_.c_str(); }

private:
    GLuint compileShader(GLenum type, const char* source);
    bool createProgram();

    GLuint program_ = 0;
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    GLuint ebo_ = 0;
    GLsizei indexCount_ = 0;

    GLint mvpLocation_ = -1;
    GLint modelLocation_ = -1;
    GLint normalMatrixLocation_ = -1;
    GLint cameraPositionLocation_ = -1;
    GLint baseColorLocation_ = -1;
    GLint roughnessLocation_ = -1;
    GLint metallicLocation_ = -1;
    GLint emissionLocation_ = -1;
    GLint emissionStrengthLocation_ = -1;

    GLint lightDirectionLocation_ = -1;
    GLint lightColorLocation_ = -1;
    GLint lightIntensityLocation_ = -1;
    GLint ambientLocation_ = -1;

    GLint bandCountLocation_ = -1;
    GLint outlineStrengthLocation_ = -1;
    GLint rimStrengthLocation_ = -1;
    GLint fogColorLocation_ = -1;
    GLint fogDensityLocation_ = -1;
    GLint saturationLocation_ = -1;
    GLint contrastLocation_ = -1;
    GLint volumetricDensityLocation_ = -1;
    GLint weatherWindLocation_ = -1;
    GLint weatherTimeLocation_ = -1;
    GLint volumetricStepsLocation_ = -1;

    std::string error_;
};

}
#endif
