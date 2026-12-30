#include "cinematic/timeline.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

using namespace cinematic;

int main() {
    Scene scene;
    const EntityId object = scene.createNode("Timeline Object");
    assert(object != 0);

    Timeline timeline(60.0f);
    timeline.setDuration(120.0f);

    Transform start;
    start.position = {0.0f, 0.0f, 0.0f};

    Transform finish;
    finish.position = {10.0f, 4.0f, 2.0f};
    finish.rotationEuler = {0.0f, 90.0f, 0.0f};
    finish.scale = {2.0f, 2.0f, 2.0f};

    auto& track = timeline.getOrCreateTrack(object);

    assert(track.setKeyframe({
        0.0f, start, KeyframeInterpolation::Linear
    }));

    assert(track.setKeyframe({
        60.0f, finish, KeyframeInterpolation::Linear
    }));

    timeline.seek(30.0f);
    assert(timeline.evaluate(scene) == 1);

    const SceneNode* node = scene.find(object);
    assert(node);
    assert(std::fabs(node->transform.position.x - 5.0f) < 0.001f);
    assert(std::fabs(node->transform.position.y - 2.0f) < 0.001f);

    timeline.seek(0.0f);
    timeline.play();
    assert(timeline.advance(0.5f, scene) == 1);
    assert(std::fabs(timeline.currentFrame() - 30.0f) < 0.001f);

    timeline.pause();
    assert(!timeline.playing());

    timeline.setPlaybackSpeed(2.0f);
    timeline.setLooping(true);
    timeline.seek(100.0f);
    timeline.play();
    timeline.advance(0.5f, scene);

    assert(timeline.currentFrame() < timeline.duration());
    assert(timeline.playing());

    timeline.stop();
    assert(!timeline.playing());
    assert(timeline.currentFrame() == 0.0f);

    Transform smoothStart;
    Transform smoothEnd;
    smoothEnd.position = {10.0f, 0.0f, 0.0f};

    TransformTrack smoothTrack(999);
    assert(smoothTrack.setKeyframe({
        0.0f, smoothStart, KeyframeInterpolation::Smooth
    }));
    assert(smoothTrack.setKeyframe({
        100.0f, smoothEnd, KeyframeInterpolation::Linear
    }));

    Transform midpoint;
    assert(smoothTrack.evaluate(50.0f, midpoint));
    assert(std::fabs(midpoint.position.x - 5.0f) < 0.001f);

    std::cout << "Timeline frame: " << timeline.currentFrame() << '\n';
    std::cout << "Transform interpolation: passed\n";
    std::cout << "Playback, pause, speed and looping: passed\n";
    std::cout << "Timeline regression passed\n";
    return 0;
}
