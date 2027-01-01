#pragma once

#include "cinematic/animation.hpp"
#include "cinematic/facial_rig.hpp"
#include "cinematic/scene.hpp"

#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace cinematic {

// Owns independent animation state for every skinned scene entity. Clip storage
// uses stable map nodes because Animator retains non-owning clip pointers.
class AnimationSceneRuntime {
public:
    struct CharacterView {
        EntityId entity{};
        std::size_t boneCount{};
        std::size_t clipCount{};
        std::string activeClip;
        float timeSeconds{};
        bool playing{};
        bool blending{};
    };

    bool attach(EntityId entity, const Skeleton& skeleton, const Mesh& bindMesh);
    bool detach(EntityId entity);
    bool contains(EntityId entity) const;
    bool addClip(EntityId entity, const AnimationClip& clip);
    bool removeClip(EntityId entity, const std::string& name);
    bool play(EntityId entity, const std::string& clip, bool loop = true);
    bool blendTo(EntityId entity, const std::string& clip,
                 float durationSeconds, bool loop = true);
    bool seek(EntityId entity, float timeSeconds);
    void stop(EntityId entity);
    void stopAll();
    void update(float deltaSeconds);

    bool addFacialShape(EntityId entity, const std::string& shape);
    bool setFacialVertexDelta(EntityId entity, const std::string& shape,
                              std::uint32_t vertex, const Vec3& delta);
    bool bindFacialControl(EntityId entity, const std::string& control,
                           const std::string& shape, float scale = 1.0f,
                           float bias = 0.0f);
    bool setFacialControl(EntityId entity, const std::string& control, float value);
    bool addFacialKeyframe(EntityId entity, const std::string& control,
                           float timeSeconds, float value);
    bool evaluate(EntityId entity, Mesh& deformedMesh);
    bool inspect(EntityId entity, CharacterView& view) const;
    std::vector<EntityId> entities() const;

private:
    struct Character {
        Skeleton skeleton;
        Mesh bindMesh;
        FacialRig facialRig;
        Animator animator;
        std::map<std::string, AnimationClip> clips;
        std::string activeClip;
        std::vector<Transform> localPose;
    };

    std::unordered_map<EntityId, Character> characters_;
};

} // namespace cinematic
