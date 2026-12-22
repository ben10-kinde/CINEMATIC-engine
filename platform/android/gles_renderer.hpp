#pragma once
#if defined(__ANDROID__)
#include <GLES3/gl3.h>
#include <cstdint>
#include <string>

namespace cinematic {

struct Vertex {
    float position[3];
    float normal[3];
    float color[3];
};

class GLESRenderer {
public:
    GLESRenderer() = default;
    ~GLESRenderer();
    GLESRenderer(const GLESRenderer&) = delete;
    GLESRenderer& operator=(const GLESRenderer&) = delete;

    bool initialize(int width, int height);
    void resize(int width, int height);
    void beginFrame(float r=0.035f, float g=0.045f, float b=0.065f, float a=1.0f);
    bool createCube();
    void drawCube(const float* mvp);
    void setMaterial(const float* baseColor, float roughness, float metallic, const float* emission, float emissionStrength);
    void setDirectionalLight(const float* direction, const float* color, float intensity, const float* ambient);
    // Painterly controls: band count, outline strength, rim strength, fog density, saturation and contrast.
    void setPainterlyStyle(float bandCount, float outlineStrength, float rimStrength,
                           const float* fogColor, float fogDensity, float saturation, float contrast);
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
    GLint baseColorLocation_ = -1, roughnessLocation_ = -1, metallicLocation_ = -1;
    GLint emissionLocation_ = -1, emissionStrengthLocation_ = -1;
    GLint lightDirectionLocation_ = -1, lightColorLocation_ = -1, lightIntensityLocation_ = -1, ambientLocation_ = -1;
    GLint bandCountLocation_ = -1, outlineStrengthLocation_ = -1, rimStrengthLocation_ = -1;
    GLint fogColorLocation_ = -1, fogDensityLocation_ = -1, saturationLocation_ = -1, contrastLocation_ = -1;
    std::string error_;
};

}
#endif
