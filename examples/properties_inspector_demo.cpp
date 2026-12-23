#include "cinematic/properties_inspector.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>

using namespace cinematic;

int main() {
    Scene scene;

    const EntityId object = scene.createNode("Original Object", 0, NodeKind::Mesh);
    assert(object != 0);

    PropertiesInspector inspector(scene);

    assert(!inspector.select(999999));
    assert(inspector.select(object));
    assert(inspector.hasSelection());

    SceneObjectProperties properties;
    assert(inspector.inspect(properties));
    assert(properties.id == object);
    assert(properties.name == "Original Object");
    assert(properties.kind == NodeKind::Mesh);

    assert(inspector.rename("Main Character"));
    assert(inspector.setPosition({2.0f, 3.0f, 4.0f}));
    assert(inspector.setRotation({0.0f, 45.0f, 0.0f}));
    assert(inspector.setScale({2.0f, 2.0f, 2.0f}));
    assert(inspector.setMaterial(7));
    assert(inspector.setMeshAsset(12));

    assert(inspector.inspect(properties));
    assert(properties.name == "Main Character");
    assert(properties.material == 7);
    assert(properties.meshAsset == 12);
    assert(std::fabs(properties.transform.position.x - 2.0f) < 0.001f);
    assert(std::fabs(properties.transform.rotationEuler.y - 45.0f) < 0.001f);
    assert(std::fabs(properties.transform.scale.x - 2.0f) < 0.001f);

    const float nan = std::numeric_limits<float>::quiet_NaN();
    assert(!inspector.setPosition({nan, 0.0f, 0.0f}));
    assert(!inspector.setScale({0.0f, nan, 1.0f}));
    assert(!inspector.rename(""));

    assert(scene.destroyNode(object));
    assert(!inspector.hasSelection());
    assert(!inspector.inspect(properties));

    inspector.clearSelection();
    assert(!inspector.hasSelection());

    std::cout << "Selection and property inspection: passed\n";
    std::cout << "Name and transform editing: passed\n";
    std::cout << "Material and mesh assignment: passed\n";
    std::cout << "Invalid-value and deleted-object handling: passed\n";
    std::cout << "Properties inspector regression passed\n";

    return 0;
}
