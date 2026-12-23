#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cinematic {

enum class GPUResourceType {
    Buffer,
    Texture,
    Framebuffer
};

enum class GPUFormat {
    Unknown,
    R8,
    RG8,
    RGB8,
    RGBA8,
    RGBA16F,
    Depth16,
    Depth24,
    Depth24Stencil8
};

enum GPUUsage : std::uint32_t {
    GPUUsageNone       = 0,
    GPUUsageVertex     = 1u << 0,
    GPUUsageIndex      = 1u << 1,
    GPUUsageUniform    = 1u << 2,
    GPUUsageStorage    = 1u << 3,
    GPUUsageSampled    = 1u << 4,
    GPUUsageRenderTarget = 1u << 5,
    GPUUsageTransfer   = 1u << 6
};

struct GPUResourceDescriptor {
    GPUResourceType type = GPUResourceType::Buffer;
    GPUFormat format = GPUFormat::Unknown;
    std::string label;

    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t depth = 1;
    std::uint32_t samples = 1;

    std::size_t byteSize = 0;
    std::uint32_t usage = GPUUsageNone;
    bool transient = false;
};

struct GPUDeviceCapabilities {
    std::uint32_t maxTextureSize = 4096;
    std::uint32_t maxSamples = 4;
    std::size_t maxBufferBytes = 256u * 1024u * 1024u;
    bool supportsDepthTextures = true;
    bool supportsFloatTextures = true;
    bool supportsMultisampling = true;
};

struct GPUResourceHandle {
    std::uint32_t index = 0;
    std::uint32_t generation = 0;

    bool valid() const {
        return generation != 0;
    }
};

struct GPUResourceInfo {
    GPUResourceHandle handle;
    GPUResourceDescriptor descriptor;
    std::size_t estimatedBytes = 0;
    bool alive = false;
};

class GPUResourceManager {
public:
    explicit GPUResourceManager(
        GPUDeviceCapabilities capabilities = GPUDeviceCapabilities{});

    bool validateDescriptor(
        const GPUResourceDescriptor& descriptor,
        std::string* error = nullptr) const;

    GPUResourceHandle create(
        const GPUResourceDescriptor& descriptor,
        std::string* error = nullptr);

    bool destroy(GPUResourceHandle handle);

    const GPUResourceInfo* get(GPUResourceHandle handle) const;

    bool isAlive(GPUResourceHandle handle) const;

    std::size_t allocatedBytes() const;
    std::size_t resourceCount() const;

    const GPUDeviceCapabilities& capabilities() const;

private:
    struct Slot {
        GPUResourceInfo info;
        std::uint32_t generation = 1;
    };

    GPUDeviceCapabilities capabilities_;
    std::vector<Slot> slots_;
    std::size_t allocatedBytes_ = 0;
    std::size_t resourceCount_ = 0;

    static std::size_t estimateBytes(
        const GPUResourceDescriptor& descriptor);

    static std::size_t bytesPerPixel(GPUFormat format);
};

} // namespace cinematic
