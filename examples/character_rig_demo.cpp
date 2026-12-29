#include "cinematic/mesh.hpp"
#include "cinematic/project.hpp"
#include "cinematic/advanced_simulation.hpp"
#include <filesystem>
#include <cassert>
#include <cmath>
#include <iostream>
using namespace cinematic;
int main() {
    Mesh character=makeStylizedHumanoid();
    Skeleton rig=makeStylizedHumanoidSkeleton();
    assert(character.valid() && rig.valid() && rig.bones.size()==11);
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
    assert(buildSkeletonLines(rig,lines) && lines.size()==10);

    const auto ik = simulation::TwoBoneIK::solve(
        simulation::Vec3{0, 0, 0}, simulation::Vec3{0.16f, 0.08f, 0},
        0.12f, 0.12f);
    assert(ik.reachable);
    assert(std::fabs(simulation::length(ik.joint - ik.root) - 0.12f) < 1e-3f);
    assert(std::fabs(simulation::length(ik.end - ik.joint) - 0.12f) < 1e-3f);

    AnimationClip clip;
    clip.name = "Rig Keyframe Regression";
    Transform startPose;
    Transform endPose;
    endPose.position.x = 1.0f;
    assert(clip.addKey(0, 0.0f, startPose, rig.bones.size()));
    assert(clip.addKey(0, 1.0f, endPose, rig.bones.size()));
    Transform interpolated;
    assert(clip.sample(0, 0.5f, interpolated));
    assert(std::fabs(interpolated.position.x - 0.5f) < 1e-4f);

    const std::string path = "character_rig_roundtrip_test";
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
    Project project;
    project.name = "Rig persistence regression";
    const auto meshId = project.meshes.create(character);
    assert(meshId != 0);
    const auto entity = project.scene.createNode("Rigged Hero", 0, NodeKind::Mesh);
    assert(entity != 0 && project.scene.setMeshAsset(entity, meshId));
    project.skeletons.push_back(rig);
    project.animations.push_back(clip);
    AnimationClip idleClip;
    idleClip.name = "Idle";
    assert(idleClip.addKey(1, 0.0f, startPose, rig.bones.size()));
    project.animations.push_back(idleClip);
    assert(project.save(path));

    Project loaded;
    assert(loaded.load(path));
    assert(loaded.skeletons.size() == 1);
    assert(loaded.animations.size() == 2);
    Transform loadedSample;
    assert(loaded.animations.front().sample(0, 0.5f, loadedSample));
    assert(std::fabs(loadedSample.position.x - 0.5f) < 1e-4f);
    assert(loaded.meshes.size() == 1);
    const auto* loadedMesh = loaded.meshes.find(meshId);
    assert(loadedMesh && loadedMesh->vertices.size() == character.vertices.size());
    for (const auto& vertex : loadedMesh->vertices)
        assert(vertex.skin.count > 0 && vertex.skin.count <= 4);
    std::filesystem::remove_all(path, ec);

    std::cout<<"Character rig OK: 11-bone binding, normalized weights, CPU deformation and project persistence passed.\\n";
}
