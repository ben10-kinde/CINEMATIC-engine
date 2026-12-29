#include "cinematic/viewport_controller.hpp"
#include <algorithm>
#include <cmath>
namespace cinematic {
Vec3 ViewportController::cross(const Vec3&a,const Vec3&b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
float ViewportController::dot(const Vec3&a,const Vec3&b){return a.x*b.x+a.y*b.y+a.z*b.z;}
void ViewportController::orbit(float dx,float dy,float sensitivity){yaw-=dx*sensitivity;pitch=std::clamp(pitch+dy*sensitivity,-1.45f,1.45f);}
void ViewportController::zoom(float factor){if(factor>0.0f)distance=std::clamp(distance/factor,minDistance,maxDistance);}
bool ViewportController::frame(const Vec3& focus, float radius) {
    if (!std::isfinite(focus.x) || !std::isfinite(focus.y) ||
        !std::isfinite(focus.z) || !std::isfinite(radius) || radius <= 0.0f)
        return false;
    target = focus;
    distance = std::clamp(radius * 3.0f, minDistance, maxDistance);
    return true;
}
bool ViewportController::setPreset(ViewPreset preset) {
    switch (preset) {
        case ViewPreset::Front: yaw = 0.0f; pitch = 0.0f; break;
        case ViewPreset::Back: yaw = 3.14159265f; pitch = 0.0f; break;
        case ViewPreset::Left: yaw = -1.57079633f; pitch = 0.0f; break;
        case ViewPreset::Right: yaw = 1.57079633f; pitch = 0.0f; break;
        case ViewPreset::Top: yaw = 0.0f; pitch = 1.35f; break;
        case ViewPreset::Bottom: yaw = 0.0f; pitch = -1.35f; break;
        default: return false;
    }
    return true;
}
Mat4 ViewportController::lookAt(const Vec3&eye,const Vec3&center,const Vec3&up){
 const Vec3 f=(center-eye).normalized(),s=cross(f,up).normalized(),u=cross(s,f); Mat4 m=Mat4::identity();
 m.v[0]=s.x;m.v[1]=u.x;m.v[2]=-f.x;m.v[4]=s.y;m.v[5]=u.y;m.v[6]=-f.y;m.v[8]=s.z;m.v[9]=u.z;m.v[10]=-f.z;
 m.v[12]=-dot(s,eye);m.v[13]=-dot(u,eye);m.v[14]=dot(f,eye);return m;
}
Mat4 ViewportController::viewMatrix()const{const float cp=std::cos(pitch);Vec3 o{distance*cp*std::sin(yaw),distance*std::sin(pitch),distance*cp*std::cos(yaw)};return lookAt(target+o,target,{0,1,0});}
Mat4 ViewportController::viewProjection(const Camera&c,float aspect)const{return c.projection(aspect)*viewMatrix();}
}
