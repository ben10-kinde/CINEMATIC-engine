#pragma once
#include <array>
#include <cmath>

namespace cinematic {
struct Vec3 {
    float x{}, y{}, z{};
    constexpr Vec3 operator+(const Vec3& b) const { return {x+b.x,y+b.y,z+b.z}; }
    constexpr Vec3 operator-(const Vec3& b) const { return {x-b.x,y-b.y,z-b.z}; }
    constexpr Vec3 operator*(float s) const { return {x*s,y*s,z*s}; }
    float length() const { return std::sqrt(x*x+y*y+z*z); }
    Vec3 normalized() const { const float l=length(); return l>1e-7f ? *this*(1.0f/l) : Vec3{}; }
};

struct Mat4 {
    // Column-major, matching OpenGL conventions.
    std::array<float,16> v{};
    static Mat4 identity() {
        Mat4 m{}; m.v[0]=m.v[5]=m.v[10]=m.v[15]=1.0f; return m;
    }
    static Mat4 translation(const Vec3& p) {
        Mat4 m=identity(); m.v[12]=p.x; m.v[13]=p.y; m.v[14]=p.z; return m;
    }
    static Mat4 scale(const Vec3& s) {
        Mat4 m=identity(); m.v[0]=s.x; m.v[5]=s.y; m.v[10]=s.z; return m;
    }
    Mat4 operator*(const Mat4& b) const {
        Mat4 out{};
        for(int c=0;c<4;++c) for(int r=0;r<4;++r)
            for(int k=0;k<4;++k) out.v[c*4+r] += v[k*4+r]*b.v[c*4+k];
        return out;
    }
};
inline Vec3 transformPoint(const Mat4& m, const Vec3& p) {
    const float x=m.v[0]*p.x+m.v[4]*p.y+m.v[8]*p.z+m.v[12];
    const float y=m.v[1]*p.x+m.v[5]*p.y+m.v[9]*p.z+m.v[13];
    const float z=m.v[2]*p.x+m.v[6]*p.y+m.v[10]*p.z+m.v[14];
    const float w=m.v[3]*p.x+m.v[7]*p.y+m.v[11]*p.z+m.v[15];
    return std::fabs(w)>1e-8f ? Vec3{x/w,y/w,z/w} : Vec3{x,y,z};
}
inline bool inverse(const Mat4& input, Mat4& output) {
    float a[4][8]{};
    for(int r=0;r<4;++r) { for(int c=0;c<4;++c) a[r][c]=input.v[c*4+r]; a[r][r+4]=1.0f; }
    for(int c=0;c<4;++c) {
        int pivot=c; for(int r=c+1;r<4;++r) if(std::fabs(a[r][c])>std::fabs(a[pivot][c])) pivot=r;
        if(std::fabs(a[pivot][c])<1e-9f) return false;
        if(pivot!=c) for(int k=0;k<8;++k) std::swap(a[pivot][k],a[c][k]);
        const float d=a[c][c]; for(int k=0;k<8;++k) a[c][k]/=d;
        for(int r=0;r<4;++r) if(r!=c) { const float q=a[r][c]; for(int k=0;k<8;++k) a[r][k]-=q*a[c][k]; }
    }
    for(int r=0;r<4;++r) for(int c=0;c<4;++c) output.v[c*4+r]=a[r][c+4];
    return true;
}
}
