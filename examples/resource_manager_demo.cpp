#include "cinematic/resource_manager.hpp"

#include <cstdlib>
#include <iostream>

using namespace cinematic;

static void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

int main() {
    ResourceManager manager(1000);

    auto mesh = manager.registerResource(
        "hero_mesh", ResourceType::Mesh, 300);

    auto material = manager.registerResource(
        "hero_material", ResourceType::Material, 100);

    auto texture = manager.registerResource(
        "hero_texture", ResourceType::Texture, 200);

    check(mesh.valid() && material.valid() && texture.valid(),
          "register resources");

    check(!manager.registerResource(
        "hero_mesh", ResourceType::Mesh, 10).valid(),
        "reject duplicate resource name");

    check(manager.memoryUsed() == 600,
          "initial memory accounting");

    check(manager.addDependency(mesh, material),
          "mesh depends on material");

    check(manager.addDependency(material, texture),
          "material depends on texture");

    check(!manager.addDependency(texture, mesh),
          "reject dependency cycle");

    check(!manager.addDependency(mesh, material),
          "reject duplicate dependency");

    check(manager.load(texture), "load texture");
    check(manager.load(material), "load material");
    check(manager.load(mesh), "load mesh");

    check(!manager.unload(texture),
          "cannot unload resource with loaded dependants");

    check(manager.acquire(mesh), "acquire mesh");
    check(manager.acquire(mesh), "acquire second reference");

    check(!manager.unload(mesh),
          "cannot unload referenced resource");

    check(manager.release(mesh), "release first reference");
    check(manager.release(mesh), "release second reference");
    check(!manager.release(mesh), "reject reference underflow");

    check(manager.unload(mesh), "unload mesh");
    check(manager.unload(material), "unload material");
    check(manager.unload(texture), "unload texture");

    check(manager.reload(mesh, 400), "reload mesh revision");

    const auto* info = manager.get(mesh);
    check(info && info->revision == 2 &&
          info->memoryBytes == 400,
          "reload updates revision and memory");

    check(manager.memoryUsed() == 700,
          "memory accounting after reload");

    check(manager.find("hero_mesh") == mesh,
          "resource lookup");

    ResourceHandle stale = mesh;
    ++stale.generation;

    check(!manager.get(stale), "reject stale handle");
    check(!manager.load(stale), "reject stale handle loading");

    check(!manager.registerResource(
        "too_large", ResourceType::Texture, 400).valid(),
        "enforce memory budget");

    check(manager.validate(), "resource manager validation");

    manager.setMemoryBudget(650);
    check(!manager.validate(),
          "detect budget below current usage");

    manager.setMemoryBudget(1000);
    check(manager.validate(),
          "restore valid memory budget");

    std::cout << "RESOURCE MANAGER: ALL CHECKS PASSED\n";
    return 0;
}
