#include "cinematic/audio_system.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>

using namespace cinematic::audio;

static void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

int main() {
    AudioSystem audio;

    check(audio.registerAsset({"music", "music.ogg", 10}),
          "music registration");
    check(audio.registerAsset({"effect", "effect.wav", 2}),
          "effect registration");
    check(!audio.registerAsset({"", "bad.wav", 2}),
          "invalid asset rejected");

    AudioSource source;
    source.assetId = "music";
    source.position = {0, 0, 0};
    source.looping = true;

    check(audio.addSource("music_source", source),
          "source registration");

    check(!audio.addSource("missing", AudioSource{}),
          "missing asset rejected");

    check(audio.play("music_source"), "play");
    audio.update(1);

    check(audio.source("music_source")->playbackTime > 0,
          "playback progression");

    check(audio.pause("music_source"), "pause");
    const float pausedTime =
        audio.source("music_source")->playbackTime;

    audio.update(0.5f);
    check(std::abs(
        audio.source("music_source")->playbackTime - pausedTime
    ) < 0.001f, "paused playback");

    check(audio.play("music_source"), "resume");
    check(audio.seek("music_source", 4), "seek");

    check(audio.fadeTo("music_source", 0, 2), "fade setup");
    audio.update(1);

    check(audio.source("music_source")->fadeVolume < 1,
          "fade progression");

    AudioListener listener;
    listener.position = {0, 0, 0};
    audio.setListener(listener);

    AudioSource positional;
    positional.assetId = "effect";
    positional.position = {50, 0, 0};
    positional.maxDistance = 100;

    check(audio.addSource("positional", positional),
          "positional source");

    const float attenuated =
        audio.source("positional")->effectiveVolume(audio.listener());

    check(attenuated < 1 && attenuated > 0,
          "distance attenuation");

    audio.mixer().setMasterVolume(0.5f);
    audio.mixer().setChannelVolume(AudioChannel::Music, 0.5f);

    check(std::abs(
        audio.mixer().outputVolume(AudioChannel::Music, 1) - 0.25f
    ) < 0.001f, "audio mixing");

    AudioTimeline timeline;
    check(timeline.addEvent({"music_source", 2, false}),
          "timeline event");
    check(timeline.addEvent({"positional", 4, false}),
          "second timeline event");

    check(timeline.update(1).empty(), "timeline before event");
    check(timeline.update(3).size() == 1, "timeline event trigger");
    check(timeline.update(5).size() == 1, "second timeline trigger");
    check(timeline.update(6).empty(), "events trigger only once");

    timeline.reset();
    check(timeline.update(3).size() == 1, "timeline reset");

    check(audio.stop("music_source"), "stop");
    check(audio.removeSource("positional"), "source removal");
    check(audio.removeAsset("effect"), "asset removal");

    std::cout << "Registered audio assets: 2\n";
    std::cout << "Audio sources tested: 2\n";
    std::cout << "Timeline events: " << timeline.eventCount() << '\n';
    std::cout << "Audio foundation regression passed\n";

    return 0;
}
