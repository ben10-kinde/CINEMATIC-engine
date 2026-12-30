#include "cinematic/material.hpp"
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <utility>
namespace cinematic {
MaterialId MaterialLibrary::create(std::string name, const Material& values) {
    Material m=values; m.id=nextId_++; m.name=std::move(name);
    m.roughness=std::clamp(m.roughness,0.02f,1.0f); m.metallic=std::clamp(m.metallic,0.0f,1.0f);
    m.emissionStrength=std::max(0.0f,m.emissionStrength); materials_.push_back(std::move(m)); return materials_.back().id;
}

bool MaterialLibrary::insert(MaterialId id, const Material& values) {
    if (id == 0) return false;

    auto finite = [](float v) { return std::isfinite(v); };

    if (!finite(values.baseColor.x) ||
        !finite(values.baseColor.y) ||
        !finite(values.baseColor.z) ||
        !finite(values.roughness) ||
        !finite(values.metallic) ||
        !finite(values.emission.x) ||
        !finite(values.emission.y) ||
        !finite(values.emission.z) ||
        !finite(values.emissionStrength))
        return false;

    if (find(id)) return false;

    Material m = values;
    m.id = id;
    m.roughness = std::clamp(m.roughness, 0.02f, 1.0f);
    m.metallic = std::clamp(m.metallic, 0.0f, 1.0f);
    m.emissionStrength = std::max(0.0f, m.emissionStrength);

    materials_.push_back(std::move(m));

    if (id >= nextId_) {
        nextId_ = (id == UINT32_MAX) ? 0 : id + 1;
    }

    return true;
}

bool MaterialLibrary::erase(MaterialId id) { auto it=std::find_if(materials_.begin(),materials_.end(),[&](const Material& m){return m.id==id;}); if(it==materials_.end()) return false; materials_.erase(it); return true; }
Material* MaterialLibrary::find(MaterialId id) { for(auto& m:materials_) if(m.id==id) return &m; return nullptr; }
const Material* MaterialLibrary::find(MaterialId id) const { for(const auto& m:materials_) if(m.id==id) return &m; return nullptr; }
bool MaterialLibrary::update(MaterialId id,const Material& values) { auto* m=find(id); if(!m) return false; const auto keep=m->id; *m=values; m->id=keep; m->roughness=std::clamp(m->roughness,0.02f,1.0f); m->metallic=std::clamp(m->metallic,0.0f,1.0f); m->emissionStrength=std::max(0.0f,m->emissionStrength); return true; }
}
