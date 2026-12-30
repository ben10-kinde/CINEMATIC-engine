#include "gles_renderer.hpp"
#if defined(__ANDROID__)
#include <algorithm>
#include <cstddef>
#include <cmath>
#include <limits>
#include <vector>

namespace cinematic {
namespace {
bool clearGlErrors() {
    // OpenGL exposes a finite error set. Never spin indefinitely.
    for (int i = 0; i < 32; ++i) {
        if (glGetError() == GL_NO_ERROR)
            return true;
    }
    return false;
}

constexpr const char* kVertexShader = R"GLSL(#version 300 es
precision highp float;
layout(location=0) in vec3 aPosition;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec3 aColor;
uniform mat4 uMVP;
uniform mat4 uModel;
uniform mat3 uNormalMatrix;
out vec3 vColor;
out vec3 vNormal;
out vec3 vWorldPosition;
void main() {
    vec4 worldPosition = uModel * vec4(aPosition, 1.0);
    gl_Position = uMVP * vec4(aPosition, 1.0);
    vColor = aColor;
    vNormal = normalize(uNormalMatrix * aNormal);
    vWorldPosition = worldPosition.xyz;
}
)GLSL";
constexpr const char* kFragmentShader = R"GLSL(#version 300 es
precision highp float;
in vec3 vColor;
in vec3 vNormal;
in vec3 vWorldPosition;
uniform vec3 uCameraPosition;
uniform vec3 uBaseColor;
uniform float uRoughness;
uniform float uMetallic;
uniform vec3 uEmission;
uniform float uEmissionStrength;
uniform vec3 uLightDirection;
uniform vec3 uLightColor;
uniform float uLightIntensity;
uniform vec3 uAmbient;
uniform float uBandCount;
uniform float uOutlineStrength;
uniform float uRimStrength;
uniform vec3 uFogColor;
uniform float uFogDensity;
uniform float uSaturation;
uniform float uContrast;
uniform float uVolumetricDensity;
uniform vec2 uWeatherWind;
uniform float uWeatherTime;
uniform int uVolumetricSteps;
out vec4 fragColor;
void main() {
    vec3 n = normalize(vNormal);
    vec3 l = normalize(-uLightDirection);
    float ndl = max(dot(n, l), 0.0);
    float bands = max(uBandCount, 2.0);
    float band = floor(ndl * bands) / (bands - 1.0);
    band = clamp(band, 0.12, 1.0);
    vec3 albedo = uBaseColor * vColor;
    vec3 diffuse = albedo * (uAmbient + uLightColor * band * uLightIntensity);
    vec3 viewDelta = uCameraPosition - vWorldPosition;
    vec3 viewDir = length(viewDelta) > 1.0e-6
        ? normalize(viewDelta) : vec3(0.0, 0.0, 1.0);
    vec3 halfDir = normalize(l + viewDir);
    float glossPower = mix(96.0, 5.0, clamp(uRoughness, 0.02, 1.0));
    float highlight = pow(max(dot(n, halfDir), 0.0), glossPower) * (0.08 + 0.32 * uMetallic);
    vec3 color = diffuse * (1.0 - 0.35 * uMetallic) + uLightColor * highlight * uLightIntensity;
    float rim = pow(1.0 - max(dot(n, viewDir), 0.0), 2.2) * uRimStrength;
    color += uLightColor * rim;
    color += uEmission * uEmissionStrength;
    float edge = length(vec2(dFdx(n.x) + dFdy(n.x), dFdx(n.y) + dFdy(n.y)));
    color *= 1.0 - clamp(edge * uOutlineStrength, 0.0, 0.82);
    float luminance = dot(color, vec3(0.2126, 0.7152, 0.0722));
    color = mix(vec3(luminance), color, max(uSaturation, 0.0));
    color = (color - 0.5) * max(uContrast, 0.0) + 0.5;
    float depth = gl_FragCoord.z;
    float fog = 1.0 - exp(-max(uFogDensity, 0.0) * depth * 8.0);
    color = mix(color, uFogColor, clamp(fog, 0.0, 0.92));
    if (uVolumetricDensity > 0.0001 && uVolumetricSteps > 0) {
        vec3 ray = vWorldPosition - uCameraPosition;
        float rayLength = length(ray);
        float stepLength = rayLength / float(uVolumetricSteps);
        float transmittance = 1.0;
        float scattering = 0.0;
        for (int i = 0; i < 8; ++i) {
            if (i >= uVolumetricSteps) break;
            float t = (float(i) + 0.5) / float(uVolumetricSteps);
            vec3 samplePosition = uCameraPosition + ray * t;
            samplePosition.xz += uWeatherWind * uWeatherTime;
            vec3 cell = floor(samplePosition * 0.32);
            float noiseValue = fract(sin(dot(cell,
                vec3(12.9898, 78.233, 37.719))) * 43758.5453);
            float heightFade = clamp(1.0 - max(samplePosition.y, 0.0) * 0.04,
                                     0.15, 1.0);
            float localDensity = uVolumetricDensity *
                (0.55 + 0.45 * noiseValue) * heightFade;
            float attenuation = exp(-localDensity * stepLength);
            scattering += transmittance * (1.0 - attenuation);
            transmittance *= attenuation;
        }
        color = mix(color, uFogColor, clamp(scattering, 0.0, 0.88));
    }

    fragColor = vec4(max(color, vec3(0.0)), 1.0);
}
)GLSL";
}

