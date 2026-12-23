#include "cinematic/timeline.hpp"

#include <algorithm>
#include <cmath>

namespace cinematic {
namespace {

bool finiteTransform(const Transform& t) {
    const auto finiteVec = [](const Vec3& v) {
        return std::isfinite(v.x) &&
               std::isfinite(v.y) &&
               std::isfinite(v.z);
    };

    return finiteVec(t.position) &&
           finiteVec(t.rotationEuler) &&
           finiteVec(t.scale);
}

Vec3 interpolateVec(const Vec3& a, const Vec3& b, float t) {
    return {
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.z + (b.z - a.z) * t
    };
}

float smoothStep(float t) {
    return t * t * (3.0f - 2.0f * t);
}

} // namespace

bool TransformTrack::setKeyframe(const TransformKeyframe& keyframe) {
    if (!std::isfinite(keyframe.frame) ||
        keyframe.frame < 0.0f ||
        !finiteTransform(keyframe.value)) {
        return false;
    }

    auto it = std::lower_bound(
        keyframes_.begin(), keyframes_.end(), keyframe.frame,
        [](const TransformKeyframe& item, float frame) {
            return item.frame < frame;
        });

    if (it != keyframes_.end() && it->frame == keyframe.frame) {
        *it = keyframe;
    } else {
        keyframes_.insert(it, keyframe);
    }

    return true;
}

bool TransformTrack::removeKeyframe(float frame) {
    if (!std::isfinite(frame))
        return false;

    auto it = std::lower_bound(
        keyframes_.begin(), keyframes_.end(), frame,
        [](const TransformKeyframe& item, float value) {
            return item.frame < value;
        });

    if (it == keyframes_.end() || it->frame != frame)
        return false;

    keyframes_.erase(it);
    return true;
}

bool TransformTrack::evaluate(float frame, Transform& output) const {
    if (keyframes_.empty() || !std::isfinite(frame))
        return false;

    if (frame <= keyframes_.front().frame) {
        output = keyframes_.front().value;
        return true;
    }

    if (frame >= keyframes_.back().frame) {
        output = keyframes_.back().value;
        return true;
    }

    auto right = std::upper_bound(
        keyframes_.begin(), keyframes_.end(), frame,
        [](float value, const TransformKeyframe& item) {
            return value < item.frame;
        });

    const auto& b = *right;
    const auto& a = *(right - 1);

    const float span = b.frame - a.frame;
    if (span <= 0.0f) {
        output = a.value;
        return true;
    }

    float t = (frame - a.frame) / span;
    if (a.interpolation == KeyframeInterpolation::Smooth)
        t = smoothStep(t);

    output.position = interpolateVec(
        a.value.position, b.value.position, t);
    output.rotationEuler = interpolateVec(
        a.value.rotationEuler, b.value.rotationEuler, t);
    output.scale = interpolateVec(
        a.value.scale, b.value.scale, t);

    return true;
}

Timeline::Timeline(float frameRate) {
    setFrameRate(frameRate);
}

TransformTrack& Timeline::getOrCreateTrack(EntityId entity) {
    auto it = std::find_if(
        tracks_.begin(), tracks_.end(),
        [entity](const TransformTrack& track) {
            return track.entity() == entity;
        });

    if (it != tracks_.end())
        return *it;

    tracks_.emplace_back(entity);
    return tracks_.back();
}

bool Timeline::removeTrack(EntityId entity) {
    auto it = std::find_if(
        tracks_.begin(), tracks_.end(),
        [entity](const TransformTrack& track) {
            return track.entity() == entity;
        });

    if (it == tracks_.end())
        return false;

    tracks_.erase(it);
    return true;
}

void Timeline::setFrameRate(float value) {
    if (std::isfinite(value) && value > 0.0f)
        frameRate_ = value;
}

void Timeline::setDuration(float frames) {
    if (!std::isfinite(frames) || frames < 0.0f)
        return;

    duration_ = frames;
    currentFrame_ = std::min(currentFrame_, duration_);
}

void Timeline::setPlaybackSpeed(float speed) {
    if (std::isfinite(speed) && speed > 0.0f)
        playbackSpeed_ = speed;
}

void Timeline::seek(float frame) {
    if (std::isfinite(frame))
        currentFrame_ = std::clamp(frame, 0.0f, duration_);
}

void Timeline::stop() {
    playing_ = false;
    currentFrame_ = 0.0f;
}

unsigned Timeline::evaluate(Scene& scene) const {
    unsigned updated = 0;

    for (const auto& track : tracks_) {
        Transform value;
        if (track.evaluate(currentFrame_, value) &&
            scene.setTransform(track.entity(), value)) {
            ++updated;
        }
    }

    return updated;
}

unsigned Timeline::advance(float deltaSeconds, Scene& scene) {
    if (!playing_ || !std::isfinite(deltaSeconds) ||
        deltaSeconds < 0.0f) {
        return evaluate(scene);
    }

    currentFrame_ += deltaSeconds * frameRate_ * playbackSpeed_;

    if (duration_ <= 0.0f) {
        currentFrame_ = 0.0f;
        if (!looping_)
            playing_ = false;
    } else if (looping_) {
        currentFrame_ = std::fmod(currentFrame_, duration_);
    } else if (currentFrame_ >= duration_) {
        currentFrame_ = duration_;
        playing_ = false;
    }

    return evaluate(scene);
}

} // namespace cinematic
