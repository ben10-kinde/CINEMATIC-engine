#pragma once

#include "cinematic/scene.hpp"

#include <string>

namespace cinematic {

struct SceneObjectProperties {
    EntityId id{};
    std::string name;
    NodeKind kind{NodeKind::Empty};
    EntityId parent{};
    Transform transform{};
    MaterialId material{};
    MeshAssetId meshAsset{};
    unsigned childCount{};
};

class PropertiesInspector {
public:
    explicit PropertiesInspector(Scene& scene) : scene_(scene) {}

    bool select(EntityId entity);
    void clearSelection();

    EntityId selectedEntity() const { return selected_; }
    bool hasSelection() const;

    bool inspect(SceneObjectProperties& output) const;

    bool rename(const std::string& name);
    bool setTransform(const Transform& transform);
    bool setPosition(const Vec3& position);
    bool setRotation(const Vec3& rotation);
    bool setScale(const Vec3& scale);
    bool setMaterial(MaterialId material);
    bool setMeshAsset(MeshAssetId asset);

private:
    static bool finiteVec(const Vec3& value);
    static bool validTransform(const Transform& value);

    Scene& scene_;
    EntityId selected_{};
};

} // namespace cinematic