GLESRenderer::~GLESRenderer() { shutdown(); }

GLuint GLESRenderer::compileShader(GLenum type, const char* source) {
    GLuint shader = glCreateShader(type);
    if (!shader) { error_ = "glCreateShader failed"; return 0; }
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok != GL_TRUE) {
        GLint length = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
        std::string log;
        if (length > 1) {
            log.resize(static_cast<std::size_t>(length));
            GLsizei written = 0;
            glGetShaderInfoLog(shader, length, &written, log.data());
            if (written >= 0) log.resize(static_cast<std::size_t>(written));
        }
        error_ = "Shader compilation failed: " + log;
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

bool GLESRenderer::createProgram() {
    GLuint vs = compileShader(GL_VERTEX_SHADER, kVertexShader);
    if (!vs) return false;
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, kFragmentShader);
    if (!fs) { glDeleteShader(vs); return false; }
    program_ = glCreateProgram();
    glAttachShader(program_, vs);
    glAttachShader(program_, fs);
    glLinkProgram(program_);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = GL_FALSE;
    glGetProgramiv(program_, GL_LINK_STATUS, &ok);
    if (ok != GL_TRUE) {
        GLint length = 0;
        glGetProgramiv(program_, GL_INFO_LOG_LENGTH, &length);
        std::string log;
        if (length > 1) {
            log.resize(static_cast<std::size_t>(length));
            GLsizei written = 0;
            glGetProgramInfoLog(program_, length, &written, log.data());
            if (written >= 0) log.resize(static_cast<std::size_t>(written));
        }
        error_ = "Shader program link failed: " + log;
        glDeleteProgram(program_);
        program_ = 0;
        return false;
    }
    mvpLocation_ = glGetUniformLocation(program_, "uMVP");
    modelLocation_ = glGetUniformLocation(program_, "uModel");
    normalMatrixLocation_ = glGetUniformLocation(program_, "uNormalMatrix");
    cameraPositionLocation_ = glGetUniformLocation(program_, "uCameraPosition");
    baseColorLocation_ = glGetUniformLocation(program_, "uBaseColor");
    roughnessLocation_ = glGetUniformLocation(program_, "uRoughness");
    metallicLocation_ = glGetUniformLocation(program_, "uMetallic");
    emissionLocation_ = glGetUniformLocation(program_, "uEmission");
    emissionStrengthLocation_ = glGetUniformLocation(program_, "uEmissionStrength");
    lightDirectionLocation_ = glGetUniformLocation(program_, "uLightDirection");
    lightColorLocation_ = glGetUniformLocation(program_, "uLightColor");
    lightIntensityLocation_ = glGetUniformLocation(program_, "uLightIntensity");
    ambientLocation_ = glGetUniformLocation(program_, "uAmbient");
    bandCountLocation_ = glGetUniformLocation(program_, "uBandCount");
    outlineStrengthLocation_ = glGetUniformLocation(program_, "uOutlineStrength");
    rimStrengthLocation_ = glGetUniformLocation(program_, "uRimStrength");
    fogColorLocation_ = glGetUniformLocation(program_, "uFogColor");
    fogDensityLocation_ = glGetUniformLocation(program_, "uFogDensity");
    saturationLocation_ = glGetUniformLocation(program_, "uSaturation");
    contrastLocation_ = glGetUniformLocation(program_, "uContrast");
    volumetricDensityLocation_ = glGetUniformLocation(program_, "uVolumetricDensity");
    weatherWindLocation_ = glGetUniformLocation(program_, "uWeatherWind");
    weatherTimeLocation_ = glGetUniformLocation(program_, "uWeatherTime");
    volumetricStepsLocation_ = glGetUniformLocation(program_, "uVolumetricSteps");
    if (mvpLocation_ >= 0 && modelLocation_ >= 0 &&
        normalMatrixLocation_ >= 0 && cameraPositionLocation_ >= 0 &&
        baseColorLocation_ >= 0 && roughnessLocation_ >= 0 &&
        metallicLocation_ >= 0 && emissionLocation_ >= 0 &&
        emissionStrengthLocation_ >= 0 && lightDirectionLocation_ >= 0 &&
        lightColorLocation_ >= 0 && lightIntensityLocation_ >= 0 &&
        ambientLocation_ >= 0 && bandCountLocation_ >= 0 &&
        outlineStrengthLocation_ >= 0 && rimStrengthLocation_ >= 0 &&
        fogColorLocation_ >= 0 && fogDensityLocation_ >= 0 &&
        saturationLocation_ >= 0 && contrastLocation_ >= 0 &&
        volumetricDensityLocation_ >= 0 && weatherWindLocation_ >= 0 &&
        weatherTimeLocation_ >= 0 && volumetricStepsLocation_ >= 0) {
        glUseProgram(program_);
        glUniform1f(bandCountLocation_, 4.0f);
        glUniform1f(outlineStrengthLocation_, 0.0f);
        glUniform1f(rimStrengthLocation_, 0.12f);
        glUniform3f(fogColorLocation_, 0.035f, 0.045f, 0.065f);
        glUniform1f(fogDensityLocation_, 0.0f);
        glUniform1f(saturationLocation_, 1.0f);
        glUniform1f(contrastLocation_, 1.0f);
        glUniform1f(volumetricDensityLocation_, 0.0f);
        glUniform2f(weatherWindLocation_, 0.0f, 0.0f);
        glUniform1f(weatherTimeLocation_, 0.0f);
        glUniform1i(volumetricStepsLocation_, 0);
        const Mat4 identity4 = Mat4::identity();
        const Mat3 identity3 = Mat3::identity();
        glUniformMatrix4fv(modelLocation_, 1, GL_FALSE, identity4.v.data());
        glUniformMatrix3fv(normalMatrixLocation_, 1, GL_FALSE, identity3.v.data());
        glUniform3f(cameraPositionLocation_, 0.0f, 0.0f, 1.0f);
    }
    return mvpLocation_ >= 0 && modelLocation_ >= 0 &&
           normalMatrixLocation_ >= 0 && cameraPositionLocation_ >= 0;
}

