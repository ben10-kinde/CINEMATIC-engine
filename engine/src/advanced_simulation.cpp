#include "cinematic/advanced_simulation.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cinematic::simulation {
namespace {

bool finite(float v) {
    return std::isfinite(v);
}

bool validVec(const Vec3& v) {
    return finite(v.x) && finite(v.y) && finite(v.z);
}

Vec3 normalized(const Vec3& v) {
    const float magnitude = length(v);
    if (magnitude < 1e-7f)
        return {1, 0, 0};
    return v * (1.0f / magnitude);
}

Vec3 cross(const Vec3& a, const Vec3& b) {
    return {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    };
}

float dot(const Vec3& a, const Vec3& b) {
    return a.x*b.x + a.y*b.y + a.z*b.z;
}

bool validShape(const CollisionShape& shape) {
    if (!validVec(shape.halfExtents) ||
        !finite(shape.radius) || shape.radius <= 0)
        return false;

    return shape.halfExtents.x > 0 &&
           shape.halfExtents.y > 0 &&
           shape.halfExtents.z > 0;
}

} // namespace

Vec3 Vec3::operator+(const Vec3& v) const {
    return {x + v.x, y + v.y, z + v.z};
}

Vec3 Vec3::operator-(const Vec3& v) const {
    return {x - v.x, y - v.y, z - v.z};
}

Vec3 Vec3::operator*(float s) const {
    return {x * s, y * s, z * s};
}

Vec3& Vec3::operator+=(const Vec3& v) {
    x += v.x;
    y += v.y;
    z += v.z;
    return *this;
}

float length(const Vec3& v) {
    return std::sqrt(dot(v, v));
}

bool PhysicsSimulation::addBody(const SimulationBody& body) {
    if (!body.id || !validVec(body.position) ||
        !validVec(body.velocity) || !validVec(body.force) ||
        !validShape(body.shape) ||
        !finite(body.inverseMass) || body.inverseMass < 0 ||
        !finite(body.restitution) ||
        body.restitution < 0 || body.restitution > 1 ||
        findBody(body.id))
        return false;

    bodies_.push_back(body);
    return true;
}

bool PhysicsSimulation::removeBody(std::uint32_t id) {
    auto it = std::find_if(
        bodies_.begin(), bodies_.end(),
        [id](const SimulationBody& b) { return b.id == id; });

    if (it == bodies_.end())
        return false;

    bodies_.erase(it);

    constraints_.erase(
        std::remove_if(
            constraints_.begin(), constraints_.end(),
            [id](const DistanceConstraint& c) {
                return c.first == id || c.second == id;
            }),
        constraints_.end());

    return true;
}

SimulationBody* PhysicsSimulation::findBody(std::uint32_t id) {
    auto it = std::find_if(
        bodies_.begin(), bodies_.end(),
        [id](const SimulationBody& b) { return b.id == id; });

    return it == bodies_.end() ? nullptr : &*it;
}

const SimulationBody* PhysicsSimulation::findBody(
    std::uint32_t id) const {
    auto it = std::find_if(
        bodies_.begin(), bodies_.end(),
        [id](const SimulationBody& b) { return b.id == id; });

    return it == bodies_.end() ? nullptr : &*it;
}

bool PhysicsSimulation::addConstraint(
    const DistanceConstraint& c) {
    if (c.first == c.second ||
        !findBody(c.first) || !findBody(c.second) ||
        !finite(c.restLength) || c.restLength < 0 ||
        !finite(c.stiffness) ||
        c.stiffness < 0 || c.stiffness > 1)
        return false;

    for (const auto& existing : constraints_) {
        if ((existing.first == c.first &&
             existing.second == c.second) ||
            (existing.first == c.second &&
             existing.second == c.first))
            return false;
    }

    constraints_.push_back(c);
    return true;
}

bool PhysicsSimulation::addJoint(const Joint& joint) {
    return joint.id != 0 &&
           finite(joint.damping) &&
           joint.damping >= 0 &&
           joint.damping <= 1 &&
           addConstraint(joint.constraint);
}

bool PhysicsSimulation::removeConstraint(
    std::uint32_t first, std::uint32_t second) {
    auto it = std::find_if(
        constraints_.begin(), constraints_.end(),
        [&](const DistanceConstraint& c) {
            return (c.first == first && c.second == second) ||
                   (c.first == second && c.second == first);
        });

    if (it == constraints_.end())
        return false;

    constraints_.erase(it);
    return true;
}

