#include "cinematic/animation.hpp"
#include <algorithm>
#include <cmath>

namespace cinematic {
bool Skeleton::addBone(std::string name, std::int16_t parent, const Transform& bindLocal) {
    if (name.empty() || bones.size() >= 32768 || parent < -1 || (parent >= 0 && static_cast<std::size_t>(parent) >= bones.size())) return false;
    bones.push_back(Bone{std::move(name), parent, bindLocal});
    return true;
}
bool Skeleton::valid() const {
    for (std::size_t i=0;i<bones.size();++i) {
        if (bones[i].name.empty() || bones[i].parent < -1 || (bones[i].parent >= 0 && static_cast<std::size_t>(bones[i].parent) >= i)) return false;
    }
    return true;
}
bool normalizeSkinWeights(VertexSkin& skin, std::size_t boneCount) {
    if (skin.count > 4) return false;
    float total=0.0f;
    for (std::uint8_t i=0;i<skin.count;++i) {
        if (skin.influences[i].bone >= boneCount || !std::isfinite(skin.influences[i].weight) || skin.influences[i].weight < 0.0f) return false;
        total += skin.influences[i].weight;
    }
    if (skin.count && total <= 1e-8f) return false;
    if (total > 0.0f) for (std::uint8_t i=0;i<skin.count;++i) skin.influences[i].weight /= total;
    return true;
}
bool AnimationClip::addKey(BoneId bone, float time, const Transform& local, std::size_t boneCount) {
    const auto finiteVec3 = [](const Vec3& v) {
        return std::isfinite(v.x) &&
               std::isfinite(v.y) &&
               std::isfinite(v.z);
    };

    if (bone >= boneCount ||
        !std::isfinite(time) ||
        time < 0.0f ||
        !finiteVec3(local.position) ||
        !finiteVec3(local.rotationEuler) ||
        !finiteVec3(local.scale))
        return false;

    auto it = std::find_if(
        tracks.begin(), tracks.end(),
        [&](const BoneTrack& t) { return t.bone == bone; }
    );

    if (it == tracks.end()) {
        tracks.push_back(BoneTrack{bone, {}});
        it = tracks.end() - 1;
    }

    auto key = std::lower_bound(
        it->keys.begin(), it->keys.end(), time,
        [](const BoneKeyframe& k, float t) { return k.time < t; }
    );

    if (key != it->keys.end() && std::fabs(key->time - time) < 1e-6f)
        key->local = local;
    else
        it->keys.insert(key, BoneKeyframe{time, local});

    duration = std::max(duration, time);
    return true;
}
bool AnimationClip::sample(BoneId bone, float time, Transform& out) const {
    auto it=std::find_if(tracks.begin(),tracks.end(),[&](const BoneTrack& t){return t.bone==bone;});
    if (it==tracks.end() || it->keys.empty()) return false;
    const auto& keys=it->keys;
    if (time<=keys.front().time) { out=keys.front().local; return true; }
    if (time>=keys.back().time) { out=keys.back().local; return true; }
    auto upper=std::upper_bound(keys.begin(),keys.end(),time,[](float t,const BoneKeyframe& k){return t<k.time;});
    const auto& b=*upper; const auto& a=*(upper-1);
    const float span=b.time-a.time; const float t=span>1e-8f?(time-a.time)/span:0.0f;
    out.position=a.local.position+(b.local.position-a.local.position)*t;
    out.rotationEuler=a.local.rotationEuler+(b.local.rotationEuler-a.local.rotationEuler)*t;
    out.scale=a.local.scale+(b.local.scale-a.local.scale)*t;
    return true;
}
bool Animator::play(const AnimationClip* clip, bool loop) {
    if (!clip || clip->duration<0.0f) return false;
    clip_=clip; loop_=loop; time_=0.0f; return true;
}
void Animator::stop() { clip_=nullptr; time_=0.0f; }
void Animator::update(float deltaSeconds) {
    if (!clip_ || !std::isfinite(deltaSeconds) || deltaSeconds<0.0f) return;
    time_ += deltaSeconds;
    if (clip_->duration<=0.0f) { if (!loop_) clip_=nullptr; time_=0.0f; return; }
    if (loop_) time_=std::fmod(time_,clip_->duration);
    else if (time_>=clip_->duration) { time_=clip_->duration; clip_=nullptr; }
}
bool Animator::pose(const Skeleton& skeleton, std::vector<Transform>& localPose) const {
    if (!skeleton.valid()) return false;
    localPose.clear(); localPose.reserve(skeleton.bones.size());
    for (std::size_t i=0;i<skeleton.bones.size();++i) {
        Transform t=skeleton.bones[i].bindLocal;
        if (clip_) clip_->sample(static_cast<BoneId>(i),time_,t);
        localPose.push_back(t);
    }
    return true;
}
}
