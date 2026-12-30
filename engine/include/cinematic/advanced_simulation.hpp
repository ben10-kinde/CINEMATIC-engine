#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace cinematic::simulation {

struct Vec3 {
    float x{}, y{}, z{};

    Vec3 operator+(const Vec3& v) const;
    Vec3 operator-(const Vec3& v) const;
    Vec3 operator*(float s) const;
    Vec3& operator+=(const Vec3& v);
};

float length(const Vec3& v);

enum class CollisionShapeType {
    Sphere,
    Box
};

struct CollisionShape {
    CollisionShapeType type{CollisionShapeType::Sphere};
    Vec3 halfExtents{0.5f, 0.5f, 0.5f};
    float radius{0.5f};
};

struct SimulationBody {
    std::uint32_t id{};
    Vec3 position{};
    Vec3 velocity{};
    Vec3 force{};
    CollisionShape shape{};
    float inverseMass{1.0f};
    float restitution{0.1f};
    bool enabled{true};
};

struct DistanceConstraint {
    std::uint32_t first{};
    std::uint32_t second{};
    float restLength{1.0f};
    float stiffness{1.0f};
    bool enabled{true};
};

struct Joint {
    std::uint32_t id{};
    DistanceConstraint constraint{};
    float damping{0.1f};
};

class PhysicsSimulation {
public:
    bool addBody(const SimulationBody& body);
    bool removeBody(std::uint32_t id);
    SimulationBody* findBody(std::uint32_t id);
    const SimulationBody* findBody(std::uint32_t id) const;

    bool addConstraint(const DistanceConstraint& constraint);
    bool addJoint(const Joint& joint);
    bool removeConstraint(std::uint32_t first, std::uint32_t second);

    void setGravity(const Vec3& gravity);
    void setSolverIterations(unsigned iterations);
    unsigned step(float deltaSeconds);

    const std::vector<SimulationBody>& bodies() const {
        return bodies_;
    }

    const std::vector<DistanceConstraint>& constraints() const {
        return constraints_;
    }

private:
    void solveConstraints();
    unsigned solveCollisions();

    Vec3 gravity_{0.0f, -9.81f, 0.0f};
    unsigned solverIterations_{4};
    std::vector<SimulationBody> bodies_;
    std::vector<DistanceConstraint> constraints_;
};

class SimulationController {
public:
    explicit SimulationController(float fixedStep = 1.0f / 60.0f);

    void setPaused(bool paused) { paused_ = paused; }
    bool paused() const { return paused_; }

    void setTimeScale(float scale);
    float timeScale() const { return timeScale_; }

    void reset();
    unsigned update(float deltaSeconds, PhysicsSimulation& simulation);

    float simulatedTime() const { return simulatedTime_; }
    float interpolationAlpha() const;

private:
    float fixedStep_{};
    float accumulator_{};
    float simulatedTime_{};
    float timeScale_{1.0f};
    unsigned maxSubsteps_{8};
    bool paused_{};
};

struct AnimationPose {
    Vec3 position{};
    Vec3 rotation{};
    Vec3 scale{1.0f, 1.0f, 1.0f};
};

class AnimationBlender {
public:
    static AnimationPose blend(
        const AnimationPose& a,
        const AnimationPose& b,
        float weight);

    static AnimationPose blendMany(
        const std::vector<AnimationPose>& poses,
        const std::vector<float>& weights);
};

struct IKResult {
    Vec3 root{};
    Vec3 joint{};
    Vec3 end{};
    bool reachable{};
};

class TwoBoneIK {
public:
    static IKResult solve(
        const Vec3& root,
        const Vec3& target,
        float firstLength,
        float secondLength,
        bool bendPositive = true);
};

struct FacialChannel {
    std::string name;
    float weight{};
    float minimum{};
    float maximum{1.0f};
};

enum class PoseConstraintType {
    CopyPosition, CopyRotation, CopyScale,
    LimitPosition, LimitRotation, LimitScale
};

struct PoseConstraint {
    PoseConstraintType type{PoseConstraintType::CopyPosition};
    AnimationPose target{};
    Vec3 minimum{-1.0e6f,-1.0e6f,-1.0e6f};
    Vec3 maximum{1.0e6f,1.0e6f,1.0e6f};
    float weight{1.0f};
    bool enabled{true};
};

// Deterministic, ordered pose constraints. Copy constraints blend toward a
// target pose; limit constraints clamp each component before blending.
class PoseConstraintStack {
public:
    bool add(const PoseConstraint& constraint);
    bool setEnabled(std::size_t index, bool enabled);
    bool remove(std::size_t index);
    bool evaluate(const AnimationPose& input, AnimationPose& output) const;
    const std::vector<PoseConstraint>& constraints() const { return constraints_; }
    void clear() { constraints_.clear(); }
private:
    std::vector<PoseConstraint> constraints_;
};

class FacialAnimationRig {
public:
    bool addChannel(const std::string& name,
                    float minimum = 0.0f,
                    float maximum = 1.0f);

    bool setWeight(const std::string& name, float weight);
    bool setWeights(
        const std::unordered_map<std::string, float>& weights);

    bool removeChannel(const std::string& name);

    const FacialChannel* find(const std::string& name) const;
    const std::vector<FacialChannel>& channels() const {
        return channels_;
    }

    void clear();

private:
    std::vector<FacialChannel> channels_;
};

} // namespace cinematic::simulation
