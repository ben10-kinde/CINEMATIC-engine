#include "cinematic/ai_generation.hpp"

#include <algorithm>
#include <utility>

namespace cinematic::ai {

bool validateGeneratedAsset(const GenerationRequest& request,
                            const GeneratedAsset& result,
                            std::string& error) {
    if (request.prompt.empty() || request.prompt.size() > 4096) {
        error = "Generation prompt must contain 1 to 4096 characters";
        return false;
    }
    if (request.maximumBytes == 0 || result.bytes.empty() ||
        result.bytes.size() > request.maximumBytes) {
        error = "Generated asset is empty or exceeds the configured byte limit";
        return false;
    }
    if (result.kind != request.kind) {
        error = "Provider returned an asset of the wrong type";
        return false;
    }
    if (result.format.empty() || result.format.size() > 16) {
        error = "Generated asset format is missing or invalid";
        return false;
    }
    if (request.format.size() && result.format != request.format) {
        error = "Provider returned a format different from the requested format";
        return false;
    }
    return true;
}

void GenerationRouter::addProvider(GenerationProvider* provider) {
    if (provider && std::find(providers_.begin(), providers_.end(), provider) ==
                        providers_.end())
        providers_.push_back(provider);
}

bool GenerationRouter::generate(const GenerationRequest& request,
                                GeneratedAsset& result,
                                std::string& error) const {
    for (auto* provider : providers_) {
        if (!provider || !provider->supports(request.kind)) continue;
        GeneratedAsset candidate;
        std::string providerError;
        if (!provider->generate(request, candidate, providerError)) {
            error = providerError.empty() ? "Generation provider failed" : providerError;
            continue;
        }
        if (!validateGeneratedAsset(request, candidate, error)) return false;
        result = std::move(candidate);
        return true;
    }
    if (error.empty()) error = "No configured provider supports this asset type";
    return false;
}

} // namespace cinematic::ai
