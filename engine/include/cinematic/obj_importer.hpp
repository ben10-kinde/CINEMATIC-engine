#pragma once

#include <cstddef>
#include <string>

#include "cinematic/mesh.hpp"

namespace cinematic {

// Imports OBJ positions, UVs, normals and polygon faces. Positive and negative
// OBJ indices are supported. The output is unchanged when validation fails.
bool importWavefrontObj(const std::string& source,
                        const std::string& name,
                        Mesh& output,
                        std::string* error = nullptr,
                        std::size_t maximumBytes = 32u * 1024u * 1024u);

// Exports one mesh as self-contained OBJ geometry (v/vt/vn/f records).
bool exportWavefrontObj(const Mesh& mesh,
                        std::string& output,
                        std::string* error = nullptr,
                        std::size_t maximumBytes = 32u * 1024u * 1024u);

} // namespace cinematic
