#include "cinematic/procedural_generation.hpp"
#include "cinematic/obj_importer.hpp"
#include "cinematic/asset_formats.hpp"

#include <cassert>
#include <iostream>
#include <string>

int main() {
    using namespace cinematic;
    using namespace cinematic::ai;
    ProceduralGenerationProvider provider;
    GenerationRouter router;
    router.addProvider(&provider);
    GeneratedAsset meshAsset, textureAsset;
    std::string error;
    assert(router.generate({GeneratedAssetKind::Mesh,"low poly crystal","obj",4u*1024u*1024u},meshAsset,error));
    assert(meshAsset.format=="obj" && !meshAsset.bytes.empty());
    Mesh imported;
    const std::string obj(meshAsset.bytes.begin(),meshAsset.bytes.end());
    assert(importWavefrontObj(obj,"roundtrip",imported,&error));
    assert(imported.valid() && imported.triangles.size()>=8);
    assert(router.generate({GeneratedAssetKind::Texture,"weathered blue stone","ppm",1024u*1024u},textureAsset,error));
    ImageData image;
    const std::string ppm(textureAsset.bytes.begin(),textureAsset.bytes.end());
    assert(importPpm(ppm,image,&error));
    assert(image.valid() && image.width==128 && image.height==128);
    GeneratedAsset unchanged=meshAsset;
    assert(!router.generate({GeneratedAssetKind::Mesh,"unknown object","obj",4096},unchanged,error));
    assert(unchanged.bytes==meshAsset.bytes);
    assert(!router.generate({GeneratedAssetKind::CharacterRig,"hero","rig",4096},unchanged,error));
    std::cout<<"Procedural generation: OBJ mesh and PPM texture round-trips passed.\n";
}