void PhysicsSimulation::setGravity(const Vec3& gravity) {
    if (validVec(gravity))
        gravity_ = gravity;
}

void PhysicsSimulation::setSolverIterations(unsigned iterations) {
    solverIterations_ = std::clamp(iterations, 1u, 32u);
}

void PhysicsSimulation::solveConstraints() {
    for (auto& c : constraints_) {
        if (!c.enabled)
            continue;

        auto* a = findBody(c.first);
        auto* b = findBody(c.second);
        if (!a || !b || !a->enabled || !b->enabled)
            continue;

        const Vec3 delta = b->position - a->position;
        const float distance = length(delta);
        if (distance < 1e-7f)
            continue;

        const float total = a->inverseMass + b->inverseMass;
        if (total <= 0)
            continue;

        const Vec3 correction =
            delta * ((distance - c.restLength) *
                     c.stiffness / distance);

        a->position += correction *
            (a->inverseMass / total);
        b->position += correction *
            (-b->inverseMass / total);
    }
}

unsigned PhysicsSimulation::solveCollisions() {
    unsigned contacts = 0;

    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        for (std::size_t j = i + 1; j < bodies_.size(); ++j) {
            auto& a = bodies_[i];
            auto& b = bodies_[j];

            if (!a.enabled || !b.enabled ||
                (a.inverseMass == 0 && b.inverseMass == 0))
                continue;

            const bool sphereA =
                a.shape.type == CollisionShapeType::Sphere;
            const bool sphereB =
                b.shape.type == CollisionShapeType::Sphere;

            if (sphereA && sphereB) {
                Vec3 delta = b.position - a.position;
                float distance = length(delta);
                const float penetration =
                    a.shape.radius + b.shape.radius - distance;

                if (penetration <= 0)
                    continue;

                if (distance < 1e-7f) {
                    delta = {1, 0, 0};
                    distance = 1;
                }

                const float total =
                    a.inverseMass + b.inverseMass;
                const Vec3 correction =
                    delta * (penetration / distance);

                a.position += correction *
                    (-a.inverseMass / total);
                b.position += correction *
                    (b.inverseMass / total);

                ++contacts;
            } else {
                const Vec3 ah = sphereA
                    ? Vec3{a.shape.radius, a.shape.radius,
                           a.shape.radius}
                    : a.shape.halfExtents;

                const Vec3 bh = sphereB
                    ? Vec3{b.shape.radius, b.shape.radius,
                           b.shape.radius}
                    : b.shape.halfExtents;

                const Vec3 delta = b.position - a.position;
                const float px = ah.x + bh.x - std::fabs(delta.x);
                const float py = ah.y + bh.y - std::fabs(delta.y);
                const float pz = ah.z + bh.z - std::fabs(delta.z);

                if (px <= 0 || py <= 0 || pz <= 0)
                    continue;

                const float total =
                    a.inverseMass + b.inverseMass;

                Vec3 correction{};
                if (px <= py && px <= pz)
                    correction = {delta.x < 0 ? -px : px, 0, 0};
                else if (py <= pz)
                    correction = {0, delta.y < 0 ? -py : py, 0};
                else
                    correction = {0, 0, delta.z < 0 ? -pz : pz};

                a.position += correction *
                    (-a.inverseMass / total);
                b.position += correction *
                    (b.inverseMass / total);

                ++contacts;
            }
        }
    }

    return contacts;
}

unsigned PhysicsSimulation::step(float dt) {
    if (!finite(dt) || dt <= 0 || dt > 0.1f)
        return 0;

    for (auto& body : bodies_) {
        if (!body.enabled || body.inverseMass <= 0)
            continue;

        body.velocity +=
            (gravity_ + body.force * body.inverseMass) * dt;
        body.position += body.velocity * dt;
        body.force = {};
    }

    unsigned contacts = 0;
    for (unsigned i = 0; i < solverIterations_; ++i) {
        solveConstraints();
        contacts += solveCollisions();
    }

    return contacts;
}

SimulationController::SimulationController(float fixedStep) {
    if (finite(fixedStep) && fixedStep > 0 && fixedStep <= 0.1f)
        fixedStep_ = fixedStep;
    else
        fixedStep_ = 1.0f / 60.0f;
}

