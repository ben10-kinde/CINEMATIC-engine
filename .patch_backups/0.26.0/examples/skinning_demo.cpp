#include "cinematic/skinning.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace cinematic;
int main(){
 Skeleton rig; Transform root; assert(rig.addBone("Root",-1,root));
 Transform arm; arm.position={0,1,0}; assert(rig.addBone("Arm",0,arm));
 std::vector<Mat4> invBind; assert(buildInverseBindMatrices(rig,invBind));
 std::vector<Transform> pose{root,arm}; pose[1].position={1,1,0};
 std::vector<Mat4> skin; assert(buildSkinMatrices(rig,pose,invBind,skin));
 VertexSkin weights; weights.count=1; weights.influences[0]={1,1.0f};
 Vec3 result; assert(skinVertexCPU({0,1,0},weights,skin,result));
 assert(std::fabs(result.x-1.0f)<1e-5f && std::fabs(result.y-1.0f)<1e-5f);
 std::vector<Vec3> meshOut; assert(skinMeshCPU({{0,1,0},{0,2,0}},{weights,weights},skin,meshOut));
 assert(meshOut.size()==2 && std::fabs(meshOut[1].x-1.0f)<1e-5f);
 std::cout<<"Skinning OK: global bone matrices, inverse binds and CPU vertex deformation passed.\n";
}