bool GLESRenderer::initialize(int width, int height) {
    // A recreated EGL context invalidates all previous GPU object names.
    program_ = 0;
    vao_ = 0;
    vbo_ = 0;
    ebo_ = 0;
    indexCount_ = 0;
    error_.clear();

    if (width <= 0 || height <= 0) { error_ = "Invalid viewport size"; return false; }
    const char* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    if (!version) { error_ = "No current OpenGL ES context"; return false; }
    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    return createProgram();
}

void GLESRenderer::resize(int width, int height) {
    if (width > 0 && height > 0) glViewport(0, 0, width, height);
}

void GLESRenderer::beginFrame(float r, float g, float b, float a) {
    glClearColor(r, g, b, a);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}


bool GLESRenderer::uploadMesh(const Mesh& mesh,
                              GpuMesh& destination,
                              GLenum usage) {
    if (!program_) {
        error_ = "Renderer is not initialized";
        return false;
    }

    if (!mesh.valid() || mesh.vertices.empty() ||
        mesh.triangles.empty()) {
        error_ = "Mesh is invalid or has no renderable geometry";
        return false;
    }

    if (mesh.triangles.size() >
        std::numeric_limits<std::size_t>::max() / 3) {
        error_ = "Mesh index count overflow";
        return false;
    }

    if (mesh.vertices.size() >
        static_cast<std::size_t>(std::numeric_limits<GLuint>::max())) {
        error_ = "Mesh has too many vertices for GPU indices";
        return false;
    }

    const std::size_t indexCount = mesh.triangles.size() * 3;

    if (indexCount >
        static_cast<std::size_t>(
            std::numeric_limits<GLsizei>::max())) {
        error_ = "Mesh has too many indices";
        return false;
    }

    if (mesh.vertices.size() >
            std::numeric_limits<std::size_t>::max() / sizeof(Vertex) ||
        indexCount >
            std::numeric_limits<std::size_t>::max() / sizeof(GLuint)) {
        error_ = "Mesh GPU buffer size overflow";
        return false;
    }

    const std::size_t vertexBytes =
        mesh.vertices.size() * sizeof(Vertex);
    const std::size_t indexBytes =
        indexCount * sizeof(GLuint);

    if (vertexBytes >
            static_cast<std::size_t>(
                std::numeric_limits<GLsizeiptr>::max()) ||
        indexBytes >
            static_cast<std::size_t>(
                std::numeric_limits<GLsizeiptr>::max())) {
        error_ = "Mesh GPU buffer is too large";
        return false;
    }

    std::vector<Vertex> vertices;
    std::vector<GLuint> indices;

    vertices.reserve(mesh.vertices.size());
    indices.reserve(indexCount);

    for (const MeshVertex& input : mesh.vertices) {
        if (!finite(input.position) || !finite(input.normal) ||
            !finite(input.color) ||
            input.normal.length() < 1.0e-6f) {
            error_ = "Mesh contains non-finite or invalid vertex data";
            return false;
        }
        Vertex output{};

        output.position[0] = input.position.x;
        output.position[1] = input.position.y;
        output.position[2] = input.position.z;

        output.normal[0] = input.normal.x;
        output.normal[1] = input.normal.y;
        output.normal[2] = input.normal.z;

        output.color[0] = input.color.x;
        output.color[1] = input.color.y;
        output.color[2] = input.color.z;

        vertices.push_back(output);
    }

    for (const MeshTriangle& triangle : mesh.triangles) {
        if (triangle.a >= vertices.size() ||
            triangle.b >= vertices.size() ||
            triangle.c >= vertices.size()) {
            error_ = "Triangle index outside vertex array";
            return false;
        }

        indices.push_back(static_cast<GLuint>(triangle.a));
        indices.push_back(static_cast<GLuint>(triangle.b));
        indices.push_back(static_cast<GLuint>(triangle.c));
    }

    // Discard stale errors, but never wait indefinitely.
    if (!clearGlErrors()) {
        error_ = "OpenGL error state could not be cleared before mesh upload";
        return false;
    }

    GpuMesh temporary{};

    glGenVertexArrays(1, &temporary.vao);
    glGenBuffers(1, &temporary.vbo);
    glGenBuffers(1, &temporary.ebo);

    if (!temporary.vao || !temporary.vbo || !temporary.ebo) {
        if (temporary.ebo) glDeleteBuffers(1, &temporary.ebo);
        if (temporary.vbo) glDeleteBuffers(1, &temporary.vbo);
        if (temporary.vao) glDeleteVertexArrays(1, &temporary.vao);
        error_ = "GPU mesh resource allocation failed";
        return false;
    }

    glBindVertexArray(temporary.vao);

    glBindBuffer(GL_ARRAY_BUFFER, temporary.vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(vertexBytes),
                 vertices.data(), usage);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, temporary.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(indexBytes),
                 indices.data(), usage);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
        reinterpret_cast<void*>(offsetof(Vertex, position)));

    glEnableVertexAttribArray(1);
    glVertexAttribPointer(
        1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
        reinterpret_cast<void*>(offsetof(Vertex, normal)));

    glEnableVertexAttribArray(2);
    glVertexAttribPointer(
        2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
        reinterpret_cast<void*>(offsetof(Vertex, color)));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    if (!clearGlErrors()) {
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glDeleteBuffers(1, &temporary.ebo);
        glDeleteBuffers(1, &temporary.vbo);
        glDeleteVertexArrays(1, &temporary.vao);
        error_ = "OpenGL error during mesh upload";
        return false;
    }

    temporary.indexCount = static_cast<GLsizei>(indexCount);

    // Preserve the previous resource if the new upload failed.
    releaseMesh(destination);
    destination = temporary;

    error_.clear();
    return true;
}

