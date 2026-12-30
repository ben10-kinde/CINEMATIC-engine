#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cinematic {

struct PhysicsVec3 {
    float x{}, y{}, z{};

    PhysicsVec3 operator+(const PhysicsVec3& v) const;
    PhysicsVec3 operator-(const PhysicsVec3& v) const;
    PhysicsVec3 operator*(float s) const;
    PhysicsVec3& operator+=(const PhysicsVec3& v);
};

struct RigidBody {
    std::uint32_t id{};
    PhysicsVec3 position{};
    PhysicsVec3 velocity{};
    PhysicsVec3 halfExtents{0.5f, 0.5f, 0.5f};
    float mass{1.0f};
    float restitution{0.1f};
    bool enabled{true};
    bool grounded{false};

    bool isStatic() const { return mass <= 0.0f; }
};

struct PhysicsSettings {
    PhysicsVec3 gravity{0.0f, -9.81f, 0.0f};
    float fixedTimeStep{1.0f / 60.0f};
    unsigned solverIterations{4};
    unsigned maxSubsteps{8};
};

struct PhysicsStepResult {
    unsigned substeps{};
    unsigned collisionCount{};
};

class PhysicsWorld {
public:
    explicit PhysicsWorld(const PhysicsSettings& settings = {});

    std::uint32_t addBody(const RigidBody& body);
    bool removeBody(std::uint32_t id);

    RigidBody* findBody(std::uint32_t id);
    const RigidBody* findBody(std::uint32_t id) const;

    bool setVelocity(std::uint32_t id, const PhysicsVec3& velocity);
    bool setPosition(std::uint32_t id, const PhysicsVec3& position);
    void setGravity(const PhysicsVec3& gravity);

    PhysicsStepResult step(float deltaTime);

    const std::vector<RigidBody>& bodies() const;
    const PhysicsSettings& settings() const;

private:
    void simulate(float dt, unsigned& collisions);
    void solveCollisions(unsigned& collisions);

    PhysicsSettings settings_;
    std::vector<RigidBody> bodies_;
    std::uint32_t nextId_{1};
    float accumulator_{};
};

}
