#include "cinematic/asset_pipeline.hpp"

#include <cstdlib>
#include <iostream>
#include <cmath>

using namespace cinematic::assets;

static void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

int main() {
    AssetRegistry registry;

    Asset mesh{"mesh_001", "Cube", "models/cube.obj",
               AssetType::Mesh, 1024, 1001, true};

    Asset texture{"texture_001", "Albedo", "textures/albedo.png",
                  AssetType::Texture, 2048, 2001, true};

    Asset material{"material_001", "Main Material", "",
                   AssetType::Material, 0, 3001, true};

    check(registry.add(mesh), "mesh registration");
    check(registry.add(texture), "texture registration");
    check(registry.add(material), "material registration");
    check(!registry.add(mesh), "duplicate ID rejected");
    check(registry.size() == 3, "registry count");
    check(registry.contains("mesh_001"), "asset lookup");
    check(registry.find("mesh_001") != nullptr, "asset retrieval");

    check(registry.addDependency("material_001", "texture_001"),
          "dependency registration");

    check(!registry.addDependency("material_001", "texture_001"),
          "duplicate dependency rejected");

    check(registry.dependencies("material_001").size() == 1,
          "dependency retrieval");

    MeshData geometry;
    geometry.positions = {
        0,0,0,
        1,0,0,
        0,1,0
    };
    geometry.normals = {
        0,0,1,
        0,0,1,
        0,0,1
    };
    geometry.uvs = {
        0,0, 1,0, 0,1
    };
    geometry.indices = {0,1,2};

    check(geometry.valid(), "mesh geometry validation");
    check(geometry.vertexCount() == 3, "mesh vertex count");
    check(geometry.triangleCount() == 1, "mesh triangle count");

    geometry.indices = {0,1,9};
    check(!geometry.valid(), "invalid mesh index rejected");

    TextureMetadata metadata;
    metadata.width = 1024;
    metadata.height = 1024;
    metadata.format = TextureFormat::RGBA8;
    metadata.mipmapped = true;

    check(metadata.valid(), "texture metadata validation");

    metadata.width = 0;
    check(!metadata.valid(), "invalid texture dimensions rejected");

    ImportManifest manifest;
    manifest.source = "models/scene.obj";
    manifest.assets = {mesh, texture};

    check(manifest.validate(), "import manifest validation");

    ImportManifest duplicateManifest = manifest;
    duplicateManifest.assets.push_back(mesh);
    check(!duplicateManifest.validate(), "duplicate manifest IDs rejected");

    Asset duplicate = texture;
    duplicate.id = "texture_002";
    duplicate.contentHash = texture.contentHash;

    check(registry.add(duplicate), "duplicate content asset registration");
    check(registry.duplicateHashes().size() == 1,
          "duplicate content detection");

    check(registry.addDependency("material_001", "missing_texture"),
          "missing dependency registration");

    check(registry.missingDependencies().size() == 1,
          "missing dependency detection");

    ExportReport report = registry.prepareExport();
    check(!report.successful(), "incomplete export rejected");

    check(registry.remove("texture_001"), "asset removal");
    check(!registry.contains("texture_001"), "removed asset lookup");

    std::cout << "Registered assets: " << registry.size() << '\n';
    std::cout << "Mesh vertices: " << geometry.vertexCount() << '\n';
    std::cout << "Duplicate content entries: "
              << registry.duplicateHashes().size() << '\n';
    std::cout << "Asset pipeline regression passed\n";

    return 0;
}