void SimulationController::setTimeScale(float scale) {
    if (finite(scale) && scale >= 0 && scale <= 10)
        timeScale_ = scale;
}

void SimulationController::reset() {
    accumulator_ = 0;
    simulatedTime_ = 0;
    paused_ = false;
}

unsigned SimulationController::update(
    float dt, PhysicsSimulation& simulation) {
    if (paused_ || !finite(dt) || dt < 0)
        return 0;

    accumulator_ += std::min(dt, 0.25f) * timeScale_;

    unsigned steps = 0;
    while (accumulator_ >= fixedStep_ &&
           steps < maxSubsteps_) {
        simulation.step(fixedStep_);
        accumulator_ -= fixedStep_;
        simulatedTime_ += fixedStep_;
        ++steps;
    }

    if (steps == maxSubsteps_)
        accumulator_ = std::fmod(accumulator_, fixedStep_);

    return steps;
}

float SimulationController::interpolationAlpha() const {
    return fixedStep_ > 0 ? accumulator_ / fixedStep_ : 0;
}

AnimationPose AnimationBlender::blend(
    const AnimationPose& a,
    const AnimationPose& b,
    float weight) {
    weight = std::clamp(weight, 0.0f, 1.0f);

    auto mix = [weight](const Vec3& x, const Vec3& y) {
        return x * (1.0f - weight) + y * weight;
    };

    return {
        mix(a.position, b.position),
        mix(a.rotation, b.rotation),
        mix(a.scale, b.scale)
    };
}

AnimationPose AnimationBlender::blendMany(
    const std::vector<AnimationPose>& poses,
    const std::vector<float>& weights) {
    AnimationPose result;
    result.scale = {};

    if (poses.empty() || poses.size() != weights.size())
        return {};

    float total = 0;

    for (std::size_t i = 0; i < poses.size(); ++i) {
        if (!finite(weights[i]) || weights[i] < 0)
            return {};

        result.position += poses[i].position * weights[i];
        result.rotation += poses[i].rotation * weights[i];
        result.scale += poses[i].scale * weights[i];
        total += weights[i];
    }

    if (total <= 1e-7f)
        return {};

    result.position = result.position * (1.0f / total);
    result.rotation = result.rotation * (1.0f / total);
    result.scale = result.scale * (1.0f / total);

    return result;
}

IKResult TwoBoneIK::solve(
    const Vec3& root,
    const Vec3& target,
    float l1,
    float l2,
    bool bendPositive) {
    IKResult result;
    result.root = root;
    result.end = target;

    if (!validVec(root) || !validVec(target) ||
        !finite(l1) || !finite(l2) || l1 <= 0 || l2 <= 0)
        return result;

    Vec3 delta = target - root;
    float distance = length(delta);

    if (distance < 1e-7f) {
        delta = {1, 0, 0};
        distance = 1e-7f;
    }

    const float minimum = std::fabs(l1 - l2);
    const float maximum = l1 + l2;
    result.reachable =
        distance >= minimum - 1e-5f &&
        distance <= maximum + 1e-5f;

    const Vec3 direction = normalized(delta);
    const float clampedDistance =
        std::clamp(distance, minimum + 1e-6f, maximum - 1e-6f);

    result.end = root + direction * clampedDistance;

    const float along =
        (l1*l1 - l2*l2 + clampedDistance*clampedDistance) /
        (2.0f * clampedDistance);

    const float height = std::sqrt(std::max(
        0.0f, l1*l1 - along*along));

    Vec3 perpendicular = cross(direction, {0, 0, 1});
    if (length(perpendicular) < 1e-5f)
        perpendicular = cross(direction, {0, 1, 0});

    perpendicular = normalized(perpendicular);
    if (!bendPositive)
        perpendicular = perpendicular * -1.0f;

    result.joint =
        root + direction * along + perpendicular * height;

    return result;
}

