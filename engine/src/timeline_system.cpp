#include "cinematic/timeline_system.hpp"

#include <algorithm>
#include <cmath>

namespace cinematic {

bool Timeline::addTrack(const std::string& name) {
    if (name.empty()) return false;
    for (const auto& track : tracks_)
        if (track.name == name) return false;
    tracks_.push_back({name, false, {}, {}});
    return true;
}

bool Timeline::addClip(std::size_t track, const TimelineClip& clip) {
    if (track >= tracks_.size() || clip.id == 0 ||
        clip.name.empty() || !std::isfinite(clip.start) ||
        !std::isfinite(clip.duration) ||
        clip.start < 0.0 || clip.duration <= 0.0 ||
        clip.end() > duration_) return false;

    auto& clips = tracks_[track].clips;
    for (const auto& existing : clips)
        if (existing.id == clip.id) return false;

    clips.push_back(clip);
    std::sort(clips.begin(), clips.end(),
              [](const auto& a, const auto& b) {
                  return a.start < b.start;
              });
    return true;
}

bool Timeline::addKey(std::size_t track, const TimelineKey& key) {
    if (track >= tracks_.size() || !std::isfinite(key.time) ||
        !std::isfinite(key.value) || key.time < 0.0 ||
        key.time > duration_) return false;

    auto& keys = tracks_[track].keys;
    for (auto& existing : keys) {
        if (existing.time == key.time) {
            existing.value = key.value;
            return true;
        }
    }

    keys.push_back(key);
    std::sort(keys.begin(), keys.end(),
              [](const auto& a, const auto& b) {
                  return a.time < b.time;
              });
    return true;
}

bool Timeline::addMarker(const TimelineMarker& marker) {
    if (marker.name.empty() || !std::isfinite(marker.time) ||
        marker.time < 0.0 || marker.time > duration_) return false;

    for (const auto& existing : markers_)
        if (existing.name == marker.name) return false;

    markers_.push_back(marker);
    std::sort(markers_.begin(), markers_.end(),
              [](const auto& a, const auto& b) {
                  return a.time < b.time;
              });
    return true;
}

void Timeline::play() {
    if (time_ >= duration_) time_ = 0.0;
    playing_ = duration_ > 0.0;
}

void Timeline::pause() {
    playing_ = false;
}

void Timeline::stop() {
    playing_ = false;
    time_ = 0.0;
    triggered_.clear();
}

void Timeline::seek(double time) {
    if (!std::isfinite(time)) return;
    time_ = std::clamp(time, 0.0, duration_);
}

void Timeline::setDuration(double duration) {
    if (!std::isfinite(duration) || duration <= 0.0) return;
    duration_ = duration;
    time_ = std::min(time_, duration_);

    for (auto& track : tracks_) {
        track.clips.erase(
            std::remove_if(track.clips.begin(), track.clips.end(),
                [duration](const TimelineClip& clip) {
                    return clip.end() > duration;
                }),
            track.clips.end());

        track.keys.erase(
            std::remove_if(track.keys.begin(), track.keys.end(),
                [duration](const TimelineKey& key) {
                    return key.time > duration;
                }),
            track.keys.end());
    }

    markers_.erase(
        std::remove_if(markers_.begin(), markers_.end(),
            [duration](const TimelineMarker& marker) {
                return marker.time > duration;
            }),
        markers_.end());
}

void Timeline::setLooping(bool enabled) {
    looping_ = enabled;
}

void Timeline::update(double deltaTime) {
    triggered_.clear();

    if (!playing_ || !std::isfinite(deltaTime) || deltaTime <= 0.0)
        return;

    const double previous = time_;
    const double next = previous + deltaTime;
    if (!std::isfinite(next)) return;
    const bool wraps = looping_ && next >= duration_;

    const auto appendCrossed = [this](double from, double to,
                                      bool includeFrom) {
        for (const auto& track : tracks_) {
            if (track.muted) continue;
            for (const auto& clip : track.clips) {
                if (!clip.enabled) continue;
                const bool afterStart = includeFrom
                    ? clip.start >= from : clip.start > from;
                if (afterStart && clip.start <= to &&
                    std::find(triggered_.begin(), triggered_.end(), clip.id)
                        == triggered_.end()) {
                    triggered_.push_back(clip.id);
                }
            }
        }
    };

    if (!wraps) {
        appendCrossed(previous, std::min(next, duration_), false);
    } else {
        // Any complete loop crosses every enabled clip start. A partial
        // wrap crosses the tail and then the head, including frame/time zero.
        if (deltaTime >= duration_) {
            appendCrossed(0.0, duration_, true);
        } else {
            appendCrossed(previous, duration_, false);
            appendCrossed(0.0, std::fmod(next, duration_), true);
        }
    }

    if (next >= duration_) {
        if (looping_) {
            time_ = std::fmod(next, duration_);
            playing_ = true;
        } else {
            time_ = duration_;
            playing_ = false;
        }
    } else {
        time_ = next;
    }
}

bool Timeline::isPlaying() const { return playing_; }

bool Timeline::isValid() const {
    if (!std::isfinite(duration_) || duration_ <= 0.0 ||
        !std::isfinite(time_) || time_ < 0.0 || time_ > duration_)
        return false;

    for (const auto& track : tracks_) {
        for (const auto& clip : track.clips) {
            if (clip.id == 0 || clip.name.empty() ||
                clip.start < 0.0 || clip.duration <= 0.0 ||
                clip.end() > duration_) return false;
        }
        for (const auto& key : track.keys)
            if (!std::isfinite(key.time) ||
                !std::isfinite(key.value) ||
                key.time < 0.0 || key.time > duration_) return false;
    }
    return true;
}

double Timeline::sample(std::size_t track, double time) const {
    if (track >= tracks_.size() ||
        tracks_[track].muted ||
        tracks_[track].keys.empty() ||
        !std::isfinite(time)) return 0.0;

    const auto& keys = tracks_[track].keys;
    if (time <= keys.front().time) return keys.front().value;
    if (time >= keys.back().time) return keys.back().value;

    for (std::size_t i = 1; i < keys.size(); ++i) {
        if (time <= keys[i].time) {
            const auto& a = keys[i - 1];
            const auto& b = keys[i];
            const double span = b.time - a.time;
            if (span <= 0.0) return b.value;
            const double alpha = (time - a.time) / span;
            return a.value + (b.value - a.value) * alpha;
        }
    }
    return keys.back().value;
}

double Timeline::time() const { return time_; }
double Timeline::duration() const { return duration_; }

const std::vector<TimelineTrack>& Timeline::tracks() const {
    return tracks_;
}
const std::vector<TimelineMarker>& Timeline::markers() const {
    return markers_;
}
const std::vector<std::uint64_t>& Timeline::triggeredEvents() const {
    return triggered_;
}

} // namespace cinematic
