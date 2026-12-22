#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#include "cinematic/math.hpp"
namespace cinematic {
enum class LightType : std::uint8_t { Directional=0, Point=1, Spot=2 };
struct Light {
    std::string name{"Light"};
    LightType type{LightType::Directional};
    Vec3 position{0,2,0};
    Vec3 direction{-0.4f,-1.0f,-0.3f};
    Vec3 color{1,1,1};
    float intensity{1.0f};
    float range{10.0f};
    float innerConeRadians{0.35f};
    float outerConeRadians{0.65f};
    bool enabled{true};
};
class LightingRig {
public:
    bool add(const Light& light) { if(lights_.size()>=16) return false; lights_.push_back(light); return true; }
    bool remove(std::size_t index) { if(index>=lights_.size()) return false; lights_.erase(lights_.begin()+static_cast<std::ptrdiff_t>(index)); return true; }
    Light* at(std::size_t index) { return index<lights_.size()?&lights_[index]:nullptr; }
    const Light* at(std::size_t index) const { return index<lights_.size()?&lights_[index]:nullptr; }
    std::size_t size() const { return lights_.size(); }
    const std::vector<Light>& all() const { return lights_; }
    Vec3 ambient{0.22f,0.22f,0.25f};
private:
    std::vector<Light> lights_;
};
}
