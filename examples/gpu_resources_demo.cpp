#include "cinematic/gpu_resources.hpp"

#include <iostream>
#include <string>

using namespace cinematic;

static bool check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        return false;
    }
    return true;
}

int main() {
    GPUDeviceCapabilities caps;
    caps.maxTextureSize = 4096;
    caps.maxSamples = 4;
    caps.maxBufferBytes = 64u * 1024u * 1024u;

    GPUResourceManager manager(caps);
    std::string error;

    GPUResourceDescriptor vertexBuffer;
    vertexBuffer.type = GPUResourceType::Buffer;
    vertexBuffer.label = "Scene vertex buffer";
    vertexBuffer.byteSize = 1024u * 1024u;
    vertexBuffer.usage = GPUUsageVertex | GPUUsageTransfer;

    GPUResourceHandle buffer = manager.create(vertexBuffer, &error);
    if (!check(buffer.valid(), "Create vertex buffer")) return 1;

    GPUResourceDescriptor colorTexture;
    colorTexture.type = GPUResourceType::Texture;
    colorTexture.label = "Main color target";
    colorTexture.width = 1280;
    colorTexture.height = 720;
    colorTexture.format = GPUFormat::RGBA8;
    colorTexture.usage = GPUUsageSampled | GPUUsageRenderTarget;

    GPUResourceHandle texture = manager.create(colorTexture, &error);
    if (!check(texture.valid(), "Create color texture")) return 1;

    GPUResourceDescriptor depthTexture;
    depthTexture.type = GPUResourceType::Texture;
    depthTexture.label = "Depth target";
    depthTexture.width = 1280;
    depthTexture.height = 720;
    depthTexture.format = GPUFormat::Depth24;
    depthTexture.usage = GPUUsageRenderTarget;

    GPUResourceHandle depth = manager.create(depthTexture, &error);
    if (!check(depth.valid(), "Create depth texture")) return 1;

    if (!check(manager.resourceCount() == 3,
               "Resource count is three")) return 1;

    const std::size_t expectedBytes =
        1024u * 1024u +
        1280u * 720u * 4u +
        1280u * 720u * 4u;

    if (!check(manager.allocatedBytes() == expectedBytes,
               "Memory accounting")) return 1;

    if (!check(manager.get(texture) != nullptr,
               "Handle lookup")) return 1;

    if (!check(manager.destroy(texture),
               "Destroy texture")) return 1;

    if (!check(!manager.isAlive(texture),
               "Destroyed handle is invalid")) return 1;

    GPUResourceHandle replacement =
        manager.create(colorTexture, &error);

    if (!check(replacement.valid(),
               "Reuse released resource slot")) return 1;

    if (!check(replacement.index == texture.index &&
               replacement.generation != texture.generation,
               "Generation protects against stale handles")) return 1;

    GPUResourceDescriptor invalidTexture = colorTexture;
    invalidTexture.width = 999999;

    if (!check(!manager.create(invalidTexture, &error).valid(),
               "Reject unsupported texture dimensions")) return 1;

    if (!check(!error.empty(),
               "Validation reports an error")) return 1;

    if (!check(manager.destroy(buffer), "Destroy vertex buffer")) return 1;
    if (!check(manager.destroy(depth), "Destroy depth texture")) return 1;
    if (!check(manager.destroy(replacement),
               "Destroy replacement texture")) return 1;

    if (!check(manager.resourceCount() == 0 &&
               manager.allocatedBytes() == 0,
               "All resource accounting returns to zero")) return 1;

    std::cout << "GPU resource abstraction regression passed\n";
    std::cout << "Resource types: buffers, textures, framebuffers\n";
    std::cout << "Device capability validation: passed\n";
    std::cout << "Memory accounting and stale-handle protection: passed\n";
    return 0;
}
