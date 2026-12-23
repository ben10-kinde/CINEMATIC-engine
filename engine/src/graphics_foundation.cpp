#include "cinematic/graphics_foundation.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cinematic::graphics {
namespace {

bool finite(float value) {
    return std::isfinite(value);
}

bool validColor(const Color& c) {
    return finite(c.r) && finite(c.g) &&
           finite(c.b) && finite(c.a);
}

bool validVec(const Vec3& v) {
    return finite(v.x) && finite(v.y) && finite(v.z);
}

bool validLight(const Light& light) {
    return light.id != 0 &&
           validVec(light.position) &&
           validVec(light.direction) &&
           validColor(light.color) &&
           finite(light.intensity) && light.intensity >= 0 &&
           finite(light.range) && light.range > 0 &&
           finite(light.innerCone) &&
           finite(light.outerCone) &&
           light.innerCone >= 0 &&
           light.outerCone >= light.innerCone &&
           light.outerCone <= 180;
}

} // namespace

bool ShaderLibrary::add(
    std::string name,
    std::vector<ShaderSource> stages) {

    if (name.empty() || stages.empty() || programs_.count(name))
        return false;

    ShaderProgram program;
    program.id = nextId_++;
    program.name = name;
    program.stages = std::move(stages);

    programs_.emplace(name, std::move(program));
    return true;
}

bool ShaderLibrary::remove(const std::string& name) {
    return programs_.erase(name) != 0;
}

ShaderProgram* ShaderLibrary::find(const std::string& name) {
    auto it = programs_.find(name);
    return it == programs_.end() ? nullptr : &it->second;
}

const ShaderProgram* ShaderLibrary::find(
    const std::string& name) const {
    auto it = programs_.find(name);
    return it == programs_.end() ? nullptr : &it->second;
}

bool ShaderLibrary::validate(const std::string& name) {
    auto* program = find(name);
    if (!program)
        return false;

    bool vertex = false;
    bool fragment = false;

    for (const auto& stage : program->stages) {
        if (stage.source.empty() ||
            stage.source.find("void main") == std::string::npos) {
            program->compiled = false;
            program->error = "Missing shader source or main function";
            return false;
        }

        if (stage.stage == ShaderStage::Vertex)
            vertex = true;
        if (stage.stage == ShaderStage::Fragment)
            fragment = true;
    }

    if (!vertex || !fragment) {
        program->compiled = false;
        program->error = "Graphics program requires vertex and fragment stages";
        return false;
    }

    program->compiled = true;
    program->error.clear();
    return true;
}

bool MaterialSystem::valid(const PBRMaterial& m) {
    return !m.name.empty() &&
           validColor(m.baseColor) &&
           validColor(m.emissive) &&
           finite(m.metallic) &&
           finite(m.roughness) &&
           finite(m.ambientOcclusion) &&
           finite(m.normalStrength) &&
           finite(m.opacity) &&
           m.metallic >= 0 && m.metallic <= 1 &&
           m.roughness >= 0 && m.roughness <= 1 &&
           m.ambientOcclusion >= 0 && m.ambientOcclusion <= 1 &&
           m.normalStrength >= 0 &&
           m.opacity >= 0 && m.opacity <= 1;
}

bool MaterialSystem::add(
    std::uint32_t id, const PBRMaterial& material) {
    if (!id || !valid(material) || materials_.count(id))
        return false;

    materials_.emplace(id, material);
    return true;
}

bool MaterialSystem::update(
    std::uint32_t id, const PBRMaterial& material) {
    if (!valid(material))
        return false;

    auto it = materials_.find(id);
    if (it == materials_.end())
        return false;

    it->second = material;
    return true;
}

bool MaterialSystem::remove(std::uint32_t id) {
    return materials_.erase(id) != 0;
}

PBRMaterial* MaterialSystem::find(std::uint32_t id) {
    auto it = materials_.find(id);
    return it == materials_.end() ? nullptr : &it->second;
}

const PBRMaterial* MaterialSystem::find(std::uint32_t id) const {
    auto it = materials_.find(id);
    return it == materials_.end() ? nullptr : &it->second;
}

bool LightingSystem::add(const Light& light) {
    if (!validLight(light) || lights_.count(light.id))
        return false;

    lights_.emplace(light.id, light);
    return true;
}

bool LightingSystem::update(const Light& light) {
    if (!validLight(light))
        return false;

    auto it = lights_.find(light.id);
    if (it == lights_.end())
        return false;

    it->second = light;
    return true;
}

