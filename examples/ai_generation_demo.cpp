#include "cinematic/ai_generation.hpp"

#include <cassert>
#include <iostream>

using namespace cinematic::ai;

class FakeMeshProvider final : public GenerationProvider {
public:
    bool supports(GeneratedAssetKind kind) const override {
        return kind == GeneratedAssetKind::Mesh;
    }
    bool generate(const GenerationRequest&, GeneratedAsset& out,
                  std::string&) override {
        out.kind = GeneratedAssetKind::Mesh;
        out.format = "obj";
        const char data[] = "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
        out.bytes.assign(data, data + sizeof(data) - 1);
        out.description = "Triangle test mesh";
        return true;
    }
};

int main() {
    GenerationRouter router;
    FakeMeshProvider provider;
    router.addProvider(&provider);
    GeneratedAsset asset;
    std::string error;
    assert(router.generate({GeneratedAssetKind::Mesh, "simple triangle", "obj", 1024},
                           asset, error));
    assert(asset.format == "obj" && !asset.bytes.empty());
    assert(!router.generate({GeneratedAssetKind::Texture, "blue texture", "ppm", 1024},
                            asset, error));
    assert(!validateGeneratedAsset(
        {GeneratedAssetKind::Mesh, "mesh", "obj", 2}, asset, error));
    std::cout << "AI generation router: type, format and payload bounds passed.\n";
}