void GLESRenderer::releaseMesh(GpuMesh& mesh) {
    if (mesh.ebo) glDeleteBuffers(1, &mesh.ebo);
    if (mesh.vbo) glDeleteBuffers(1, &mesh.vbo);
    if (mesh.vao) glDeleteVertexArrays(1, &mesh.vao);
    mesh = {};
}

void GLESRenderer::drawMesh(const GpuMesh& mesh,
                            const float* mvp) {
    if (!program_ || !mesh.valid() || !mvp) return;

    glUseProgram(program_);
    glUniformMatrix4fv(mvpLocation_, 1, GL_FALSE, mvp);
    const Mat4 identity4 = Mat4::identity();
    const Mat3 identity3 = Mat3::identity();
    glUniformMatrix4fv(modelLocation_, 1, GL_FALSE, identity4.v.data());
    glUniformMatrix3fv(normalMatrixLocation_, 1, GL_FALSE, identity3.v.data());
    glUniform3f(cameraPositionLocation_, 0.0f, 0.0f, 1.0f);

    glBindVertexArray(mesh.vao);
    glDrawElements(GL_TRIANGLES, mesh.indexCount,
                   GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

void GLESRenderer::drawMesh(const GpuMesh& mesh,
                            const float* mvp,
                            const Material& material) {
    const float color[3] = {
        material.baseColor.x,
        material.baseColor.y,
        material.baseColor.z
    };

    const float emission[3] = {
        material.emission.x,
        material.emission.y,
        material.emission.z
    };

    setMaterial(color, material.roughness,
                material.metallic, emission,
                material.emissionStrength);

    drawMesh(mesh, mvp);
}

void GLESRenderer::drawRenderItem(const GpuMesh& mesh,
                                  const RenderItem& item,
                                  const Mat4& viewProjection) {
    (void)drawRenderItem(mesh, item, viewProjection, Vec3{0, 0, 1});
}

bool GLESRenderer::drawRenderItem(const GpuMesh& mesh,
                                  const RenderItem& item,
                                  const Mat4& viewProjection,
                                  const Vec3& cameraPosition) {
    if (!program_ || !mesh.valid() || !finite(cameraPosition) ||
        !finite(viewProjection))
        return false;

    Mat3 normals{};
    if (!normalMatrix(item.worldTransform, normals))
        return false;

    const Mat4 mvp = viewProjection * item.worldTransform;
    if (!finite(mvp)) return false;

    const float color[3] = {
        item.materialData.baseColor.x,
        item.materialData.baseColor.y,
        item.materialData.baseColor.z
    };
    const float emission[3] = {
        item.materialData.emission.x,
        item.materialData.emission.y,
        item.materialData.emission.z
    };

    setMaterial(color, item.materialData.roughness,
                item.materialData.metallic, emission,
                item.materialData.emissionStrength);

    glUseProgram(program_);
    glUniformMatrix4fv(mvpLocation_, 1, GL_FALSE, mvp.v.data());
    glUniformMatrix4fv(modelLocation_, 1, GL_FALSE,
                       item.worldTransform.v.data());
    glUniformMatrix3fv(normalMatrixLocation_, 1, GL_FALSE,
                       normals.v.data());
    glUniform3f(cameraPositionLocation_,
                cameraPosition.x, cameraPosition.y, cameraPosition.z);

    glBindVertexArray(mesh.vao);
    glDrawElements(GL_TRIANGLES, mesh.indexCount,
                   GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
    return true;
}

SceneDrawStats GLESRenderer::drawScene(
    const SceneRenderFrame& frame,
    const std::unordered_map<MeshAssetId, GpuMesh>& gpuMeshes) {
    SceneDrawStats stats{};
    if (!program_ || !frame.valid()) return stats;

    stats.submitted = frame.queue().size();
    for (const RenderItem& item : frame.queue().items()) {
        auto found = gpuMeshes.find(item.meshAsset);
        if (found == gpuMeshes.end() || !found->second.valid()) {
            ++stats.skippedMissingGpuMesh;
            continue;
        }
        if (!drawRenderItem(found->second, item,
                           frame.viewProjection(),
                           frame.cameraPosition())) {
            ++stats.skippedInvalidNormalMatrix;
            continue;
        }
        ++stats.drawn;
    }
    return stats;
}

bool GLESRenderer::createCube() {
    // 24 vertices keep a separate normal for each face; 36 triangle indices.
    static const Vertex vertices[] = {
      {{-1,-1, 1},{0,0,1},{0.15f,0.65f,0.95f}}, {{1,-1,1},{0,0,1},{0.15f,0.65f,0.95f}}, {{1,1,1},{0,0,1},{0.15f,0.65f,0.95f}}, {{-1,1,1},{0,0,1},{0.15f,0.65f,0.95f}},
      {{1,-1,-1},{0,0,-1},{0.95f,0.35f,0.22f}}, {{-1,-1,-1},{0,0,-1},{0.95f,0.35f,0.22f}}, {{-1,1,-1},{0,0,-1},{0.95f,0.35f,0.22f}}, {{1,1,-1},{0,0,-1},{0.95f,0.35f,0.22f}},
      {{-1,-1,-1},{-1,0,0},{0.35f,0.85f,0.45f}}, {{-1,-1,1},{-1,0,0},{0.35f,0.85f,0.45f}}, {{-1,1,1},{-1,0,0},{0.35f,0.85f,0.45f}}, {{-1,1,-1},{-1,0,0},{0.35f,0.85f,0.45f}},
      {{1,-1,1},{1,0,0},{0.9f,0.75f,0.2f}}, {{1,-1,-1},{1,0,0},{0.9f,0.75f,0.2f}}, {{1,1,-1},{1,0,0},{0.9f,0.75f,0.2f}}, {{1,1,1},{1,0,0},{0.9f,0.75f,0.2f}},
      {{-1,1,1},{0,1,0},{0.65f,0.35f,0.9f}}, {{1,1,1},{0,1,0},{0.65f,0.35f,0.9f}}, {{1,1,-1},{0,1,0},{0.65f,0.35f,0.9f}}, {{-1,1,-1},{0,1,0},{0.65f,0.35f,0.9f}},
      {{-1,-1,-1},{0,-1,0},{0.15f,0.8f,0.8f}}, {{1,-1,-1},{0,-1,0},{0.15f,0.8f,0.8f}}, {{1,-1,1},{0,-1,0},{0.15f,0.8f,0.8f}}, {{-1,-1,1},{0,-1,0},{0.15f,0.8f,0.8f}}
    };
    static const GLushort indices[] = {
      0,1,2,0,2,3, 4,5,6,4,6,7, 8,9,10,8,10,11,
      12,13,14,12,14,15, 16,17,18,16,18,19, 20,21,22,20,22,23
    };
    if (!program_) {
        error_ = "Renderer is not initialized";
        return false;
    }

    if (!clearGlErrors()) {
        error_ = "OpenGL error state could not be cleared before cube creation";
        return false;
    }

    if (!vao_) glGenVertexArrays(1, &vao_);
    if (!vbo_) glGenBuffers(1, &vbo_);
    if (!ebo_) glGenBuffers(1, &ebo_);

    if (!vao_ || !vbo_ || !ebo_) {
        if (ebo_) glDeleteBuffers(1, &ebo_);
        if (vbo_) glDeleteBuffers(1, &vbo_);
        if (vao_) glDeleteVertexArrays(1, &vao_);
        ebo_ = vbo_ = vao_ = 0;
        indexCount_ = 0;
        error_ = "Cube GPU resource allocation failed";
        return false;
    }

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, position)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, normal)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, color)));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    if (!clearGlErrors()) {
        if (ebo_) glDeleteBuffers(1, &ebo_);
        if (vbo_) glDeleteBuffers(1, &vbo_);
        if (vao_) glDeleteVertexArrays(1, &vao_);
        ebo_ = vbo_ = vao_ = 0;
        indexCount_ = 0;
        error_ = "OpenGL error during cube creation";
        return false;
    }

    indexCount_ = 36;
    error_.clear();
    return true;
}

