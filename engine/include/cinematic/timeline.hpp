#pragma once

#include "cinematic/scene.hpp"

#include <cstdint>
#include <vector>

namespace cinematic {

enum class KeyframeInterpolation : std::uint8_t {
    Linear,
    Smooth
};

struct TransformKeyframe {
    float frame{};
    Transform value{};
    KeyframeInterpolation interpolation{KeyframeInterpolation::Linear};
};

class TransformTrack {
public:
    explicit TransformTrack(EntityId entity = 0) : entity_(entity) {}

    EntityId entity() const { return entity_; }
    bool setKeyframe(const TransformKeyframe& keyframe);
    bool removeKeyframe(float frame);
    bool evaluate(float frame, Transform& output) const;
    const std::vector<TransformKeyframe>& keyframes() const {
        return keyframes_;
    }

private:
    EntityId entity_{};
    std::vector<TransformKeyframe> keyframes_;
};

class Timeline {
public:
    explicit Timeline(float frameRate = 60.0f);

    TransformTrack& getOrCreateTrack(EntityId entity);
    bool removeTrack(EntityId entity);

    void setFrameRate(float value);
    float frameRate() const { return frameRate_; }

    void setDuration(float frames);
    float duration() const { return duration_; }

    void setPlaybackSpeed(float speed);
    float playbackSpeed() const { return playbackSpeed_; }

    void setLooping(bool enabled) { looping_ = enabled; }
    bool looping() const { return looping_; }

    void seek(float frame);
    float currentFrame() const { return currentFrame_; }

    void play() { playing_ = true; }
    void pause() { playing_ = false; }
    void stop();

    bool playing() const { return playing_; }

    unsigned evaluate(Scene& scene) const;
    unsigned advance(float deltaSeconds, Scene& scene);

    const std::vector<TransformTrack>& tracks() const {
        return tracks_;
    }

private:
    float frameRate_{60.0f};
    float duration_{300.0f};
    float currentFrame_{};
    float playbackSpeed_{1.0f};
    bool looping_{};
    bool playing_{};
    std::vector<TransformTrack> tracks_;
};

} // namespace cinematic
