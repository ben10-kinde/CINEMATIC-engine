#pragma once
#include "cinematic/mesh.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cinematic {
struct ImageData {
    std::uint32_t width{}, height{}, channels{};
    std::vector<std::uint8_t> pixels;
    bool valid() const;
};

// STL import detects binary STL by its exact length, otherwise parses ASCII STL.
// Limits are checked before allocation and output is unchanged on failure.
bool importStl(const std::string& bytes, const std::string& name, Mesh& output,
               std::string* error=nullptr,
               std::size_t maximumBytes=64u*1024u*1024u);
bool exportBinaryStl(const Mesh& mesh, std::string& output,
                     std::string* error=nullptr,
                     std::size_t maximumBytes=64u*1024u*1024u);

// PPM P3/P6 reader/writer. Supports 8-bit RGB and bounded dimensions.
bool importPpm(const std::string& bytes, ImageData& output,
               std::string* error=nullptr,
               std::size_t maximumBytes=64u*1024u*1024u);
bool exportPpm(const ImageData& image, std::string& output,
               std::string* error=nullptr,
               std::size_t maximumBytes=64u*1024u*1024u);
}
