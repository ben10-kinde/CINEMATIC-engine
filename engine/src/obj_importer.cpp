#include "cinematic/obj_importer.hpp"

#include <cmath>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <unordered_map>
#include <utility>
#include <vector>

namespace cinematic {
namespace {

void setError(std::string* error, const char* message) {
    if (error) *error = message;
}

bool parseInteger(const std::string& text, int& value) {
    if (text.empty()) return false;
    try {
        std::size_t used = 0;
        value = std::stoi(text, &used);
        return used == text.size();
    } catch (...) {
        return false;
    }
}

int resolveIndex(int value, std::size_t count) {
    if (value > 0)
        return value <= static_cast<int>(count) ? value - 1 : -1;
    if (value < 0) {
        const int resolved = static_cast<int>(count) + value;
        return resolved >= 0 ? resolved : -1;
    }
    return -1;
}

struct ObjIndex {
    int position = 0;
    int uv = 0;
    int normal = 0;
};

bool parseFaceIndex(const std::string& token, ObjIndex& index) {
    const std::size_t first = token.find('/');
    const std::size_t second = first == std::string::npos
        ? std::string::npos : token.find('/', first + 1);
    const std::string position = token.substr(0, first);
    if (!parseInteger(position, index.position)) return false;

    if (first != std::string::npos) {
        const std::string uv = token.substr(first + 1,
            second == std::string::npos ? std::string::npos :
            second - first - 1);
        if (!uv.empty() && (!parseInteger(uv, index.uv) || index.uv == 0)) return false;
    }
    if (second != std::string::npos && second + 1 < token.size()) {
        if (!parseInteger(token.substr(second + 1), index.normal) || index.normal == 0) return false;
    }
    return true;
}

bool withinLimit(std::ostringstream& output, std::size_t maximumBytes) {
    const std::streampos position = output.tellp();
    return position >= std::streampos(0) &&
        static_cast<std::size_t>(position) <= maximumBytes;
}

} // namespace

bool importWavefrontObj(const std::string& source,
                        const std::string& name,
                        Mesh& output,
                        std::string* error,
                        std::size_t maximumBytes) {
    if (source.empty() || source.size() > maximumBytes) {
        setError(error, "OBJ source is empty or exceeds the import limit");
        return false;
    }

    std::vector<Vec3> positions;
    std::vector<Vec3> normals;
    std::vector<Vec2> uvs;
    Mesh candidate;
    candidate.name = name.empty() ? "Imported OBJ" : name;
    std::unordered_map<std::string, std::uint32_t> vertices;
    std::istringstream input(source);
    std::string line;
    bool allNormalsProvided = true;
    std::size_t triangleCount = 0;

    while (std::getline(input, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream row(line);
        std::string kind;
        row >> kind;
        if (kind == "v") {
            Vec3 value;
            if (!(row >> value.x >> value.y >> value.z) ||
                !finite(value) || positions.size() >= 1000000) {
                setError(error, "Invalid or excessive OBJ position data");
                return false;
            }
            positions.push_back(value);
        } else if (kind == "vn") {
            Vec3 value;
            if (!(row >> value.x >> value.y >> value.z) ||
                !finite(value) || normals.size() >= 1000000) {
                setError(error, "Invalid or excessive OBJ normal data");
                return false;
            }
            normals.push_back(value.normalized());
        } else if (kind == "vt") {
            Vec2 value;
            if (!(row >> value.x >> value.y) ||
                !std::isfinite(value.x) || !std::isfinite(value.y) ||
                uvs.size() >= 1000000) {
                setError(error, "Invalid or excessive OBJ UV data");
                return false;
            }
            uvs.push_back(value);
        } else if (kind == "f") {
            std::vector<std::uint32_t> polygon;
            std::string token;
            while (row >> token) {
                if (!token.empty() && token[0] == '#') break;
                if (vertices.size() >= 1000000) {
                    setError(error, "OBJ exceeds the supported vertex limit");
                    return false;
                }
                ObjIndex index;
                if (!parseFaceIndex(token, index)) {
                    setError(error, "Malformed OBJ face index");
                    return false;
                }
                const int p = resolveIndex(index.position, positions.size());
                const int t = index.uv == 0 ? -1 : resolveIndex(index.uv, uvs.size());
                const int n = index.normal == 0 ? -1 : resolveIndex(index.normal, normals.size());
                if (p < 0 || (index.uv != 0 && t < 0) ||
                    (index.normal != 0 && n < 0)) {
                    setError(error, "OBJ face references an invalid vertex, UV or normal");
                    return false;
                }

                auto found = vertices.find(token);
                if (found == vertices.end()) {
                    MeshVertex vertex;
                    vertex.position = positions[static_cast<std::size_t>(p)];
                    if (t >= 0) vertex.uv = uvs[static_cast<std::size_t>(t)];
                    if (n >= 0) vertex.normal = normals[static_cast<std::size_t>(n)];
                    else allNormalsProvided = false;
                    const auto id = static_cast<std::uint32_t>(candidate.vertices.size());
                    candidate.vertices.push_back(vertex);
                    found = vertices.emplace(token, id).first;
                }
                polygon.push_back(found->second);
            }
            if (polygon.size() < 3) {
                setError(error, "OBJ face has fewer than three vertices");
                return false;
            }
            for (std::size_t i = 1; i + 1 < polygon.size(); ++i) {
                candidate.triangles.push_back(
                    {polygon[0], polygon[i], polygon[i + 1]});
                if (++triangleCount > 1000000) {
                    setError(error, "OBJ exceeds the supported triangle limit");
                    return false;
                }
            }
        }
    }

    if (!candidate.valid() || candidate.triangles.empty()) {
        setError(error, "OBJ contains no valid polygon mesh");
        return false;
    }
    if (!allNormalsProvided && !candidate.recalculateNormals()) {
        setError(error, "Could not calculate mesh normals");
        return false;
    }
    output = std::move(candidate);
    if (error) error->clear();
    return true;
}

bool exportWavefrontObj(const Mesh& mesh,
                        std::string& output,
                        std::string* error,
                        std::size_t maximumBytes) {
    if (!mesh.valid() || mesh.triangles.empty()) {
        setError(error, "Mesh is invalid or contains no triangles");
        return false;
    }

    std::ostringstream stream;
    stream << "# CINEMATIC Engine Wavefront OBJ export\n";
    stream << std::fixed << std::setprecision(7);
    for (const auto& vertex : mesh.vertices) {
        stream << "v " << vertex.position.x << " " << vertex.position.y
               << " " << vertex.position.z << "\n";
        if (!withinLimit(stream, maximumBytes)) {
            setError(error, "OBJ export exceeds the output limit");
            return false;
        }
    }
    for (const auto& vertex : mesh.vertices) {
        stream << "vt " << vertex.uv.x << " " << vertex.uv.y << "\n";
        if (!withinLimit(stream, maximumBytes)) {
            setError(error, "OBJ export exceeds the output limit");
            return false;
        }
    }
    for (const auto& vertex : mesh.vertices) {
        stream << "vn " << vertex.normal.x << " " << vertex.normal.y
               << " " << vertex.normal.z << "\n";
        if (!withinLimit(stream, maximumBytes)) {
            setError(error, "OBJ export exceeds the output limit");
            return false;
        }
    }
    for (const auto& triangle : mesh.triangles) {
        const std::uint32_t a = triangle.a + 1;
        const std::uint32_t b = triangle.b + 1;
        const std::uint32_t c = triangle.c + 1;
        stream << "f " << a << "/" << a << "/" << a << " "
               << b << "/" << b << "/" << b << " "
               << c << "/" << c << "/" << c << "\n";
        if (!withinLimit(stream, maximumBytes)) {
            setError(error, "OBJ export exceeds the output limit");
            return false;
        }
    }
    output = stream.str();
    if (error) error->clear();
    return true;
}

} // namespace cinematic
