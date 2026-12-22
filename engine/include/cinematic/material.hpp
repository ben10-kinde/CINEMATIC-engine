#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "cinematic/math.hpp"
namespace cinematic {
using MaterialId = std::uint32_t;
struct Material {
    MaterialId id{};
    std::string name{"Material"};
    Vec3 baseColor{0.8f,0.8f,0.8f};
    float roughness{0.65f};
    float metallic{0.0f};
    Vec3 emission{0.0f,0.0f,0.0f};
    float emissionStrength{0.0f};
};
class MaterialLibrary {
public:
    MaterialId create(std::string name, const Material& values = {});
    bool insert(MaterialId id, const Material& material);
    bool erase(MaterialId id);
    Material* find(MaterialId id);
    const Material* find(MaterialId id) const;
    bool update(MaterialId id, const Material& values);
    const std::vector<Material>& all() const { return materials_; }
private:
    MaterialId nextId_{1};
    std::vector<Material> materials_;
};
}
