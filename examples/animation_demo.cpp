#include "cinematic/animation.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace cinematic;
int main() {
    Skeleton rig;
    Transform root; root.position={0,0,0};
    assert(rig.addBone("Root",-1,root));
    Transform arm; arm.position={0,1,0};
    assert(rig.addBone("Arm",0,arm));
    assert(rig.valid());
    VertexSkin skin; skin.count=2;
    skin.influences[0]={0,2.0f}; skin.influences[1]={1,2.0f};
    assert(normalizeSkinWeights(skin,rig.bones.size()));
    assert(std::fabs(skin.influences[0].weight-0.5f)<1e-6f);

    AnimationClip wave; wave.name="Wave";
    Transform raised=arm, lowered=arm;
    raised.rotationEuler.z=1.0f;
    lowered.rotationEuler.z=-1.0f;
    assert(wave.addKey(1,0.0f,lowered,rig.bones.size()));
    assert(wave.addKey(1,1.0f,raised,rig.bones.size()));
    AnimationClip idle; idle.name="Idle";
    Transform neutral=arm;
    assert(idle.addKey(1,0.0f,neutral,rig.bones.size()));
    assert(idle.addKey(1,1.0f,neutral,rig.bones.size()));

    assert(wave.valid() && idle.valid());

    // Clips are public data structures, so validate ordering and uniqueness
    // before accepting them into the runtime.
    AnimationClip malformed;
    malformed.name = "Malformed";
    malformed.duration = 1.0f;
    malformed.tracks.push_back(BoneTrack{1, {
        BoneKeyframe{0.0f, arm},
        BoneKeyframe{0.0f, arm}
    }});
    assert(!malformed.valid());
    Animator rejectsMalformed;
    assert(!rejectsMalformed.play(&malformed, true));
    assert(!rejectsMalformed.blendTo(&malformed, 0.5f, true));

    AnimationClip duplicateBone;
    duplicateBone.duration = 1.0f;
    duplicateBone.tracks.push_back(BoneTrack{1, {BoneKeyframe{0.0f, arm}}});
    duplicateBone.tracks.push_back(BoneTrack{1, {BoneKeyframe{1.0f, arm}}});
    assert(!duplicateBone.valid());

    Animator animator;
    assert(animator.play(&wave,true));
    animator.update(0.25f);
    std::vector<Transform> pose;
    assert(animator.pose(rig,pose));
    assert(pose.size()==2 && std::fabs(pose[1].rotationEuler.z)<1e-5f);
    assert(animator.blendTo(&idle,1.0f,true));
    assert(animator.blending() && std::fabs(animator.blendWeight())<1e-5f);
    animator.update(0.5f);
    assert(animator.pose(rig,pose));
    assert(std::fabs(pose[1].rotationEuler.z-0.25f)<1e-5f);
    assert(std::fabs(animator.blendWeight()-0.5f)<1e-5f);
    animator.update(0.5f);
    assert(!animator.blending() && std::fabs(animator.blendWeight()-1.0f)<1e-5f);
    assert(animator.pose(rig,pose));
    assert(std::fabs(pose[1].rotationEuler.z)<1e-5f);

    AnimationClip turn; turn.name="Shortest Arc Turn";
    Transform turnA=arm, turnB=arm;
    turnA.rotationEuler.z=3.0f;
    turnB.rotationEuler.z=-3.0f;
    assert(turn.addKey(1,0.0f,turnA,rig.bones.size()));
    assert(turn.addKey(1,1.0f,turnB,rig.bones.size()));
    Transform midpoint;
    assert(turn.sample(1,0.5f,midpoint));
    assert(std::fabs(std::fabs(midpoint.rotationEuler.z)-3.14159265f)<0.01f);

    assert(!animator.blendTo(&idle,-1.0f,true));
    animator.stop();
    assert(!animator.playing());
    std::cout << "Animation foundation OK: skeleton, normalized skin weights, interpolation, looping and cross-fade blending passed.\\n";
}
