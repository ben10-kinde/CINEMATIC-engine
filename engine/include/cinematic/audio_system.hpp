#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace cinematic::audio {

struct Vec3 {
    float x = 0;
    float y = 0;
    float z = 0;
};

float distance(Vec3 a, Vec3 b);

enum class AudioState {
    Stopped,
    Playing,
    Paused,
    Finished
};

enum class AudioChannel {
    Master,
    Music,
    Effects,
    Dialogue,
    Ambient
};

struct AudioAsset {
    std::string id;
    std::string path;
    float duration = 0;
    bool valid() const;
};

struct AudioListener {
    Vec3 position;
    Vec3 forward{0, 0, -1};
    Vec3 up{0, 1, 0};

    bool valid() const;
};

struct AudioSource {
    std::string assetId;
    Vec3 position;
    float volume = 1;
    float pitch = 1;
    float minDistance = 1;
    float maxDistance = 100;
    bool looping = false;
    AudioState state = AudioState::Stopped;

    float playbackTime = 0;
    float fadeVolume = 1;

    bool valid() const;
    float effectiveVolume(const AudioListener& listener) const;
};

class AudioMixer {
public:
    void setMasterVolume(float volume);
    void setChannelVolume(AudioChannel channel, float volume);

    float masterVolume() const;
    float channelVolume(AudioChannel channel) const;

    float outputVolume(AudioChannel channel, float sourceVolume) const;

private:
    float master_ = 1;
    std::unordered_map<AudioChannel, float> channels_;
};

class AudioSystem {
public:
    bool registerAsset(const AudioAsset& asset);
    bool removeAsset(const std::string& id);
    bool hasAsset(const std::string& id) const;

    bool addSource(const std::string& id, const AudioSource& source);
    bool removeSource(const std::string& id);

    bool play(const std::string& id);
    bool pause(const std::string& id);
    bool stop(const std::string& id);
    bool seek(const std::string& id, float seconds);

    bool fadeTo(
        const std::string& id,
        float targetVolume,
        float duration
    );

    void setListener(const AudioListener& listener);
    const AudioListener& listener() const;

    void update(float deltaTime);

    const AudioSource* source(const std::string& id) const;
    std::size_t sourceCount() const;

    AudioMixer& mixer();
    const AudioMixer& mixer() const;

private:
    struct Fade {
        float start = 1;
        float target = 1;
        float elapsed = 0;
        float duration = 0;
    };

    std::unordered_map<std::string, AudioAsset> assets_;
    std::unordered_map<std::string, AudioSource> sources_;
    std::unordered_map<std::string, Fade> fades_;

    AudioListener listener_;
    AudioMixer mixer_;
};

struct AudioEvent {
    std::string sourceId;
    float timelineTime = 0;
    bool triggered = false;
};

class AudioTimeline {
public:
    bool addEvent(const AudioEvent& event);
    void reset();
    std::vector<std::string> update(float timelineTime);

    std::size_t eventCount() const;

private:
    std::vector<AudioEvent> events_;
};

} // namespace cinematic::audio
