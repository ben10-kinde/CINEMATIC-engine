#include "cinematic/physics.hpp"

#include <algorithm>
#include <cmath>

namespace cinematic {

PhysicsVec3 PhysicsVec3::operator+(const PhysicsVec3& v) const {
    return {x + v.x, y + v.y, z + v.z};
}

PhysicsVec3 PhysicsVec3::operator-(const PhysicsVec3& v) const {
    return {x - v.x, y - v.y, z - v.z};
}

PhysicsVec3 PhysicsVec3::operator*(float s) const {
    return {x * s, y * s, z * s};
}

PhysicsVec3& PhysicsVec3::operator+=(const PhysicsVec3& v) {
    x += v.x;
    y += v.y;
    z += v.z;
    return *this;
}

PhysicsWorld::PhysicsWorld(const PhysicsSettings& settings)
    : settings_(settings) {
    settings_.fixedTimeStep = std::max(0.0001f, settings_.fixedTimeStep);
    settings_.maxSubsteps = std::max(1u, settings_.maxSubsteps);
    settings_.solverIterations = std::max(1u, settings_.solverIterations);
}

std::uint32_t PhysicsWorld::addBody(const RigidBody& body) {
    RigidBody copy = body;
    copy.id = nextId_++;
    copy.halfExtents.x = std::max(0.001f, std::fabs(copy.halfExtents.x));
    copy.halfExtents.y = std::max(0.001f, std::fabs(copy.halfExtents.y));
    copy.halfExtents.z = std::max(0.001f, std::fabs(copy.halfExtents.z));
    copy.restitution = std::clamp(copy.restitution, 0.0f, 1.0f);
    if (!std::isfinite(copy.mass) || copy.mass < 0.0f) copy.mass = 1.0f;
    bodies_.push_back(copy);
    return copy.id;
}

bool PhysicsWorld::removeBody(std::uint32_t id) {
    auto it = std::find_if(bodies_.begin(), bodies_.end(),
        [id](const RigidBody& b) { return b.id == id; });
    if (it == bodies_.end()) return false;
    bodies_.erase(it);
    return true;
}

RigidBody* PhysicsWorld::findBody(std::uint32_t id) {
    for (auto& body : bodies_)
        if (body.id == id) return &body;
    return nullptr;
}

const RigidBody* PhysicsWorld::findBody(std::uint32_t id) const {
    for (const auto& body : bodies_)
        if (body.id == id) return &body;
    return nullptr;
}

bool PhysicsWorld::setVelocity(std::uint32_t id, const PhysicsVec3& velocity) {
    auto* body = findBody(id);
    if (!body) return false;
    body->velocity = velocity;
    return true;
}

bool PhysicsWorld::setPosition(std::uint32_t id, const PhysicsVec3& position) {
    auto* body = findBody(id);
    if (!body) return false;
    body->position = position;
    return true;
}

void PhysicsWorld::setGravity(const PhysicsVec3& gravity) {
    settings_.gravity = gravity;
}

const std::vector<RigidBody>& PhysicsWorld::bodies() const {
    return bodies_;
}

const PhysicsSettings& PhysicsWorld::settings() const {
    return settings_;
}

PhysicsStepResult PhysicsWorld::step(float deltaTime) {
    PhysicsStepResult result{};
    if (!std::isfinite(deltaTime) || deltaTime <= 0.0f) return result;

    accumulator_ += std::min(deltaTime, 0.25f);

    while (accumulator_ >= settings_.fixedTimeStep &&
           result.substeps < settings_.maxSubsteps) {
        simulate(settings_.fixedTimeStep, result.collisionCount);
        accumulator_ -= settings_.fixedTimeStep;
        ++result.substeps;
    }

    if (result.substeps == settings_.maxSubsteps)
        accumulator_ = std::min(accumulator_, settings_.fixedTimeStep);

    return result;
}

void PhysicsWorld::simulate(float dt, unsigned& collisions) {
    for (auto& body : bodies_) {
        body.grounded = false;
        if (!body.enabled || body.isStatic()) continue;
        body.velocity += settings_.gravity * dt;
        body.position += body.velocity * dt;
    }

    for (unsigned i = 0; i < settings_.solverIterations; ++i)
        solveCollisions(collisions);
}

void PhysicsWorld::solveCollisions(unsigned& collisions) {
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        auto& a = bodies_[i];
        if (!a.enabled) continue;

        for (std::size_t j = i + 1; j < bodies_.size(); ++j) {
            auto& b = bodies_[j];
            if (!b.enabled || (a.isStatic() && b.isStatic())) continue;

            const float dx = b.position.x - a.position.x;
            const float dy = b.position.y - a.position.y;
            const float dz = b.position.z - a.position.z;

            const float px = a.halfExtents.x + b.halfExtents.x - std::fabs(dx);
            const float py = a.halfExtents.y + b.halfExtents.y - std::fabs(dy);
            const float pz = a.halfExtents.z + b.halfExtents.z - std::fabs(dz);

            if (px <= 0.0f || py <= 0.0f || pz <= 0.0f) continue;

            ++collisions;

            int axis = 0;
            float penetration = px;
            if (py < penetration) { axis = 1; penetration = py; }
            if (pz < penetration) { axis = 2; penetration = pz; }

            const float delta = axis == 0 ? dx : axis == 1 ? dy : dz;
            const float sign = delta >= 0.0f ? 1.0f : -1.0f;
            const float invA = a.isStatic() ? 0.0f : 1.0f / a.mass;
            const float invB = b.isStatic() ? 0.0f : 1.0f / b.mass;
            const float invTotal = invA + invB;
            if (invTotal <= 0.0f) continue;

            const float correction = penetration / invTotal;

            if (axis == 0) {
                a.position.x -= sign * correction * invA;
                b.position.x += sign * correction * invB;
            } else if (axis == 1) {
                a.position.y -= sign * correction * invA;
                b.position.y += sign * correction * invB;
            } else {
                a.position.z -= sign * correction * invA;
                b.position.z += sign * correction * invB;
            }

            const float va = axis == 0 ? a.velocity.x :
                             axis == 1 ? a.velocity.y : a.velocity.z;
            const float vb = axis == 0 ? b.velocity.x :
                             axis == 1 ? b.velocity.y : b.velocity.z;
            const float relative = (vb - va) * sign;

            if (relative < 0.0f) {
                const float e = std::min(a.restitution, b.restitution);
                const float impulse = -(1.0f + e) * relative / invTotal;
                if (axis == 0) {
                    a.velocity.x -= sign * impulse * invA;
                    b.velocity.x += sign * impulse * invB;
                } else if (axis == 1) {
                    a.velocity.y -= sign * impulse * invA;
                    b.velocity.y += sign * impulse * invB;
                } else {
                    a.velocity.z -= sign * impulse * invA;
                    b.velocity.z += sign * impulse * invB;
                }
            }

            if (axis == 1) {
                if (sign > 0.0f && !b.isStatic()) b.grounded = true;
                if (sign < 0.0f && !a.isStatic()) a.grounded = true;
            }
        }
    }
}

}
