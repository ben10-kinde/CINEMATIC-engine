#include "gles_renderer.hpp"
#if defined(__ANDROID__)
#include <cstddef>

namespace cinematic {
namespace {
constexpr const char* kVertexShader = R"GLSL(#version 300 es
precision highp float;
layout(location=0) in vec3 aPosition;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec3 aColor;
uniform mat4 uMVP;
out vec3 vColor;
out vec3 vNormal;
void main() {
    gl_Position = uMVP * vec4(aPosition, 1.0);
    vColor = aColor;
    vNormal = aNormal;
}
)GLSL";
constexpr const char* kFragmentShader = R"GLSL(#version 300 es
precision highp float;
in vec3 vColor;
in vec3 vNormal;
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
    vec3 viewDir = normalize(vec3(0.0, 0.0, 1.0));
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
    if (mvpLocation_ >= 0) {
        glUseProgram(program_);
        glUniform1f(bandCountLocation_, 4.0f);
        glUniform1f(outlineStrengthLocation_, 0.0f);
        glUniform1f(rimStrengthLocation_, 0.12f);
        glUniform3f(fogColorLocation_, 0.035f, 0.045f, 0.065f);
        glUniform1f(fogDensityLocation_, 0.0f);
        glUniform1f(saturationLocation_, 1.0f);
        glUniform1f(contrastLocation_, 1.0f);
    }
    return mvpLocation_ >= 0;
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
    if (!program_) { error_ = "Renderer is not initialized"; return false; }
    if (!vao_) glGenVertexArrays(1, &vao_);
    if (!vbo_) glGenBuffers(1, &vbo_);
    if (!ebo_) glGenBuffers(1, &ebo_);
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
    indexCount_ = 36;
    return glGetError() == GL_NO_ERROR;
}

void GLESRenderer::drawCube(const float* mvp) {
    if (!program_ || !vao_ || !mvp) return;
    glUseProgram(program_);
    glUniformMatrix4fv(mvpLocation_, 1, GL_FALSE, mvp);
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