void GLESRenderer::drawCube(const float* mvp) {
    if (!program_ || !vao_ || !mvp) return;
    glUseProgram(program_);
    glUniformMatrix4fv(mvpLocation_, 1, GL_FALSE, mvp);
    const Mat4 identity4 = Mat4::identity();
    const Mat3 identity3 = Mat3::identity();
    glUniformMatrix4fv(modelLocation_, 1, GL_FALSE, identity4.v.data());
    glUniformMatrix3fv(normalMatrixLocation_, 1, GL_FALSE, identity3.v.data());
    glUniform3f(cameraPositionLocation_, 0.0f, 0.0f, 1.0f);
    glBindVertexArray(vao_);
    glDrawElements(GL_TRIANGLES, indexCount_, GL_UNSIGNED_SHORT, nullptr);
    glBindVertexArray(0);
}

void GLESRenderer::setMaterial(const float* baseColor, float roughness, float metallic, const float* emission, float emissionStrength) {
    if (!program_) return; glUseProgram(program_);
    if (baseColor) glUniform3fv(baseColorLocation_, 1, baseColor);
    glUniform1f(roughnessLocation_, roughness); glUniform1f(metallicLocation_, metallic);
    if (emission) glUniform3fv(emissionLocation_, 1, emission);
    glUniform1f(emissionStrengthLocation_, emissionStrength);
}
void GLESRenderer::setDirectionalLight(const float* direction, const float* color, float intensity, const float* ambient) {
    if (!program_) return; glUseProgram(program_);
    if (direction) glUniform3fv(lightDirectionLocation_, 1, direction);
    if (color) glUniform3fv(lightColorLocation_, 1, color);
    glUniform1f(lightIntensityLocation_, intensity);
    if (ambient) glUniform3fv(ambientLocation_, 1, ambient);
}

