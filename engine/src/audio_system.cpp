#include "cinematic/audio_system.hpp"

#include <algorithm>
#include <cmath>

namespace cinematic::audio {

float distance(Vec3 a, Vec3 b) {
    const float x = a.x - b.x;
    const float y = a.y - b.y;
    const float z = a.z - b.z;
    return std::sqrt(x*x + y*y + z*z);
}

namespace {
float clampVolume(float value) {
    return std::max(0.0f, std::min(1.0f, value));
}

bool finite(float value) {
    return std::isfinite(value);
}

bool finite(Vec3 v) {
    return finite(v.x) && finite(v.y) && finite(v.z);
}

float dot(Vec3 a, Vec3 b) {
    return a.x*b.x + a.y*b.y + a.z*b.z;
}

Vec3 cross(Vec3 a, Vec3 b) {
    return {
        a.y*b.z - a.z*b.y,
        a.z*b.x - a.x*b.z,
        a.x*b.y - a.y*b.x
    };
}

}

bool AudioAsset::valid() const {
    return !id.empty() && !path.empty() &&
           finite(duration) && duration >= 0;
}

bool AudioListener::valid() const {
    if (!finite(position) || !finite(forward) || !finite(up))
        return false;

    const float f = dot(forward, forward);
    const float u = dot(up, up);
    const Vec3 c = cross(forward, up);

    return f > 1e-8f && u > 1e-8f &&
           dot(c, c) > 1e-8f;
}

bool AudioSource::valid() const {
    return !assetId.empty() &&
           finite(position) &&
           finite(volume) && volume >= 0 && volume <= 1 &&
           finite(pitch) && pitch > 0 &&
           finite(minDistance) && minDistance >= 0 &&
           finite(maxDistance) && maxDistance > minDistance &&
           finite(playbackTime) && playbackTime >= 0 &&
           finite(fadeVolume) &&
           fadeVolume >= 0 && fadeVolume <= 1;
}

float AudioSource::effectiveVolume(
    const AudioListener& listener
) const {
    if (!valid() || !listener.valid()) return 0;

    const float d = distance(position, listener.position);

    float attenuation = 1;

    if (d > minDistance) {
        attenuation = std::max(
            0.0f,
            std::min(1.0f,
                (maxDistance - d) / (maxDistance - minDistance))
        );
    }

    return clampVolume(volume * fadeVolume * attenuation);
}

void AudioMixer::setMasterVolume(float volume) {
    if (finite(volume))
        master_ = clampVolume(volume);
}

void AudioMixer::setChannelVolume(
    AudioChannel channel,
    float volume
) {
    if (finite(volume))
        channels_[channel] = clampVolume(volume);
}

float AudioMixer::masterVolume() const {
    return master_;
}

float AudioMixer::channelVolume(AudioChannel channel) const {
    auto it = channels_.find(channel);
    return it == channels_.end() ? 1.0f : it->second;
}

float AudioMixer::outputVolume(
    AudioChannel channel,
    float sourceVolume
) const {
    if (!finite(sourceVolume)) return 0;

    return clampVolume(
        master_ * channelVolume(channel) * sourceVolume
    );
}

bool AudioSystem::registerAsset(const AudioAsset& asset) {
    if (!asset.valid()) return false;
    return assets_.emplace(asset.id, asset).second;
}

bool AudioSystem::removeAsset(const std::string& id) {
    for (const auto& entry : sources_) {
        if (entry.second.assetId == id) return false;
    }

    return assets_.erase(id) != 0;
}

bool AudioSystem::hasAsset(const std::string& id) const {
    return assets_.find(id) != assets_.end();
}

bool AudioSystem::addSource(
    const std::string& id,
    const AudioSource& source
) {
    if (id.empty() || !source.valid() ||
        !hasAsset(source.assetId)) return false;

    return sources_.emplace(id, source).second;
}

bool AudioSystem::removeSource(const std::string& id) {
    fades_.erase(id);
    return sources_.erase(id) != 0;
}

bool AudioSystem::play(const std::string& id) {
    auto it = sources_.find(id);
    if (it == sources_.end()) return false;

    auto& source = it->second;

    if (source.state == AudioState::Finished)
        source.playbackTime = 0;

    source.state = AudioState::Playing;
    return true;
}

bool AudioSystem::pause(const std::string& id) {
    auto it = sources_.find(id);
    if (it == sources_.end() ||
        it->second.state != AudioState::Playing) return false;

    it->second.state = AudioState::Paused;
    return true;
}

bool AudioSystem::stop(const std::string& id) {
    auto it = sources_.find(id);
    if (it == sources_.end()) return false;

    it->second.state = AudioState::Stopped;
    it->second.playbackTime = 0;
    it->second.fadeVolume = 1;
    fades_.erase(id);
    return true;
}

bool AudioSystem::seek(const std::string& id, float seconds) {
    auto it = sources_.find(id);
    if (it == sources_.end() || !finite(seconds) || seconds < 0)
        return false;

    const auto asset = assets_.find(it->second.assetId);
    if (asset == assets_.end()) return false;

    it->second.playbackTime =
        std::min(seconds, asset->second.duration);

    if (it->second.playbackTime >= asset->second.duration &&
        !it->second.looping) {
        it->second.state = AudioState::Finished;
    }

    return true;
}

bool AudioSystem::fadeTo(
    const std::string& id,
    float targetVolume,
    float duration
) {
    auto it = sources_.find(id);

    if (it == sources_.end() ||
        !finite(targetVolume) || targetVolume < 0 ||
        targetVolume > 1 ||
        !finite(duration) || duration < 0)
        return false;

    if (duration == 0) {
        it->second.fadeVolume = targetVolume;
        fades_.erase(id);
        return true;
    }

    fades_[id] = {
        it->second.fadeVolume,
        targetVolume,
        0,
        duration
    };

    return true;
}

void AudioSystem::setListener(const AudioListener& listener) {
    if (listener.valid()) listener_ = listener;
}

const AudioListener& AudioSystem::listener() const {
    return listener_;
}

void AudioSystem::update(float deltaTime) {
    if (!finite(deltaTime) || deltaTime <= 0) return;

    deltaTime = std::min(deltaTime, 1.0f);

    for (auto& entry : sources_) {
        auto& source = entry.second;

        if (source.state == AudioState::Playing) {
            source.playbackTime += deltaTime * source.pitch;

            const auto asset = assets_.find(source.assetId);

            if (asset != assets_.end() &&
                asset->second.duration > 0 &&
                source.playbackTime >= asset->second.duration) {
                if (source.looping) {
                    source.playbackTime = std::fmod(
                        source.playbackTime,
                        asset->second.duration
                    );
                } else {
                    source.playbackTime = asset->second.duration;
                    source.state = AudioState::Finished;
                }
            }
        }
    }

    for (auto it = fades_.begin(); it != fades_.end();) {
        auto sourceIt = sources_.find(it->first);

        if (sourceIt == sources_.end()) {
            it = fades_.erase(it);
            continue;
        }

        Fade& fade = it->second;
        fade.elapsed = std::min(
            fade.duration,
            fade.elapsed + deltaTime
        );

        const float t = fade.elapsed / fade.duration;

        sourceIt->second.fadeVolume =
            fade.start + (fade.target - fade.start) * t;

        if (t >= 1) it = fades_.erase(it);
        else ++it;
    }
}

const AudioSource* AudioSystem::source(
    const std::string& id
) const {
    auto it = sources_.find(id);
    return it == sources_.end() ? nullptr : &it->second;
}

std::size_t AudioSystem::sourceCount() const {
    return sources_.size();
}

AudioMixer& AudioSystem::mixer() {
    return mixer_;
}

const AudioMixer& AudioSystem::mixer() const {
    return mixer_;
}

bool AudioTimeline::addEvent(const AudioEvent& event) {
    if (event.sourceId.empty() ||
        !std::isfinite(event.timelineTime) ||
        event.timelineTime < 0)
        return false;

    events_.push_back(event);

    std::stable_sort(
        events_.begin(), events_.end(),
        [](const AudioEvent& a, const AudioEvent& b) {
            return a.timelineTime < b.timelineTime;
        }
    );

    return true;
}

void AudioTimeline::reset() {
    for (auto& event : events_)
        event.triggered = false;
}

std::vector<std::string> AudioTimeline::update(float timelineTime) {
    std::vector<std::string> triggered;

    if (!std::isfinite(timelineTime) || timelineTime < 0)
        return triggered;

    for (auto& event : events_) {
        if (!event.triggered && timelineTime >= event.timelineTime) {
            event.triggered = true;
            triggered.push_back(event.sourceId);
        }
    }

    return triggered;
}

std::size_t AudioTimeline::eventCount() const {
    return events_.size();
}

} // namespace cinematic::audio
