#include "cinematic/physics.hpp"

#include <cmath>
#include <iostream>

int main() {
    using namespace cinematic;

    PhysicsWorld world;

    RigidBody floor;
    floor.position = {0.0f, -1.0f, 0.0f};
    floor.halfExtents = {5.0f, 0.5f, 5.0f};
    floor.mass = 0.0f;
    world.addBody(floor);

    RigidBody box;
    box.position = {0.0f, 3.0f, 0.0f};
    box.halfExtents = {0.5f, 0.5f, 0.5f};
    box.mass = 1.0f;
    const auto boxId = world.addBody(box);

    unsigned contacts = 0;
    for (int i = 0; i < 240; ++i)
        contacts += world.step(1.0f / 60.0f).collisionCount;

    const auto* result = world.findBody(boxId);
    if (!result) return 1;

    std::cout << "Physics body height: " << result->position.y << '\n';
    std::cout << "Grounded: " << result->grounded << '\n';
    std::cout << "Collision solver contacts: " << contacts << '\n';

    if (!result->grounded || std::fabs(result->position.y) > 0.02f ||
        contacts == 0) {
        std::cerr << "Physics regression failed\n";
        return 1;
    }

    std::cout << "Physics regression passed\n";
    return 0;
}
