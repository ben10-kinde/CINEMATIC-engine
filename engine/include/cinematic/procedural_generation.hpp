#pragma once

#include "cinematic/ai_generation.hpp"

namespace cinematic::ai {

// Deterministic offline provider for editable low-poly meshes and RGB textures.
// It produces ordinary OBJ and PPM interchange data so generated results can
// be inspected, imported and modified without a proprietary runtime.
class ProceduralGenerationProvider final : public GenerationProvider {
public:
    bool supports(GeneratedAssetKind kind) const override;
    bool generate(const GenerationRequest& request, GeneratedAsset& result,
                  std::string& error) override;
};

} // namespace cinematic::ai
