#include <jni.h>
#include <cmath>
#include "gles_renderer.hpp"
#include "cinematic/viewport_controller.hpp"

static cinematic::GLESRenderer renderer;
static cinematic::Camera camera;
static cinematic::ViewportController orbitCamera;
static int viewWidth=1, viewHeight=1;
static bool ready=false;
static float angle=0.0f;

static cinematic::Mat4 multiply(const cinematic::Mat4& a, const cinematic::Mat4& b) {
    cinematic::Mat4 r{};
    for(int c=0;c<4;++c) for(int row=0;row<4;++row)
        for(int k=0;k<4;++k) r.v[c*4+row] += a.v[k*4+row]*b.v[c*4+k];
    return r;
}
static cinematic::Mat4 modelMatrix(float a) {
    cinematic::Mat4 m=cinematic::Mat4::identity();
    const float c=std::cos(a), s=std::sin(a);
    m.v[0]=c; m.v[2]=-s; m.v[8]=s; m.v[10]=c;
    return m;
}
extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_init(JNIEnv*, jclass) {
    ready=false;

    if (renderer.initialize(viewWidth, viewHeight) && renderer.createCube()) {
        const float baseColor[3] = {1.0f, 1.0f, 1.0f};
        const float emission[3] = {0.0f, 0.0f, 0.0f};

        const float lightDirection[3] = {-0.4f, -0.8f, -0.5f};
        const float lightColor[3] = {1.0f, 0.92f, 0.80f};
        const float ambient[3] = {0.22f, 0.24f, 0.30f};

        const float fogColor[3] = {0.035f, 0.045f, 0.065f};

        renderer.setMaterial(
            baseColor, 0.55f, 0.05f, emission, 0.0f
        );

        renderer.setDirectionalLight(
            lightDirection, lightColor, 1.2f, ambient
        );

        renderer.setPainterlyStyle(
            5.0f,   // Shading bands
            0.35f,  // Outline strength
            0.18f,  // Rim lighting
            fogColor,
            0.015f, // Fog density
            1.08f,  // Saturation
            1.10f   // Contrast
        );

        ready=true;
    }
}
extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_resize(JNIEnv*, jclass, jint w, jint h) {
    viewWidth=w>0?w:1; viewHeight=h>0?h:1;
    if(ready) renderer.resize(viewWidth,viewHeight);
}
extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_render(JNIEnv*, jclass) {
    if(!ready) return;
    renderer.beginFrame();
    angle += 0.012f;
    auto vp=orbitCamera.viewProjection(camera, float(viewWidth)/float(viewHeight));
    auto mvp=multiply(vp,modelMatrix(angle));
    renderer.drawCube(mvp.v);
}
extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_orbit(JNIEnv*, jclass, jfloat dx, jfloat dy) {
    orbitCamera.orbit(dx,dy,0.006f);
}
extern "C" JNIEXPORT void JNICALL
Java_com_cinematic_engine_NativeBridge_zoom(JNIEnv*, jclass, jfloat factor) {
    orbitCamera.zoom(factor);
}
