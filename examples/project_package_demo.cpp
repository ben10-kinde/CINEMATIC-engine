#include "cinematic/project_package.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>

using namespace cinematic;

static void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

int main() {
    ProjectPackage package;

    package.metadata.projectId = "demo-project";
    package.metadata.name = "CINEMATIC Demo";
    package.metadata.formatVersion = 1;
    package.metadata.engineMajor = 1;
    package.metadata.engineMinor = 0;

    check(package.addResource({
        "mesh-01", "assets/meshes/cube.mesh", "abc123", 2048
    }), "add mesh resource");

    check(package.addResource({
        "material-01", "assets/materials/metal.mat", "def456", 512
    }), "add material resource");

    check(!package.addResource({
        "mesh-01", "assets/other.mesh", "xyz", 100
    }), "reject duplicate resource ID");

    check(package.addDependency({
        "mesh-01", "material-01"
    }), "add dependency");

    check(!package.addDependency({
        "mesh-01", "material-01"
    }), "reject duplicate dependency");

    check(package.validate(), "package validation");

    const std::string serialized = package.serialize();
    check(!serialized.empty(), "serialize package");

    ProjectPackage loaded;
    check(ProjectPackage::deserialize(serialized, loaded),
          "deserialize package");

    check(loaded.metadata.name == "CINEMATIC Demo",
          "metadata round trip");
    check(loaded.resources.size() == 2,
          "resource round trip");
    check(loaded.dependencies.size() == 1,
          "dependency round trip");

    std::string error;
    check(!ProjectPackage::deserialize(
        serialized + "CORRUPTED\n", loaded, &error),
        "reject corrupted package");

    ProjectPackage unsafe;
    unsafe.metadata = package.metadata;

    check(unsafe.addResource({
        "bad", "../outside.file", "hash", 10
    }), "store unsafe test resource");

    check(!unsafe.validate(&error),
          "reject directory traversal path");

    ProjectPackage unknown;
    unknown.metadata = package.metadata;
    check(unknown.addResource({
        "known", "assets/known.bin", "hash", 10
    }), "add known resource");

    check(unknown.addDependency({
        "known", "missing"
    }), "add dependency candidate");

    check(!unknown.validate(&error),
          "reject missing dependency target");

    const std::filesystem::path path =
        std::filesystem::temp_directory_path() /
        "cinematic_package_regression.cpkg";

    check(package.saveManifest(path.string(), &error),
          "save manifest");

    ProjectPackage diskLoaded;
    check(ProjectPackage::loadManifest(
        path.string(), diskLoaded, &error),
        "load manifest");

    check(diskLoaded.resources.size() == 2,
          "disk round trip");

    std::filesystem::remove(path);

    std::cout << "PROJECT PACKAGE: ALL CHECKS PASSED\n";
    return 0;
}
