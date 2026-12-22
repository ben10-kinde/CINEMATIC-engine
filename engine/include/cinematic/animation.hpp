#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "cinematic/transform.hpp"

namespace cinematic {
using BoneId = std::uint16_t;
struct Bone {
    std::string name;
    std::int16_t parent{-1}; // -1 is the skeleton root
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
    bool sample(BoneId bone, float time, Transform& out) const;
};
class Animator {
public:
    bool play(const AnimationClip* clip, bool loop=true);
    void stop();
    void update(float deltaSeconds);
    bool pose(const Skeleton& skeleton, std::vector<Transform>& localPose) const;
    float time() const { return time_; }
    bool playing() const { return clip_ != nullptr; }
private:
    const AnimationClip* clip_{}; // clip must outlive the animator
    float time_{};
    bool loop_{true};
};
}
