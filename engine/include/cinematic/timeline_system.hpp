#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace cinematic {

struct TimelineKey {
    double time = 0.0;
    double value = 0.0;
};

struct TimelineClip {
    std::uint64_t id = 0;
    double start = 0.0;
    double duration = 0.0;
    std::string name;
    bool enabled = true;

    double end() const { return start + duration; }
    bool contains(double time) const {
        return enabled && time >= start && time <= end();
    }
};

struct TimelineMarker {
    double time = 0.0;
    std::string name;
};

struct TimelineTrack {
    std::string name;
    bool muted = false;
    std::vector<TimelineClip> clips;
    std::vector<TimelineKey> keys;
};

class Timeline {
public:
    bool addTrack(const std::string& name);
    bool addClip(std::size_t track, const TimelineClip& clip);
    bool addKey(std::size_t track, const TimelineKey& key);
    bool addMarker(const TimelineMarker& marker);

    void play();
    void pause();
    void stop();
    void seek(double time);
    void setDuration(double duration);
    void setLooping(bool enabled);
    void update(double deltaTime);

    bool isPlaying() const;
    bool isValid() const;
    double time() const;
    double duration() const;
    double sample(std::size_t track, double time) const;

    const std::vector<TimelineTrack>& tracks() const;
    const std::vector<TimelineMarker>& markers() const;
    const std::vector<std::uint64_t>& triggeredEvents() const;

private:
    std::vector<TimelineTrack> tracks_;
    std::vector<TimelineMarker> markers_;
    std::vector<std::uint64_t> triggered_;
    double time_ = 0.0;
    double duration_ = 60.0;
    bool playing_ = false;
    bool looping_ = false;
};

} // namespace cinematic