namespace {
bool validPose(const AnimationPose& p) {
    return validVec(p.position) && validVec(p.rotation) && validVec(p.scale);
}
Vec3 lerpVec(const Vec3& a,const Vec3& b,float w) {
    return a*(1.0f-w)+b*w;
}
}
bool PoseConstraintStack::add(const PoseConstraint& c) {
    if (!validPose(c.target) || !validVec(c.minimum) || !validVec(c.maximum) ||
        !finite(c.weight) || c.weight<0.0f || c.weight>1.0f ||
        c.minimum.x>c.maximum.x || c.minimum.y>c.maximum.y ||
        c.minimum.z>c.maximum.z) return false;
    constraints_.push_back(c);
    return true;
}
bool PoseConstraintStack::setEnabled(std::size_t index,bool enabled) {
    if(index>=constraints_.size()) return false;
    constraints_[index].enabled=enabled; return true;
}
bool PoseConstraintStack::remove(std::size_t index) {
    if(index>=constraints_.size()) return false;
    constraints_.erase(constraints_.begin()+static_cast<std::ptrdiff_t>(index));
    return true;
}
bool PoseConstraintStack::evaluate(const AnimationPose& input,AnimationPose& output) const {
    if(!validPose(input)) return false;
    AnimationPose result=input;
    for(const auto& c:constraints_) {
        if(!c.enabled || c.weight<=0.0f) continue;
        switch(c.type) {
        case PoseConstraintType::CopyPosition:
            result.position=lerpVec(result.position,c.target.position,c.weight); break;
        case PoseConstraintType::CopyRotation:
            result.rotation=lerpVec(result.rotation,c.target.rotation,c.weight); break;
        case PoseConstraintType::CopyScale:
            result.scale=lerpVec(result.scale,c.target.scale,c.weight); break;
        case PoseConstraintType::LimitPosition: {
            Vec3 v{std::clamp(result.position.x,c.minimum.x,c.maximum.x),
                   std::clamp(result.position.y,c.minimum.y,c.maximum.y),
                   std::clamp(result.position.z,c.minimum.z,c.maximum.z)};
            result.position=lerpVec(result.position,v,c.weight); break;
        }
        case PoseConstraintType::LimitRotation: {
            Vec3 v{std::clamp(result.rotation.x,c.minimum.x,c.maximum.x),
                   std::clamp(result.rotation.y,c.minimum.y,c.maximum.y),
                   std::clamp(result.rotation.z,c.minimum.z,c.maximum.z)};
            result.rotation=lerpVec(result.rotation,v,c.weight); break;
        }
        case PoseConstraintType::LimitScale: {
            Vec3 v{std::clamp(result.scale.x,c.minimum.x,c.maximum.x),
                   std::clamp(result.scale.y,c.minimum.y,c.maximum.y),
                   std::clamp(result.scale.z,c.minimum.z,c.maximum.z)};
            result.scale=lerpVec(result.scale,v,c.weight); break;
        }
        }
    }
    if(!validPose(result)) return false;
    output=result; return true;
}

bool FacialAnimationRig::addChannel(
    const std::string& name, float minimum, float maximum) {
    if (name.empty() || !finite(minimum) ||
        !finite(maximum) || minimum > maximum ||
        find(name))
        return false;

    channels_.push_back({name, minimum, minimum, maximum});
    return true;
}

bool FacialAnimationRig::setWeight(
    const std::string& name, float weight) {
    if (!finite(weight))
        return false;

    for (auto& channel : channels_) {
        if (channel.name == name) {
            channel.weight = std::clamp(
                weight, channel.minimum, channel.maximum);
            return true;
        }
    }

    return false;
}

bool FacialAnimationRig::setWeights(
    const std::unordered_map<std::string, float>& weights) {
    for (const auto& entry : weights) {
        if (!find(entry.first) || !finite(entry.second))
            return false;
    }

    for (const auto& entry : weights)
        setWeight(entry.first, entry.second);

    return true;
}

bool FacialAnimationRig::removeChannel(
    const std::string& name) {
    auto it = std::find_if(
        channels_.begin(), channels_.end(),
        [&](const FacialChannel& c) {
            return c.name == name;
        });

    if (it == channels_.end())
        return false;

    channels_.erase(it);
    return true;
}

const FacialChannel* FacialAnimationRig::find(
    const std::string& name) const {
    auto it = std::find_if(
        channels_.begin(), channels_.end(),
        [&](const FacialChannel& c) {
            return c.name == name;
        });

    return it == channels_.end() ? nullptr : &*it;
}

void FacialAnimationRig::clear() {
    channels_.clear();
}

} // namespace cinematic::simulation
