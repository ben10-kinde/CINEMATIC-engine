#include "cinematic/animation_scene_runtime.hpp"

#include <cmath>
#include <utility>

namespace cinematic {

bool AnimationSceneRuntime::attach(EntityId entity, const Skeleton& skeleton,
                                   const Mesh& bindMesh) {
    if (!entity || !skeleton.valid() || skeleton.bones.empty() ||
        !bindMesh.valid() || characters_.find(entity) != characters_.end())
        return false;

    for (const auto& vertex : bindMesh.vertices) {
        if (vertex.skin.count > 4) return false;
        for (std::uint8_t i = 0; i < vertex.skin.count; ++i)
            if (vertex.skin.influences[i].bone >= skeleton.bones.size() ||
                !std::isfinite(vertex.skin.influences[i].weight) ||
                vertex.skin.influences[i].weight < 0.0f)
                return false;
    }

    Character character;
    character.skeleton = skeleton;
    character.bindMesh = bindMesh;
    character.localPose.reserve(skeleton.bones.size());
    for (const auto& bone : skeleton.bones)
        character.localPose.push_back(bone.bindLocal);
    if (!character.facialRig.initialize(bindMesh)) return false;
    characters_.emplace(entity, std::move(character));
    return true;
}

bool AnimationSceneRuntime::detach(EntityId entity) {
    return characters_.erase(entity) != 0;
}

bool AnimationSceneRuntime::contains(EntityId entity) const {
    return characters_.find(entity) != characters_.end();
}

bool AnimationSceneRuntime::addClip(EntityId entity, const AnimationClip& clip) {
    auto it = characters_.find(entity);
    if (it == characters_.end() || clip.name.empty() ||
        !std::isfinite(clip.duration) || clip.duration < 0.0f)
        return false;

    for (const auto& track : clip.tracks) {
        if (track.bone >= it->second.skeleton.bones.size() || track.keys.empty())
            return false;
        float previous = -1.0f;
        for (const auto& key : track.keys) {
            if (!std::isfinite(key.time) || key.time < 0.0f ||
                key.time < previous || key.time > clip.duration + 1e-5f)
                return false;
            previous = key.time;
        }
    }

    auto& character = it->second;
    const std::string name = clip.name;
    character.clips[name] = clip;
    // std::map assignment preserves the node address, so an Animator already
    // pointing at this clip continues safely with the updated authored data.
    return true;
}

bool AnimationSceneRuntime::removeClip(EntityId entity, const std::string& name) {
    auto it = characters_.find(entity);
    if (it == characters_.end()) return false;
    auto& character = it->second;
    auto clip = character.clips.find(name);
    if (clip == character.clips.end()) return false;
    if (character.activeClip == name) {
        character.animator.stop();
        character.activeClip.clear();
    }
    character.clips.erase(clip);
    return true;
}

bool AnimationSceneRuntime::play(EntityId entity, const std::string& name, bool loop) {
    auto it = characters_.find(entity);
    if (it == characters_.end()) return false;
    auto clip = it->second.clips.find(name);
    if (clip == it->second.clips.end() ||
        !it->second.animator.play(&clip->second, loop))
        return false;
    it->second.activeClip = name;
    return true;
}

bool AnimationSceneRuntime::blendTo(EntityId entity, const std::string& name,
                                    float durationSeconds, bool loop) {
    auto it = characters_.find(entity);
    if (it == characters_.end()) return false;
    auto clip = it->second.clips.find(name);
    if (clip == it->second.clips.end() ||
        !it->second.animator.blendTo(&clip->second, durationSeconds, loop))
        return false;
    it->second.activeClip = name;
    return true;
}

bool AnimationSceneRuntime::seek(EntityId entity, float timeSeconds) {
    auto it = characters_.find(entity);
    return it != characters_.end() && it->second.animator.seek(timeSeconds);
}

void AnimationSceneRuntime::stop(EntityId entity) {
    auto it = characters_.find(entity);
    if (it == characters_.end()) return;
    it->second.animator.stop();
    it->second.activeClip.clear();
}

void AnimationSceneRuntime::stopAll() {
    for (auto& entry : characters_) {
        entry.second.animator.stop();
        entry.second.activeClip.clear();
    }
}

void AnimationSceneRuntime::update(float deltaSeconds) {
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0f) return;
    for (auto& entry : characters_)
        entry.second.animator.update(deltaSeconds);
}

bool AnimationSceneRuntime::addFacialShape(EntityId entity, const std::string& shape) {
    auto it = characters_.find(entity);
    return it != characters_.end() && it->second.facialRig.addShape(shape);
}

bool AnimationSceneRuntime::setFacialVertexDelta(EntityId entity,
                                                  const std::string& shape,
                                                  std::uint32_t vertex,
                                                  const Vec3& delta) {
    auto it = characters_.find(entity);
    return it != characters_.end() &&
           it->second.facialRig.setVertexDelta(shape, vertex, delta);
}

bool AnimationSceneRuntime::bindFacialControl(EntityId entity,
                                               const std::string& control,
                                               const std::string& shape,
                                               float scale, float bias) {
    auto it = characters_.find(entity);
    return it != characters_.end() &&
           it->second.facialRig.bindControl(control, shape, scale, bias);
}

bool AnimationSceneRuntime::setFacialControl(EntityId entity,
                                              const std::string& control,
                                              float value) {
    auto it = characters_.find(entity);
    return it != characters_.end() &&
           it->second.facialRig.setControl(control, value);
}

bool AnimationSceneRuntime::addFacialKeyframe(EntityId entity,
                                               const std::string& control,
                                               float timeSeconds, float value) {
    auto it = characters_.find(entity);
    return it != characters_.end() &&
           it->second.facialRig.addControlKeyframe(control, timeSeconds, value);
}

bool AnimationSceneRuntime::evaluate(EntityId entity, Mesh& output) {
    auto it = characters_.find(entity);
    if (it == characters_.end()) return false;
    auto& character = it->second;

    if (character.animator.playing() || character.animator.blending()) {
        if (!character.animator.pose(character.skeleton, character.localPose))
            return false;
        if (character.facialRig.hasKeyframes() &&
            !character.facialRig.evaluateControlsAtTime(character.animator.time()))
            return false;
    }

    Mesh facialMesh;
    if (!character.facialRig.evaluate(facialMesh)) return false;
    return deformMeshCPU(facialMesh, character.skeleton,
                         character.localPose, output);
}

bool AnimationSceneRuntime::inspect(EntityId entity, CharacterView& view) const {
    auto it = characters_.find(entity);
    if (it == characters_.end()) return false;
    const auto& character = it->second;
    view.entity = entity;
    view.boneCount = character.skeleton.bones.size();
    view.clipCount = character.clips.size();
    view.activeClip = character.activeClip;
    view.timeSeconds = character.animator.time();
    view.playing = character.animator.playing();
    view.blending = character.animator.blending();
    return true;
}

std::vector<EntityId> AnimationSceneRuntime::entities() const {
    std::vector<EntityId> result;
    result.reserve(characters_.size());
    for (const auto& entry : characters_) result.push_back(entry.first);
    return result;
}

} // namespace cinematic