void GLESRenderer::setPainterlyStyle(float bandCount, float outlineStrength, float rimStrength,
                                     const float* fogColor, float fogDensity, float saturation, float contrast) {
    if (!program_) return;
    glUseProgram(program_);
    glUniform1f(bandCountLocation_, bandCount < 2.0f ? 2.0f : bandCount);
    glUniform1f(outlineStrengthLocation_, outlineStrength);
    glUniform1f(rimStrengthLocation_, rimStrength);
    if (fogColor) glUniform3fv(fogColorLocation_, 1, fogColor);
    glUniform1f(fogDensityLocation_, fogDensity);
    glUniform1f(saturationLocation_, saturation);
    glUniform1f(contrastLocation_, contrast);
}

void GLESRenderer::setVolumetricWeather(float density,float windX,float windZ,
                                           float timeSeconds,int steps) {
    if (!program_) return;
    density=std::clamp(density,0.0f,1.0f);
    windX=std::clamp(windX,-3.0f,3.0f);
    windZ=std::clamp(windZ,-3.0f,3.0f);
    timeSeconds=std::isfinite(timeSeconds)?std::clamp(timeSeconds,0.0f,100000.0f):0.0f;
    steps=std::clamp(steps,0,8);
    glUseProgram(program_);
    glUniform1f(volumetricDensityLocation_,density);
    glUniform2f(weatherWindLocation_,windX,windZ);
    glUniform1f(weatherTimeLocation_,timeSeconds);
    glUniform1i(volumetricStepsLocation_,steps);
}

void GLESRenderer::shutdown() {
    if (ebo_) glDeleteBuffers(1, &ebo_);
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    if (program_) glDeleteProgram(program_);
    ebo_ = vbo_ = vao_ = program_ = 0;
    indexCount_ = 0;
}
}
#endif