bool LightingSystem::remove(std::uint32_t id) {
    return lights_.erase(id) != 0;
}

const Light* LightingSystem::find(std::uint32_t id) const {
    auto it = lights_.find(id);
    return it == lights_.end() ? nullptr : &it->second;
}

std::vector<Light> LightingSystem::activeLights() const {
    std::vector<Light> result;
    for (const auto& entry : lights_) {
        if (entry.second.enabled)
            result.push_back(entry.second);
    }
    std::sort(result.begin(), result.end(),
        [](const Light& a, const Light& b) {
            return a.id < b.id;
        });
    return result;
}

bool ShadowSystem::configure(const ShadowSettings& s) {
    if (s.mapResolution < 128 ||
        s.mapResolution > 16384 ||
        s.cascadeCount < 1 ||
        s.cascadeCount > 8 ||
        !finite(s.bias) || s.bias < 0 ||
        !finite(s.normalBias) || s.normalBias < 0 ||
        !finite(s.maximumDistance) || s.maximumDistance <= 0 ||
        !finite(s.splitLambda) ||
        s.splitLambda < 0 || s.splitLambda > 1) {
        return false;
    }

    settings_ = s;
    return true;
}

std::vector<float> ShadowSystem::cascadeSplits(
    float nearPlane, float farPlane) const {

    std::vector<float> result;
    if (!finite(nearPlane) || !finite(farPlane) ||
        nearPlane <= 0 || farPlane <= nearPlane)
        return result;

    farPlane = std::min(farPlane, settings_.maximumDistance);

    for (unsigned i = 1; i <= settings_.cascadeCount; ++i) {
        const float p = static_cast<float>(i) /
                        static_cast<float>(settings_.cascadeCount);

        const float logarithmic =
            nearPlane * std::pow(farPlane / nearPlane, p);
        const float uniform =
            nearPlane + (farPlane - nearPlane) * p;

        result.push_back(
            settings_.splitLambda * logarithmic +
            (1.0f - settings_.splitLambda) * uniform);
    }

    return result;
}

bool PostProcessPipeline::add(const PostEffect& effect) {
    if (!finite(effect.intensity) ||
        !finite(effect.parameter) ||
        effect.intensity < 0)
        return false;

    auto it = std::find_if(
        effects_.begin(), effects_.end(),
        [&](const PostEffect& e) { return e.type == effect.type; });

    if (it != effects_.end())
        return false;

    effects_.push_back(effect);
    return true;
}

bool PostProcessPipeline::setEnabled(
    PostEffectType type, bool enabled) {
    auto it = std::find_if(
        effects_.begin(), effects_.end(),
        [&](const PostEffect& e) { return e.type == type; });

    if (it == effects_.end())
        return false;

    it->enabled = enabled;
    return true;
}

bool PostProcessPipeline::remove(PostEffectType type) {
    auto it = std::find_if(
        effects_.begin(), effects_.end(),
        [&](const PostEffect& e) { return e.type == type; });

    if (it == effects_.end())
        return false;

    effects_.erase(it);
    return true;
}

std::size_t PostProcessPipeline::activeCount() const {
    return static_cast<std::size_t>(std::count_if(
        effects_.begin(), effects_.end(),
        [](const PostEffect& e) { return e.enabled; }));
}

std::uint32_t GraphicsResourceRegistry::create(
    ResourceType type, std::string name, std::size_t bytes) {
    if (name.empty())
        return 0;

    const std::uint32_t id = nextId_++;
    resources_.emplace(id, GraphicsResource{
        id, type, std::move(name), bytes, false
    });
    return id;
}

bool GraphicsResourceRegistry::markResident(
    std::uint32_t id, bool resident) {
    auto it = resources_.find(id);
    if (it == resources_.end())
        return false;

    it->second.resident = resident;
    return true;
}

bool GraphicsResourceRegistry::erase(std::uint32_t id) {
    return resources_.erase(id) != 0;
}

const GraphicsResource* GraphicsResourceRegistry::find(
    std::uint32_t id) const {
    auto it = resources_.find(id);
    return it == resources_.end() ? nullptr : &it->second;
}

std::size_t GraphicsResourceRegistry::totalBytes() const {
    std::size_t total = 0;
    for (const auto& entry : resources_)
        total += entry.second.bytes;
    return total;
}

} // namespace cinematic::graphics
