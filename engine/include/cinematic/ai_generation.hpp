#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cinematic::ai {

enum class GeneratedAssetKind { Mesh, Texture, CharacterRig, AnimationClip };

struct GenerationRequest {
    GeneratedAssetKind kind{GeneratedAssetKind::Mesh};
    std::string prompt;
    std::string format;
    std::size_t maximumBytes{16u * 1024u * 1024u};
};

struct GeneratedAsset {
    GeneratedAssetKind kind{GeneratedAssetKind::Mesh};
    std::string format;
    std::vector<std::uint8_t> bytes;
    std::string description;
};

class GenerationProvider {
public:
    virtual ~GenerationProvider() = default;
    virtual bool supports(GeneratedAssetKind kind) const = 0;
    virtual bool generate(const GenerationRequest& request,
                          GeneratedAsset& result,
                          std::string& error) = 0;
};

// Provider-independent validation. Model output remains data and must pass
// format-specific importers before it can enter a live scene.
bool validateGeneratedAsset(const GenerationRequest& request,
                            const GeneratedAsset& result,
                            std::string& error);

class GenerationRouter {
public:
    void addProvider(GenerationProvider* provider);
    bool generate(const GenerationRequest& request, GeneratedAsset& result,
                  std::string& error) const;
private:
    std::vector<GenerationProvider*> providers_;
};

} // namespace cinematic::ai
