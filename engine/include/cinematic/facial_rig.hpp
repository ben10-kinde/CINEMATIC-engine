#pragma once

#include "cinematic/mesh.hpp"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace cinematic {

struct FacialShape {
    std::string name;
    std::vector<Vec3> positionDeltas;
    float weight{0.0f};
    float minimumWeight{0.0f};
    float maximumWeight{1.0f};
};

struct FacialControlKeyframe {
    std::string control;
    float time{};
    float value{};
};

struct FacialControlBinding {
    std::string control;
    std::string shape;
    float scale{1.0f};
    float bias{0.0f};
};

class FacialRig {
public:
    bool initialize(const Mesh& bindMesh);
    bool addShape(const std::string& name);
    bool removeShape(const std::string& name);
    bool renameShape(const std::string& oldName, const std::string& newName);
    bool setShapeRange(const std::string& name, float minimum, float maximum);
    bool setShapeWeight(const std::string& name, float weight);
    bool setVertexDelta(const std::string& shape, std::uint32_t vertex,
                        const Vec3& delta);
    bool bindControl(const std::string& control, const std::string& shape,
                     float scale = 1.0f, float bias = 0.0f);
    bool setControl(const std::string& control, float value);
    bool addControlKeyframe(const std::string& control, float time, float value);
    bool sampleControl(const std::string& control, float time, float& value) const;
    bool evaluateControlsAtTime(float time);
    std::size_t keyframeCount(const std::string& control) const;
    bool hasKeyframes() const { return !keyframes_.empty(); }
    bool evaluate(Mesh& output) const;
    bool valid() const;

    const std::vector<FacialShape>& shapes() const { return shapes_; }
    const std::vector<FacialControlBinding>& bindings() const { return bindings_; }
    float controlValue(const std::string& control) const;

private:
    FacialShape* findShape(const std::string& name);
    const FacialShape* findShape(const std::string& name) const;

    Mesh bindMesh_;
    std::vector<FacialShape> shapes_;
    std::vector<FacialControlBinding> bindings_;
    std::vector<std::pair<std::string, float>> controls_;
    std::vector<FacialControlKeyframe> keyframes_;
};

} // namespace cinematic
