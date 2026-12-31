#include "cinematic/timeline_system.hpp"

#include <cmath>
#include <iostream>

using namespace cinematic;

static void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

int main() {
    Timeline timeline;
    timeline.setDuration(20.0);

    check(timeline.addTrack("Camera"), "create camera track");
    check(timeline.addTrack("Lighting"), "create lighting track");
    check(!timeline.addTrack("Camera"), "reject duplicate track");

    check(timeline.addClip(0, {1, 2.0, 5.0, "Camera move", true}),
          "add camera clip");
    check(timeline.addClip(1, {2, 8.0, 3.0, "Lighting change", true}),
          "add lighting clip");
    check(!timeline.addClip(0, {1, 10.0, 2.0, "Duplicate", true}),
          "reject duplicate clip ID");
    check(!timeline.addClip(0, {3, 19.0, 3.0, "Out of range", true}),
          "reject clip outside duration");
    check(timeline.addClip(1, {3, 0.0, 1.0, "Loop-boundary event", true}),
          "add clip at loop boundary");

    check(timeline.addKey(0, {0.0, 0.0}), "first key");
    check(timeline.addKey(0, {10.0, 100.0}), "second key");
    check(timeline.addKey(0, {20.0, 200.0}), "third key");
    check(std::abs(timeline.sample(0, 5.0) - 50.0) < 0.001,
          "linear keyframe interpolation");
    check(timeline.addKey(0, {10.0, 120.0}),
          "update existing key");

    check(timeline.addMarker({5.0, "Scene transition"}),
          "add marker");
    check(!timeline.addMarker({6.0, "Scene transition"}),
          "reject duplicate marker");

    check(timeline.isValid(), "timeline validation");
    timeline.play();
    check(timeline.isPlaying(), "playback starts");

    timeline.update(2.5);
    check(std::abs(timeline.time() - 2.5) < 0.001,
          "playhead advances");
    check(timeline.triggeredEvents().size() == 1 &&
          timeline.triggeredEvents()[0] == 1,
          "clip start event triggered");

    timeline.update(5.5);
    check(std::abs(timeline.time() - 8.0) < 0.001,
          "second playback advance");
    check(timeline.triggeredEvents().size() == 1 &&
          timeline.triggeredEvents()[0] == 2,
          "second clip event triggered");

    timeline.pause();
    const double pausedTime = timeline.time();
    timeline.update(1.0);
    check(std::abs(timeline.time() - pausedTime) < 0.001,
          "paused timeline remains stationary");

    timeline.seek(19.0);
    timeline.setLooping(true);
    timeline.play();
    timeline.update(2.0);
    check(std::abs(timeline.time() - 1.0) < 0.001,
          "looping playback wraps");
    check(timeline.triggeredEvents().size() == 1 &&
          timeline.triggeredEvents()[0] == 3,
          "loop boundary event fires after wrap");

    timeline.stop();
    check(!timeline.isPlaying() && timeline.time() == 0.0,
          "stop resets playhead");

    timeline.setLooping(true);
    timeline.play();
    timeline.update(42.0);
    check(std::abs(timeline.time() - 2.0) < 0.001,
          "large delta wraps without losing playhead");
    check(timeline.triggeredEvents().size() == 3,
          "large delta reports each crossed clip once");

    timeline.setDuration(12.0);
    check(timeline.isValid(), "duration adjustment preserves validity");

    std::cout << "TIMELINE SYSTEM: ALL CHECKS PASSED\n";
    return 0;
}
