#include "cinematic/asset.hpp"
#include "cinematic/material.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

using namespace cinematic;

int main() {
    Mesh original = makeBox("Identity Test", {}, {1,1,1});

    MeshAssetLibrary source;
    const auto first = source.create(original);
    const auto second = source.create(original);
    const auto third = source.create(original);

    assert(first == 1 && second == 2 && third == 3);
    assert(source.erase(first));
    assert(source.erase(second));

    MeshAssetLibrary restored;
    assert(restored.insert(third, original));
    assert(restored.find(third));
    assert(restored.find(third)->name == "Identity Test");

    // Duplicate and zero IDs must be rejected.
    assert(!restored.insert(third, original));
    assert(!restored.insert(0, original));

    // The next generated ID must not collide with restored IDs.
    const auto next = restored.create(original);
    assert(next == 4);

    MaterialLibrary materials;
    Material custom;
    custom.name = "Restored Material";
    custom.baseColor = {0.2f, 0.4f, 0.8f};
    custom.roughness = 0.4f;
    custom.metallic = 0.7f;

    assert(materials.insert(12, custom));
    assert(materials.find(12));
    assert(materials.find(12)->name == "Restored Material");
    assert(!materials.insert(12, custom));
    assert(!materials.insert(0, custom));

    const auto nextMaterial = materials.create("Generated");
    assert(nextMaterial == 13);

    Material invalid = custom;
    invalid.roughness = NAN;
    assert(!materials.insert(20, invalid));

    std::cout
        << "Stable identity OK: mesh IDs, material IDs, "
        << "duplicate rejection, next-ID allocation and "
        << "invalid material rejection passed.\n";
}
