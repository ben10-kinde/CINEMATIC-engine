#include "cinematic/physics.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cinematic {

namespace {

bool finite(float v) { return std::isfinite(v); }

bool valid(const PhysicsVec3& v) {
    return finite(v.x) && finite(v.y) && finite(v.z);
}

float dot(const PhysicsVec3& a, const PhysicsVec3& b) {
    return a.x*b.x + a.y*b.y + a.z*b.z;
}

float component(const PhysicsVec3& v, int axis) {
    return axis == 0 ? v.x : axis == 1 ? v.y : v.z;
}

void setComponent(PhysicsVec3& v, int axis, float value) {
    if (axis == 0) v.x = value;
    else if (axis == 1) v.y = value;
    else v.z = value;
}

}

PhysicsVec3 PhysicsVec3::operator+(const PhysicsVec3& v) const {
    return {x+v.x, y+v.y, z+v.z};
}

PhysicsVec3 PhysicsVec3::operator-(const PhysicsVec3& v) const {
    return {x-v.x, y-v.y, z-v.z};
}

PhysicsVec3 PhysicsVec3::operator*(float s) const {
    return {x*s, y*s, z*s};
}

PhysicsVec3& PhysicsVec3::operator+=(const PhysicsVec3& v) {
    x += v.x; y += v.y; z += v.z;
    return *this;
}

PhysicsWorld::PhysicsWorld(const PhysicsSettings& settings)
    : settings_(settings) {
    if (!valid(settings_.gravity)) settings_.gravity = {0, -9.81f, 0};
    if (!finite(settings_.fixedTimeStep) || settings_.fixedTimeStep <= 0)
        settings_.fixedTimeStep = 1.0f / 60.0f;
    settings_.solverIterations = std::max(1u, settings_.solverIterations);
    settings_.maxSubsteps = std::max(1u, settings_.maxSubsteps);
}

std::uint32_t PhysicsWorld::addBody(const RigidBody& body) {
    if (!valid(body.position) || !valid(body.velocity) ||
        !valid(body.halfExtents) || body.halfExtents.x <= 0 ||
        body.halfExtents.y <= 0 || body.halfExtents.z <= 0 ||
        !finite(body.mass) || body.mass < 0 ||
        !finite(body.restitution) || body.restitution < 0 ||
        body.restitution > 1 || nextId_ == 0)
        return 0;

    RigidBody copy = body;
    copy.id = nextId_++;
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
    for (auto& body : bodies_) if (body.id == id) return &body;
    return nullptr;
}

const RigidBody* PhysicsWorld::findBody(std::uint32_t id) const {
    for (const auto& body : bodies_) if (body.id == id) return &body;
    return nullptr;
}

bool PhysicsWorld::setVelocity(std::uint32_t id, const PhysicsVec3& velocity) {
    auto* body = findBody(id);
    if (!body || !valid(velocity) || body->isStatic()) return false;
    body->velocity = velocity;
    return true;
}

bool PhysicsWorld::setPosition(std::uint32_t id, const PhysicsVec3& position) {
    auto* body = findBody(id);
    if (!body || !valid(position)) return false;
    body->position = position;
    return true;
}

void PhysicsWorld::setGravity(const PhysicsVec3& gravity) {
    if (valid(gravity)) settings_.gravity = gravity;
}

void PhysicsWorld::step(float deltaTime) {
    collisionCount_ = 0;
    if (!finite(deltaTime) || deltaTime <= 0) return;

    accumulator_ += std::min(deltaTime, 0.25f);
    unsigned steps = 0;
    while (accumulator_ >= settings_.fixedTimeStep &&
           steps < settings_.maxSubsteps) {
        simulate(settings_.fixedTimeStep);
        accumulator_ -= settings_.fixedTimeStep;
        simulatedTime_ += settings_.fixedTimeStep;
        ++steps;
    }

    if (steps == settings_.maxSubsteps)
        accumulator_ = std::min(accumulator_, settings_.fixedTimeStep);
}

void PhysicsWorld::simulate(float dt) {
    for (auto& body : bodies_) {
        body.grounded = false;
        if (!body.enabled || body.isStatic()) continue;
        body.velocity += settings_.gravity * dt;
        body.position += body.velocity * dt;
    }

    for (unsigned i = 0; i < settings_.solverIterations; ++i)
        solveCollisions();
}

void PhysicsWorld::solveCollisions() {
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        auto& a = bodies_[i];
        if (!a.enabled) continue;

        for (std::size_t j = i + 1; j < bodies_.size(); ++j) {
            auto& b = bodies_[j];
            if (!b.enabled || (a.isStatic() && b.isStatic())) continue;

            PhysicsVec3 delta = b.position - a.position;
            PhysicsVec3 overlap{
                a.halfExtents.x + b.halfExtents.x - std::fabs(delta.x),
                a.halfExtents.y + b.halfExtents.y - std::fabs(delta.y),
                a.halfExtents.z + b.halfExtents.z - std::fabs(delta.z)
            };

            if (overlap.x <= 0 || overlap.y <= 0 || overlap.z <= 0)
                continue;

            ++collisionCount_;

            int axis = overlap.x < overlap.y ? 0 : 1;
            if (component(overlap, 2) < component(overlap, axis)) axis = 2;

            float sign = component(delta, axis) >= 0 ? 1.0f : -1.0f;
            float penetration = component(overlap, axis);
            float invA = a.isStatic() ? 0.0f : 1.0f / a.mass;
            float invB = b.isStatic() ? 0.0f : 1.0f / b.mass;
            float invTotal = invA + invB;
            if (invTotal <= 0) continue;

            PhysicsVec3 correction{};
            setComponent(correction, axis, sign * penetration / invTotal);
            a.position += correction * (-invA);
            b.position += correction * invB;

            PhysicsVec3 normal{};
            setComponent(normal, axis, sign);
            float relative = dot(b.velocity - a.velocity, normal);

            if (relative < 0) {
                float restitution = std::min(a.restitution, b.restitution);
                float impulse = -(1.0f + restitution) * relative / invTotal;
                PhysicsVec3 change = normal * impulse;
                a.velocity += change * (-invA);
                b.velocity += change * invB;
            }

            if (axis == 1) {
                if (sign > 0 && !a.isStatic()) a.grounded = true;
                if (sign < 0 && !b.isStatic()) b.grounded = true;
            }
        }
    }
}

void PhysicsWorld::clear() {
    bodies_.clear();
    nextId_ = 1;
    accumulator_ = 0;
    simulatedTime_ = 0;
    collisionCount_ = 0;
}

}
