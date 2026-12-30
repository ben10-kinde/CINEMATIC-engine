#include "cinematic/advanced_simulation.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

using namespace cinematic::simulation;

int main() {
    PhysicsSimulation physics;

    SimulationBody a;
    a.id = 1;
    a.position = {0, 0, 0};
    a.shape.type = CollisionShapeType::Sphere;
    a.shape.radius = 0.5f;

    SimulationBody b;
    b.id = 2;
    b.position = {0.9f, 0, 0}; // Overlap the sphere so the contact assertion is meaningful.
    b.inverseMass = 0;
    b.shape.type = CollisionShapeType::Box;

    assert(physics.addBody(a));
    assert(physics.addBody(b));
    assert(!physics.addBody(a));

    assert(physics.addConstraint({1, 2, 0.5f, 0.5f, true}));
    assert(!physics.addConstraint({1, 2, 1.0f, 1.0f, true}));

    physics.setGravity({0, 0, 0});
    physics.setSolverIterations(6);
    const unsigned contacts = physics.step(1.0f / 60.0f);
    assert(contacts > 0);

    assert(physics.findBody(1));
    assert(physics.removeConstraint(1, 2));

    SimulationController controller;
    controller.setTimeScale(2.0f);
    assert(controller.update(1.0f / 60.0f, physics) == 2);
    assert(controller.simulatedTime() > 0);

    controller.setPaused(true);
    const float previousTime = controller.simulatedTime();
    assert(controller.update(0.1f, physics) == 0);
    assert(controller.simulatedTime() == previousTime);
    controller.reset();

    AnimationPose idle;
    AnimationPose active;
    active.position = {10, 4, 2};
    active.rotation = {0, 90, 0};

    const auto blended =
        AnimationBlender::blend(idle, active, 0.5f);
    assert(std::fabs(blended.position.x - 5) < 0.001f);
    assert(std::fabs(blended.rotation.y - 45) < 0.001f);

    const auto multi = AnimationBlender::blendMany(
        {idle, active}, {0.25f, 0.75f});
    assert(std::fabs(multi.position.x - 7.5f) < 0.001f);

    const auto ik = TwoBoneIK::solve(
        {0, 0, 0}, {1, 1, 0}, 1.0f, 1.0f);
    assert(ik.reachable);
    assert(std::fabs(length(ik.joint - ik.root) - 1.0f) < 0.001f);
    assert(std::fabs(length(ik.end - ik.joint) - 1.0f) < 0.001f);

    const auto unreachable = TwoBoneIK::solve(
        {0, 0, 0}, {5, 0, 0}, 1.0f, 1.0f);
    assert(!unreachable.reachable);

    FacialAnimationRig face;
    assert(face.addChannel("smile"));
    assert(face.addChannel("blink_left"));
    assert(face.addChannel("jaw_open", 0, 1));

    assert(face.setWeight("smile", 0.8f));
    assert(face.setWeights({
        {"blink_left", 1.0f},
        {"jaw_open", 0.4f}
    }));

    assert(std::fabs(face.find("smile")->weight - 0.8f) < 0.001f);
    assert(std::fabs(face.find("blink_left")->weight - 1.0f) < 0.001f);
    assert(!face.setWeight("missing", 0.5f));
    assert(face.removeChannel("jaw_open"));

    std::cout << "Collision shapes and body management: passed\n";
    std::cout << "Distance constraints and joints: passed\n";
    std::cout << "Fixed-step simulation controls: passed\n";
    std::cout << "Animation blending: passed\n";
    std::cout << "Two-bone inverse kinematics: passed\n";
    std::cout << "Facial animation channels: passed\n";
    std::cout << "Advanced simulation regression passed\n";
    return 0;
}
