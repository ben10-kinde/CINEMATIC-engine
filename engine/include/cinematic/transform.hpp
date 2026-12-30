#pragma once
#include "cinematic/math.hpp"
namespace cinematic {
struct Transform {
    Vec3 position{};
    Vec3 rotationEuler{}; // radians; quaternion support comes in the next math milestone
    Vec3 scale{1,1,1};
    Mat4 matrix() const {
        const float cx=std::cos(rotationEuler.x), sx=std::sin(rotationEuler.x);
        const float cy=std::cos(rotationEuler.y), sy=std::sin(rotationEuler.y);
        const float cz=std::cos(rotationEuler.z), sz=std::sin(rotationEuler.z);
        Mat4 rx=Mat4::identity(), ry=Mat4::identity(), rz=Mat4::identity();
        rx.v[5]=cx; rx.v[6]=sx; rx.v[9]=-sx; rx.v[10]=cx;
        ry.v[0]=cy; ry.v[2]=-sy; ry.v[8]=sy; ry.v[10]=cy;
        rz.v[0]=cz; rz.v[1]=sz; rz.v[4]=-sz; rz.v[5]=cz;
        return Mat4::translation(position) * rz * ry * rx * Mat4::scale(scale);
    }
};
}
