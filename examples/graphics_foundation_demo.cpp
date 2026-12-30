#include "cinematic/graphics_foundation.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

using namespace cinematic::graphics;

int main() {
    ShaderLibrary shaders;

    assert(shaders.add("basic", {
        {ShaderStage::Vertex, "void main() {}"},
        {ShaderStage::Fragment, "void main() {}"}
    }));

    assert(shaders.validate("basic"));
    assert(shaders.find("basic")->compiled);
    assert(!shaders.add("basic", {}));

    MaterialSystem materials;
    PBRMaterial material;
    material.name = "Metal";
    material.metallic = 1.0f;
    material.roughness = 0.2f;

    assert(materials.add(1, material));
    assert(materials.find(1));
    assert(!materials.add(1, material));

    PBRMaterial invalid = material;
    invalid.roughness = 2.0f;
    assert(!materials.update(1, invalid));

    LightingSystem lighting;

    Light directional;
    directional.id = 1;
    directional.type = LightType::Directional;
    directional.direction = {0, -1, 0};
    directional.castsShadows = true;

    Light point;
    point.id = 2;
    point.type = LightType::Point;
    point.position = {2, 3, 4};

    Light spot;
    spot.id = 3;
    spot.type = LightType::Spot;
    spot.innerCone = 15;
    spot.outerCone = 30;

    assert(lighting.add(directional));
    assert(lighting.add(point));
    assert(lighting.add(spot));
    assert(lighting.activeLights().size() == 3);

    point.enabled = false;
    assert(lighting.update(point));
    assert(lighting.activeLights().size() == 2);

    ShadowSystem shadows;
    ShadowSettings shadowSettings;
    shadowSettings.cascadeCount = 4;

    assert(shadows.configure(shadowSettings));
    const auto splits = shadows.cascadeSplits(0.1f, 100.0f);
    assert(splits.size() == 4);
    assert(splits.back() <= 100.001f);

    PostProcessPipeline post;
    assert(post.add({PostEffectType::ToneMapping, true, 1, 1}));
    assert(post.add({PostEffectType::Bloom, true, 0.8f, 1}));
    assert(post.add({PostEffectType::Vignette, false, 0.3f, 1}));
    assert(post.activeCount() == 2);
    assert(post.setEnabled(PostEffectType::Vignette, true));
    assert(post.activeCount() == 3);
    assert(post.remove(PostEffectType::Bloom));

    GraphicsResourceRegistry resources;
    const auto texture = resources.create(
        ResourceType::Texture, "Albedo", 1024 * 1024);
    const auto buffer = resources.create(
        ResourceType::Buffer, "VertexBuffer", 4096);

    assert(texture && buffer);
    assert(resources.markResident(texture, true));
    assert(resources.find(texture)->resident);
    assert(resources.totalBytes() == 1024 * 1024 + 4096);
    assert(resources.erase(buffer));
    assert(resources.size() == 1);

    std::cout << "Shader library and validation: passed\n";
    std::cout << "PBR material definitions and validation: passed\n";
    std::cout << "Directional, point and spot lighting: passed\n";
    std::cout << "Shadow configuration and cascades: passed\n";
    std::cout << "Post-processing pipeline: passed\n";
    std::cout << "Graphics resource registry: passed\n";
    std::cout << "Graphics foundation regression passed\n";

    return 0;
}
