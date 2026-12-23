#include "cinematic/gpu_resources.hpp"

#include <limits>
#include <utility>

namespace cinematic {

GPUResourceManager::GPUResourceManager(
    GPUDeviceCapabilities capabilities)
    : capabilities_(capabilities) {}

std::size_t GPUResourceManager::bytesPerPixel(GPUFormat format) {
    switch (format) {
        case GPUFormat::R8: return 1;
        case GPUFormat::RG8: return 2;
        case GPUFormat::RGB8: return 3;
        case GPUFormat::RGBA8: return 4;
        case GPUFormat::RGBA16F: return 8;
        case GPUFormat::Depth16: return 2;
        case GPUFormat::Depth24: return 4;
        case GPUFormat::Depth24Stencil8: return 4;
        default: return 0;
    }
}

std::size_t GPUResourceManager::estimateBytes(
    const GPUResourceDescriptor& d) {
    if (d.type == GPUResourceType::Buffer) {
        return d.byteSize;
    }

    const std::size_t pixelSize = bytesPerPixel(d.format);
    if (pixelSize == 0 || d.width == 0 || d.height == 0 ||
        d.depth == 0 || d.samples == 0) {
        return 0;
    }

    const std::size_t limit =
        std::numeric_limits<std::size_t>::max();

    std::size_t result = d.width;
    if (result > limit / d.height) return 0;
    result *= d.height;

    if (result > limit / d.depth) return 0;
    result *= d.depth;

    if (result > limit / pixelSize) return 0;
    result *= pixelSize;

    if (result > limit / d.samples) return 0;
    result *= d.samples;

    return result;
}

bool GPUResourceManager::validateDescriptor(
    const GPUResourceDescriptor& d,
    std::string* error) const {

    auto fail = [error](const char* message) {
        if (error) *error = message;
        return false;
    };

    if (d.samples == 0) return fail("Sample count cannot be zero");

    if (d.type == GPUResourceType::Buffer) {
        if (d.byteSize == 0)
            return fail("Buffer size cannot be zero");
        if (d.byteSize > capabilities_.maxBufferBytes)
            return fail("Buffer exceeds device memory limit");
        if (d.format != GPUFormat::Unknown)
            return fail("Buffers must use Unknown format");
        if (d.width || d.height || d.depth != 1)
            return fail("Buffer cannot specify texture dimensions");
        if (d.samples != 1)
            return fail("Buffer cannot be multisampled");
        return true;
    }

    if (d.byteSize != 0)
        return fail("Texture and framebuffer cannot specify buffer byteSize");

    if (d.width == 0 || d.height == 0 || d.depth == 0)
        return fail("Image dimensions must be positive");

    if (d.width > capabilities_.maxTextureSize ||
        d.height > capabilities_.maxTextureSize)
        return fail("Image exceeds maximum texture dimensions");

    if (d.format == GPUFormat::Unknown)
        return fail("Image format is required");

    if (d.samples > 1) {
        if (!capabilities_.supportsMultisampling)
            return fail("Device does not support multisampling");
        if (d.samples > capabilities_.maxSamples)
            return fail("Sample count exceeds device capability");
    }

    if ((d.format == GPUFormat::Depth16 ||
         d.format == GPUFormat::Depth24 ||
         d.format == GPUFormat::Depth24Stencil8) &&
        !capabilities_.supportsDepthTextures)
        return fail("Device does not support depth textures");

    if (d.format == GPUFormat::RGBA16F &&
        !capabilities_.supportsFloatTextures)
        return fail("Device does not support floating-point textures");

    if (d.type == GPUResourceType::Framebuffer &&
        (d.width == 0 || d.height == 0))
        return fail("Framebuffer dimensions are invalid");

    if (d.type == GPUResourceType::Texture && d.samples > 1 &&
        d.depth > 1)
        return fail("Multisampled 3D textures are not supported");

    return true;
}

GPUResourceHandle GPUResourceManager::create(
    const GPUResourceDescriptor& descriptor,
    std::string* error) {

    if (!validateDescriptor(descriptor, error))
        return {};

    const std::size_t bytes = estimateBytes(descriptor);
    if (bytes == 0) {
        if (error) *error = "Resource memory estimate overflow or invalid";
        return {};
    }

    if (bytes > std::numeric_limits<std::size_t>::max() -
                    allocatedBytes_) {
        if (error) *error = "Resource memory accounting overflow";
        return {};
    }

    std::uint32_t index = 0;
    for (; index < slots_.size(); ++index) {
        if (!slots_[index].info.alive)
            break;
    }

    if (index == slots_.size()) {
        if (slots_.size() >=
            std::numeric_limits<std::uint32_t>::max()) {
            if (error) *error = "Resource handle capacity exhausted";
            return {};
        }
        slots_.push_back(Slot{});
    }

    Slot& slot = slots_[index];
    slot.info.handle = {index, slot.generation};
    slot.info.descriptor = descriptor;
    slot.info.estimatedBytes = bytes;
    slot.info.alive = true;

    allocatedBytes_ += bytes;
    ++resourceCount_;

    if (error) error->clear();
    return slot.info.handle;
}

bool GPUResourceManager::destroy(GPUResourceHandle handle) {
    if (!isAlive(handle))
        return false;

    Slot& slot = slots_[handle.index];

    allocatedBytes_ -= slot.info.estimatedBytes;
    --resourceCount_;

    slot.info.alive = false;
    slot.info.estimatedBytes = 0;
    slot.info.descriptor = GPUResourceDescriptor{};

    ++slot.generation;
    if (slot.generation == 0)
        ++slot.generation;

    return true;
}

const GPUResourceInfo* GPUResourceManager::get(
    GPUResourceHandle handle) const {
    if (!isAlive(handle))
        return nullptr;
    return &slots_[handle.index].info;
}

bool GPUResourceManager::isAlive(GPUResourceHandle handle) const {
    return handle.valid() &&
        handle.index < slots_.size() &&
        slots_[handle.index].info.alive &&
        slots_[handle.index].generation == handle.generation;
}

std::size_t GPUResourceManager::allocatedBytes() const {
    return allocatedBytes_;
}

std::size_t GPUResourceManager::resourceCount() const {
    return resourceCount_;
}

const GPUDeviceCapabilities&
GPUResourceManager::capabilities() const {
    return capabilities_;
}

} // namespace cinematic
