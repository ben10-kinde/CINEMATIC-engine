#include "cinematic/project_package.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>
#include <string>

namespace cinematic {
namespace {

void fail(std::string* error, const std::string& message) {
    if (error) *error = message;
}

bool validPath(const std::string& value) {
    if (value.empty()) return false;

    std::filesystem::path path(value);

    if (path.is_absolute() || path.has_root_name() ||
        path.has_root_directory()) return false;

    for (const auto& component : path) {
        if (component == ".." || component == "." ||
            component.empty()) return false;
    }

    return true;
}

std::uint64_t checksum(const std::string& data) {
    std::uint64_t hash = 14695981039346656037ULL;

    for (unsigned char c : data) {
        hash ^= c;
        hash *= 1099511628211ULL;
    }

    return hash;
}

std::string checksumText(const std::string& data) {
    std::ostringstream out;
    out << std::hex << std::setw(16) << std::setfill('0')
        << checksum(data);
    return out.str();
}

std::string makeBody(const ProjectPackage& package) {
    std::ostringstream out;

    out << "CINEMATIC_PACKAGE 1\n";

    out << "PROJECT "
        << std::quoted(package.metadata.projectId) << ' '
        << std::quoted(package.metadata.name) << ' '
        << package.metadata.formatVersion << ' '
        << package.metadata.engineMajor << ' '
        << package.metadata.engineMinor << '\n';

    out << "RESOURCES " << package.resources.size() << '\n';

    for (const auto& resource : package.resources) {
        out << "RESOURCE "
            << std::quoted(resource.id) << ' '
            << std::quoted(resource.relativePath) << ' '
            << std::quoted(resource.contentHash) << ' '
            << resource.sizeBytes << '\n';
    }

    out << "DEPENDENCIES " << package.dependencies.size() << '\n';

    for (const auto& dependency : package.dependencies) {
        out << "DEPENDENCY "
            << std::quoted(dependency.resourceId) << ' '
            << std::quoted(dependency.dependencyId) << '\n';
    }

    out << "END\n";
    return out.str();
}

} // namespace

bool ProjectPackage::addResource(const PackageResource& resource) {
    if (resource.id.empty()) return false;

    for (const auto& existing : resources)
        if (existing.id == resource.id) return false;

    resources.push_back(resource);
    return true;
}

bool ProjectPackage::addDependency(
    const PackageDependency& dependency) {

    if (dependency.resourceId.empty() ||
        dependency.dependencyId.empty() ||
        dependency.resourceId == dependency.dependencyId)
        return false;

    for (const auto& existing : dependencies)
        if (existing.resourceId == dependency.resourceId &&
            existing.dependencyId == dependency.dependencyId)
            return false;

    dependencies.push_back(dependency);
    return true;
}

bool ProjectPackage::validate(std::string* error) const {
    if (metadata.projectId.empty() || metadata.name.empty()) {
        fail(error, "Project ID and name are required");
        return false;
    }

    if (metadata.formatVersion != 1) {
        fail(error, "Unsupported package format version");
        return false;
    }

    std::set<std::string> ids;

    for (const auto& resource : resources) {
        if (resource.id.empty() || !ids.insert(resource.id).second) {
            fail(error, "Empty or duplicate resource ID");
            return false;
        }

        if (!validPath(resource.relativePath)) {
            fail(error, "Invalid or unsafe relative resource path");
            return false;
        }

        if (resource.contentHash.empty()) {
            fail(error, "Resource content hash is required");
            return false;
        }
    }

    std::set<std::pair<std::string, std::string>> seen;

    for (const auto& dependency : dependencies) {
        if (!ids.count(dependency.resourceId) ||
            !ids.count(dependency.dependencyId)) {
            fail(error, "Dependency references an unknown resource");
            return false;
        }

        if (dependency.resourceId == dependency.dependencyId) {
            fail(error, "Self-dependency is not allowed");
            return false;
        }

        if (!seen.insert({dependency.resourceId,
                          dependency.dependencyId}).second) {
            fail(error, "Duplicate dependency");
            return false;
        }
    }

    if (error) error->clear();
    return true;
}

std::string ProjectPackage::serialize() const {
    if (!validate()) return {};

    const std::string body = makeBody(*this);

    return body + "CHECKSUM " + checksumText(body) + "\n";
}

bool ProjectPackage::deserialize(
    const std::string& data,
    ProjectPackage& output,
    std::string* error) {

    const auto position = data.rfind("CHECKSUM ");

    if (position == std::string::npos || position == 0) {
        fail(error, "Missing package checksum");
        return false;
    }

    const std::string body = data.substr(0, position);
    const std::string checksumLine = data.substr(position);

    std::istringstream checksumStream(checksumLine);
    std::string label, suppliedChecksum, extra;

    if (!(checksumStream >> label >> suppliedChecksum) ||
        label != "CHECKSUM" || (checksumStream >> extra)) {
        fail(error, "Malformed checksum record");
        return false;
    }

    if (suppliedChecksum != checksumText(body)) {
        fail(error, "Package checksum mismatch");
        return false;
    }

    std::istringstream in(body);
    ProjectPackage temporary;

    std::string magic;
    unsigned format = 0;

    if (!(in >> magic >> format) ||
        magic != "CINEMATIC_PACKAGE" || format != 1) {
        fail(error, "Invalid package header");
        return false;
    }

    std::string labelProject;

    if (!(in >> labelProject) || labelProject != "PROJECT" ||
        !(in >> std::quoted(temporary.metadata.projectId)
             >> std::quoted(temporary.metadata.name)
             >> temporary.metadata.formatVersion
             >> temporary.metadata.engineMajor
             >> temporary.metadata.engineMinor)) {
        fail(error, "Invalid project metadata");
        return false;
    }

    std::size_t count = 0;
    std::string labelResources;

    if (!(in >> labelResources >> count) ||
        labelResources != "RESOURCES" || count > 100000) {
        fail(error, "Invalid resource section");
        return false;
    }

    for (std::size_t i = 0; i < count; ++i) {
        PackageResource resource;
        std::string record;

        if (!(in >> record) || record != "RESOURCE" ||
            !(in >> std::quoted(resource.id)
                 >> std::quoted(resource.relativePath)
                 >> std::quoted(resource.contentHash)
                 >> resource.sizeBytes)) {
            fail(error, "Invalid resource record");
            return false;
        }

        temporary.resources.push_back(std::move(resource));
    }

    std::string labelDependencies;

    if (!(in >> labelDependencies >> count) ||
        labelDependencies != "DEPENDENCIES" || count > 100000) {
        fail(error, "Invalid dependency section");
        return false;
    }

    for (std::size_t i = 0; i < count; ++i) {
        PackageDependency dependency;
        std::string record;

        if (!(in >> record) || record != "DEPENDENCY" ||
            !(in >> std::quoted(dependency.resourceId)
                 >> std::quoted(dependency.dependencyId))) {
            fail(error, "Invalid dependency record");
            return false;
        }

        temporary.dependencies.push_back(std::move(dependency));
    }

    std::string end;

    if (!(in >> end) || end != "END") {
        fail(error, "Missing package terminator");
        return false;
    }

    std::string trailing;

    if (in >> trailing) {
        fail(error, "Unexpected trailing package data");
        return false;
    }

    if (!temporary.validate(error)) return false;

    output = std::move(temporary);

    if (error) error->clear();
    return true;
}

bool ProjectPackage::saveManifest(
    const std::string& filePath,
    std::string* error) const {

    const std::string data = serialize();

    if (data.empty()) {
        fail(error, "Cannot serialize invalid package");
        return false;
    }

    const std::filesystem::path target(filePath);
    const std::filesystem::path temporary = filePath + ".tmp";

    std::error_code ec;

    if (!target.parent_path().empty())
        std::filesystem::create_directories(
            target.parent_path(), ec);

    if (ec) {
        fail(error, "Cannot create package directory");
        return false;
    }

    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);

        if (!out) {
            fail(error, "Cannot open temporary manifest");
            return false;
        }

        out.write(data.data(),
                  static_cast<std::streamsize>(data.size()));
        out.flush();

        if (!out) {
            out.close();
            std::filesystem::remove(temporary, ec);
            fail(error, "Failed writing package manifest");
            return false;
        }
    }

    std::filesystem::rename(temporary, target, ec);

    if (ec) {
        std::filesystem::remove(temporary);
        fail(error, "Cannot replace target manifest");
        return false;
    }

    if (error) error->clear();
    return true;
}

bool ProjectPackage::loadManifest(
    const std::string& filePath,
    ProjectPackage& output,
    std::string* error) {

    std::ifstream in(filePath, std::ios::binary);

    if (!in) {
        fail(error, "Cannot open package manifest");
        return false;
    }

    std::ostringstream data;
    data << in.rdbuf();

    if (!in.good() && !in.eof()) {
        fail(error, "Failed reading package manifest");
        return false;
    }

    return deserialize(data.str(), output, error);
}

} // namespace cinematic
