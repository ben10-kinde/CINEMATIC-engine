#pragma once

#include <string>
#include <vector>

#include "cinematic/scene.hpp"
#include "cinematic/material.hpp"
#include "cinematic/asset.hpp"
#include "cinematic/lighting.hpp"
#include "cinematic/animation.hpp"

namespace cinematic {

struct Project {
    std::string name{"Untitled"};
    Scene scene;
    MeshAssetLibrary meshes;
    MaterialLibrary materials;
    LightingRig lighting;
    std::vector<Skeleton> skeletons;
    std::vector<AnimationClip> animations;

    bool valid() const;
    bool save(const std::string& directory) const;
    bool load(const std::string& directory);
};

}
