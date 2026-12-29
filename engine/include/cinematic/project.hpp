#pragma once

#include <string>
#include <vector>

#include "cinematic/scene.hpp"
#include "cinematic/material.hpp"
#include "cinematic/asset.hpp"
#include "cinematic/lighting.hpp"
#include "cinematic/animation.hpp"
#include "cinematic/world_fx.hpp"
#include "cinematic/node_graph.hpp"

namespace cinematic {

struct Project {
    std::string name{"Untitled"};
    Scene scene;
    MeshAssetLibrary meshes;
    MaterialLibrary materials;
    LightingRig lighting;
    std::vector<Skeleton> skeletons;
    std::vector<AnimationClip> animations;
    NodeGraph materialGraph;
    ParticleEmitterConfig vfxEmitter = [] {
        ParticleEmitterConfig config;
        config.initialVelocity = {0.0f, 1.8f, 0.0f};
        config.gravity = {0.0f, -0.45f, 0.0f};
        config.emissionRate = 16.0f;
        config.particleLifetime = 1.6f;
        config.particleSize = 0.11f;
        config.maximumParticles = 48;
        config.seed = 73;
        return config;
    }();

    bool valid() const;
    bool save(const std::string& directory) const;
    bool load(const std::string& directory);
};

}
