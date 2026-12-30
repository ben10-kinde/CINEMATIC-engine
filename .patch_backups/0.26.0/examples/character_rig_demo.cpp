#include "cinematic/mesh.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace cinematic;
int main() {
    Mesh character=makeStylizedHumanoid();
    Skeleton rig=makeStylizedHumanoidSkeleton();
    assert(character.valid() && rig.valid() && rig.bones.size()==9);
    assert(bindMeshToSkeleton(character,rig));
    for(const auto& v:character.vertices) {
        assert(v.skin.count>0 && v.skin.count<=4);
        float sum=0;
        for(unsigned i=0;i<v.skin.count;++i) sum+=v.skin.influences[i].weight;
        assert(std::fabs(sum-1.0f)<1e-4f);
    }
    std::vector<Transform> pose;
    for(const auto& b:rig.bones) pose.push_back(b.bindLocal);
    pose[2].rotationEuler.z=0.35f; // rotate head relative to spine
    Mesh posed;
    assert(deformMeshCPU(character,rig,pose,posed));
    assert(posed.valid() && posed.vertices.size()==character.vertices.size());
    bool changed=false;
    for(std::size_t i=0;i<posed.vertices.size();++i)
        if((posed.vertices[i].position-character.vertices[i].position).length()>1e-4f) changed=true;
    assert(changed);
    std::vector<BoneLine> lines;
    assert(buildSkeletonLines(rig,lines) && lines.size()==8);
    std::cout<<"Character rig OK: procedural 9-bone humanoid, normalized vertex weights, bind matrices and CPU pose deformation passed.\\n";
}
