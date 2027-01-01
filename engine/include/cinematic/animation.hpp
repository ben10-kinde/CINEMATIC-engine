#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "cinematic/transform.hpp"

namespace cinematic {
using BoneId = std::uint16_t;
struct Bone {
    std::string name;
    std::int16_t parent{-1};
    Transform bindLocal{};
};
struct Skeleton {
    std::vector<Bone> bones;
    bool addBone(std::string name, std::int16_t parent=-1, const Transform& bindLocal={});
    bool valid() const;
};
struct SkinInfluence {
    std::uint16_t bone{};
    float weight{};
};
struct VertexSkin {
    SkinInfluence influences[4]{};
    std::uint8_t count{};
};
bool normalizeSkinWeights(VertexSkin& skin, std::size_t boneCount);
struct BoneKeyframe {
    float time{};
    Transform local{};
};
struct BoneTrack {
    BoneId bone{};
    std::vector<BoneKeyframe> keys;
};
struct AnimationClip {
    std::string name;
    float duration{};
    std::vector<BoneTrack> tracks;
    bool addKey(BoneId bone, float time, const Transform& local, std::size_t boneCount);
    // Validate public clip data before it is accepted by an Animator.
    bool valid() const;
    bool sample(BoneId bone, float time, Transform& out) const;
};
class Animator {
public:
    bool play(const AnimationClip* clip, bool loop=true);
    // Cross-fade from the currently playing clip into target over duration seconds.
    bool blendTo(const AnimationClip* target, float duration, bool loop=true);
    void stop();
    void update(float deltaSeconds);
    bool seek(float time);
    bool pose(const Skeleton& skeleton, std::vector<Transform>& localPose) const;
    float time() const { return time_; }
    float blendWeight() const;
    bool blending() const { return previousClip_ != nullptr; }
    bool playing() const { return clip_ != nullptr; }
private:
    static float advanceTime(float time, float deltaSeconds,
                             const AnimationClip* clip, bool loop);
    const AnimationClip* clip_{};
    const AnimationClip* previousClip_{};
    float time_{};
    float previousTime_{};
    float blendDuration_{};
    float blendElapsed_{};
    bool loop_{true};
    bool previousLoop_{true};
    bool targetFinished_{false};
};
}
