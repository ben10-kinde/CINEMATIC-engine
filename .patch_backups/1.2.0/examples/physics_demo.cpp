#include "cinematic/physics.hpp"

#include <cmath>
#include <iostream>

using namespace cinematic;

int main() {
    PhysicsWorld world;

    RigidBody floor;
    floor.position = {0, -1, 0};
    floor.halfExtents = {10, 0.5f, 10};
    floor.mass = 0;

    RigidBody box;
    box.position = {0, 3, 0};
    box.halfExtents = {0.5f, 0.5f, 0.5f};
    box.mass = 1;
    box.restitution = 0;

    const auto floorId = world.addBody(floor);
    const auto boxId = world.addBody(box);

    if (!floorId || !boxId) return 1;

    for (int i = 0; i < 240; ++i)
        world.step(1.0f / 60.0f);

    const auto* result = world.findBody(boxId);
    if (!result || !result->grounded ||
        std::fabs(result->position.y) > 0.02f ||
        !world.collisionCount()) {
        std::cerr << "Physics floor collision test failed.\n";
        return 1;
    }

    if (!world.setVelocity(boxId, {2, 0, 0})) return 1;
    world.step(1.0f / 60.0f);

    if (!world.removeBody(boxId) || world.findBody(boxId)) return 1;

    std::cout << "Physics foundation OK: fixed-step simulation, gravity, "
                 "rigid bodies, AABB collision, impulse response, "
                 "ground contact and body removal passed.\n";
    return 0;
}
