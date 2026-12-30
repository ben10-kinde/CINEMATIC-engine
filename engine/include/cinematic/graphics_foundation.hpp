#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace cinematic::graphics {

struct Vec3 {
    float x{}, y{}, z{};
};

struct Color {
    float r{1}, g{1}, b{1}, a{1};
};

enum class ShaderStage {
    Vertex,
    Fragment,
    Compute
};

struct ShaderSource {
    ShaderStage stage{ShaderStage::Vertex};
    std::string source;
};

struct ShaderProgram {
    std::uint32_t id{};
    std::string name;
    std::vector<ShaderSource> stages;
    bool compiled{};
    std::string error;
};

class ShaderLibrary {
public:
    bool add(std::string name, std::vector<ShaderSource> stages);
    bool remove(const std::string& name);
    ShaderProgram* find(const std::string& name);
    const ShaderProgram* find(const std::string& name) const;
    bool validate(const std::string& name);
    std::size_t size() const { return programs_.size(); }

private:
    std::uint32_t nextId_{1};
    std::unordered_map<std::string, ShaderProgram> programs_;
};

struct PBRMaterial {
    std::string name;
    Color baseColor{};
    float metallic{};
    float roughness{0.5f};
    float ambientOcclusion{1.0f};
    Color emissive{0, 0, 0, 1};
    float normalStrength{1.0f};
    float opacity{1.0f};
    bool transparent{};
    bool doubleSided{};
};

class MaterialSystem {
public:
    bool add(std::uint32_t id, const PBRMaterial& material);
    bool update(std::uint32_t id, const PBRMaterial& material);
    bool remove(std::uint32_t id);
    PBRMaterial* find(std::uint32_t id);
    const PBRMaterial* find(std::uint32_t id) const;
    std::size_t size() const { return materials_.size(); }

private:
    static bool valid(const PBRMaterial& material);
    std::unordered_map<std::uint32_t, PBRMaterial> materials_;
};

enum class LightType {
    Directional,
    Point,
    Spot
};

struct Light {
    std::uint32_t id{};
    LightType type{LightType::Point};
    Vec3 position{};
    Vec3 direction{0, -1, 0};
    Color color{};
    float intensity{1.0f};
    float range{10.0f};
    float innerCone{20.0f};
    float outerCone{30.0f};
    bool enabled{true};
    bool castsShadows{};
};

class LightingSystem {
public:
    bool add(const Light& light);
    bool update(const Light& light);
    bool remove(std::uint32_t id);
    const Light* find(std::uint32_t id) const;
    std::vector<Light> activeLights() const;
    std::size_t size() const { return lights_.size(); }

private:
    std::unordered_map<std::uint32_t, Light> lights_;
};

struct ShadowSettings {
    bool enabled{true};
    unsigned mapResolution{1024};
    unsigned cascadeCount{4};
    float bias{0.001f};
    float normalBias{0.01f};
    float maximumDistance{100.0f};
    float splitLambda{0.65f};
};

class ShadowSystem {
public:
    bool configure(const ShadowSettings& settings);
    const ShadowSettings& settings() const { return settings_; }
    std::vector<float> cascadeSplits(float nearPlane, float farPlane) const;

private:
    ShadowSettings settings_{};
};

enum class PostEffectType {
    ToneMapping,
    Bloom,
    ColorGrading,
    Vignette,
    AmbientOcclusion,
    DepthOfField,
    MotionBlur
};

struct PostEffect {
    PostEffectType type{PostEffectType::ToneMapping};
    bool enabled{true};
    float intensity{1.0f};
    float parameter{1.0f};
};

class PostProcessPipeline {
public:
    bool add(const PostEffect& effect);
    bool setEnabled(PostEffectType type, bool enabled);
    bool remove(PostEffectType type);
    const std::vector<PostEffect>& effects() const { return effects_; }
    std::size_t activeCount() const;

private:
    std::vector<PostEffect> effects_;
};

enum class ResourceType {
    Buffer,
    Texture,
    Shader,
    Framebuffer,
    Mesh
};

struct GraphicsResource {
    std::uint32_t id{};
    ResourceType type{ResourceType::Buffer};
    std::string name;
    std::size_t bytes{};
    bool resident{};
};

class GraphicsResourceRegistry {
public:
    std::uint32_t create(ResourceType type, std::string name,
                         std::size_t bytes);
    bool markResident(std::uint32_t id, bool resident);
    bool erase(std::uint32_t id);
    const GraphicsResource* find(std::uint32_t id) const;
    std::size_t size() const { return resources_.size(); }
    std::size_t totalBytes() const;

private:
    std::uint32_t nextId_{1};
    std::unordered_map<std::uint32_t, GraphicsResource> resources_;
};

} // namespace cinematic::graphics
