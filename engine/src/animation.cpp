#include "cinematic/animation.hpp"
#include <algorithm>
#include <cmath>
#include <utility>

namespace cinematic {
namespace {
float interpolateAngle(float from, float to, float weight) {
    constexpr float twoPi = 6.28318530717958647692f;
    return from + std::remainder(to - from, twoPi) * weight;
}
}
bool Skeleton::addBone(std::string name, std::int16_t parent, const Transform& bindLocal) {
    if (name.empty() || bones.size() >= 32768 || parent < -1 ||
        (parent >= 0 && static_cast<std::size_t>(parent) >= bones.size())) return false;
    bones.push_back(Bone{std::move(name), parent, bindLocal});
    return true;
}
bool Skeleton::valid() const {
    for (std::size_t i=0;i<bones.size();++i) {
        if (bones[i].name.empty() || bones[i].parent < -1 ||
            (bones[i].parent >= 0 && static_cast<std::size_t>(bones[i].parent) >= i)) return false;
    }
    return true;
}
bool normalizeSkinWeights(VertexSkin& skin, std::size_t boneCount) {
    if (skin.count > 4) return false;
    float total=0.0f;
    for (std::uint8_t i=0;i<skin.count;++i) {
        if (skin.influences[i].bone >= boneCount ||
            !std::isfinite(skin.influences[i].weight) ||
            skin.influences[i].weight < 0.0f) return false;
        total += skin.influences[i].weight;
    }
    if (skin.count && (!std::isfinite(total) || total <= 1e-8f)) return false;
    if (total > 0.0f)
        for (std::uint8_t i=0;i<skin.count;++i) skin.influences[i].weight /= total;
    return true;
}
bool AnimationClip::addKey(BoneId bone, float time, const Transform& local, std::size_t boneCount) {
    const auto finiteVec3 = [](const Vec3& v) {
        return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
    };
    if (bone >= boneCount || !std::isfinite(time) || time < 0.0f ||
        !finiteVec3(local.position) || !finiteVec3(local.rotationEuler) ||
        !finiteVec3(local.scale)) return false;
    auto it = std::find_if(tracks.begin(), tracks.end(),
        [&](const BoneTrack& t) { return t.bone == bone; });
    if (it == tracks.end()) {
        tracks.push_back(BoneTrack{bone, {}});
        it = tracks.end() - 1;
    }
    auto key = std::lower_bound(it->keys.begin(), it->keys.end(), time,
        [](const BoneKeyframe& k, float t) { return k.time < t; });
    if (key != it->keys.end() && std::fabs(key->time - time) < 1e-6f)
        key->local = local;
    else
        it->keys.insert(key, BoneKeyframe{time, local});
    duration = std::max(duration, time);
    return true;
}
bool AnimationClip::valid() const {
    if (!std::isfinite(duration) || duration < 0.0f)
        return false;

    const auto finiteVec3 = [](const Vec3& v) {
        return std::isfinite(v.x) && std::isfinite(v.y) &&
               std::isfinite(v.z);
    };
    const auto validTransform = [&](const Transform& value) {
        return finiteVec3(value.position) &&
               finiteVec3(value.rotationEuler) &&
               finiteVec3(value.scale);
    };

    std::vector<BoneId> seenBones;
    seenBones.reserve(tracks.size());
    for (const auto& track : tracks) {
        if (track.keys.empty() ||
            std::find(seenBones.begin(), seenBones.end(), track.bone) != seenBones.end())
            return false;
        seenBones.push_back(track.bone);

        float previousTime = -1.0f;
        for (const auto& key : track.keys) {
            if (!std::isfinite(key.time) || key.time < 0.0f ||
                key.time <= previousTime || key.time > duration + 1e-6f ||
                !validTransform(key.local))
                return false;
            previousTime = key.time;
        }
    }
    return true;
}
bool AnimationClip::sample(BoneId bone, float time, Transform& out) const {
    auto it=std::find_if(tracks.begin(),tracks.end(),
        [&](const BoneTrack& t){return t.bone==bone;});
    if (it==tracks.end() || it->keys.empty() || !std::isfinite(time)) return false;
    const auto& keys=it->keys;
    if (time<=keys.front().time) { out=keys.front().local; return true; }
    if (time>=keys.back().time) { out=keys.back().local; return true; }
    auto upper=std::upper_bound(keys.begin(),keys.end(),time,
        [](float t,const BoneKeyframe& k){return t<k.time;});
    const auto& b=*upper; const auto& a=*(upper-1);
    const float span=b.time-a.time;
    const float t=span>1e-8f?(time-a.time)/span:0.0f;
    out.position=a.local.position+(b.local.position-a.local.position)*t;
    out.rotationEuler={
        interpolateAngle(a.local.rotationEuler.x,b.local.rotationEuler.x,t),
        interpolateAngle(a.local.rotationEuler.y,b.local.rotationEuler.y,t),
        interpolateAngle(a.local.rotationEuler.z,b.local.rotationEuler.z,t)};
    out.scale=a.local.scale+(b.local.scale-a.local.scale)*t;
    return true;
}
float Animator::advanceTime(float time, float deltaSeconds,
                            const AnimationClip* clip, bool loop) {
    if (!clip || !std::isfinite(deltaSeconds) || deltaSeconds < 0.0f) return time;
    const float duration = clip->duration;
    if (!std::isfinite(duration) || duration <= 0.0f) return 0.0f;
    const double next = static_cast<double>(time) + deltaSeconds;
    if (loop) return static_cast<float>(std::fmod(next, static_cast<double>(duration)));
    return static_cast<float>(std::min(next, static_cast<double>(duration)));
}
bool Animator::play(const AnimationClip* clip, bool loop) {
    if (!clip || !clip->valid()) return false;
    clip_=clip; previousClip_=nullptr; loop_=loop; time_=0.0f;
    previousTime_=blendDuration_=blendElapsed_=0.0f;
    targetFinished_=false;
    return true;
}
bool Animator::blendTo(const AnimationClip* target, float duration, bool loop) {
    if (!target || !target->valid() ||
        !std::isfinite(duration) || duration < 0.0f) return false;
    if (!clip_ || duration <= 1e-6f) return play(target, loop);
    previousClip_=clip_;
    previousTime_=time_;
    previousLoop_=loop_;
    clip_=target;
    time_=0.0f;
    loop_=loop;
    blendDuration_=duration;
    blendElapsed_=0.0f;
    targetFinished_=false;
    return true;
}
void Animator::stop() {
    clip_=previousClip_=nullptr;
    time_=previousTime_=blendDuration_=blendElapsed_=0.0f;
    targetFinished_=false;
}
float Animator::blendWeight() const {
    if (!previousClip_ || blendDuration_ <= 1e-6f) return 1.0f;
    return std::clamp(blendElapsed_ / blendDuration_, 0.0f, 1.0f);
}
bool Animator::seek(float time) {
    if (!std::isfinite(time) || time < 0.0f || (!clip_ && !previousClip_)) return false;
    if (clip_) {
        const float duration=clip_->duration;
        if (duration > 0.0f) time_=loop_ ? std::fmod(time,duration) : std::min(time,duration);
        else time_=0.0f;
        targetFinished_=!loop_ && duration > 0.0f && time_ >= duration;
    }
    if (previousClip_) {
        const float duration=previousClip_->duration;
        if (duration > 0.0f)
            previousTime_=previousLoop_ ? std::fmod(time,duration) : std::min(time,duration);
        else previousTime_=0.0f;
    }
    return true;
}
void Animator::update(float deltaSeconds) {
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0f ||
        (!clip_ && !previousClip_)) return;
    if (clip_ && !targetFinished_) {
        time_=advanceTime(time_, deltaSeconds, clip_, loop_);
        targetFinished_=!loop_ && time_ >= clip_->duration;
    }
    if (previousClip_) {
        previousTime_=advanceTime(previousTime_, deltaSeconds, previousClip_, previousLoop_);
        blendElapsed_ = std::min(blendDuration_, blendElapsed_ + deltaSeconds);
        if (blendElapsed_ >= blendDuration_) {
            previousClip_=nullptr;
            previousTime_=blendDuration_=blendElapsed_=0.0f;
            if (targetFinished_) clip_=nullptr;
        }
    } else if (targetFinished_) {
        clip_=nullptr;
    }
}
bool Animator::pose(const Skeleton& skeleton, std::vector<Transform>& localPose) const {
    if (!skeleton.valid()) return false;
    localPose.clear();
    localPose.reserve(skeleton.bones.size());
    const float weight=blendWeight();
    for (std::size_t i=0;i<skeleton.bones.size();++i) {
        Transform target=skeleton.bones[i].bindLocal;
        if (clip_) clip_->sample(static_cast<BoneId>(i),time_,target);
        if (previousClip_) {
            Transform source=skeleton.bones[i].bindLocal;
            previousClip_->sample(static_cast<BoneId>(i),previousTime_,source);
            target.position=source.position+(target.position-source.position)*weight;
            target.rotationEuler={
                interpolateAngle(source.rotationEuler.x,target.rotationEuler.x,weight),
                interpolateAngle(source.rotationEuler.y,target.rotationEuler.y,weight),
                interpolateAngle(source.rotationEuler.z,target.rotationEuler.z,weight)};
            target.scale=source.scale+(target.scale-source.scale)*weight;
        }
        localPose.push_back(target);
    }
    return true;
}
}
