#include "cinematic/properties_inspector.hpp"

#include <cmath>

namespace cinematic {

bool PropertiesInspector::finiteVec(const Vec3& value) {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

bool PropertiesInspector::validTransform(const Transform& value) {
    return finiteVec(value.position) &&
           finiteVec(value.rotationEuler) &&
           finiteVec(value.scale);
}

bool PropertiesInspector::select(EntityId entity) {
    if (!scene_.find(entity))
        return false;

    selected_ = entity;
    return true;
}

void PropertiesInspector::clearSelection() {
    selected_ = 0;
}

bool PropertiesInspector::hasSelection() const {
    return selected_ != 0 && scene_.find(selected_) != nullptr;
}

bool PropertiesInspector::inspect(SceneObjectProperties& output) const {
    const SceneNode* node = scene_.find(selected_);
    if (!node)
        return false;

    output.id = node->id;
    output.name = node->name;
    output.kind = node->kind;
    output.parent = node->parent;
    output.transform = node->transform;
    output.material = node->material;
    output.meshAsset = node->meshAsset;
    output.childCount = static_cast<unsigned>(node->children.size());

    return true;
}

bool PropertiesInspector::rename(const std::string& name) {
    if (!hasSelection() || name.empty())
        return false;

    return scene_.renameNode(selected_, name);
}

bool PropertiesInspector::setTransform(const Transform& transform) {
    if (!hasSelection() || !validTransform(transform))
        return false;

    return scene_.setTransform(selected_, transform);
}

bool PropertiesInspector::setPosition(const Vec3& position) {
    if (!finiteVec(position) || !hasSelection())
        return false;

    Transform value = scene_.find(selected_)->transform;
    value.position = position;
    return setTransform(value);
}

bool PropertiesInspector::setRotation(const Vec3& rotation) {
    if (!finiteVec(rotation) || !hasSelection())
        return false;

    Transform value = scene_.find(selected_)->transform;
    value.rotationEuler = rotation;
    return setTransform(value);
}

bool PropertiesInspector::setScale(const Vec3& scale) {
    if (!finiteVec(scale) || !hasSelection())
        return false;

    Transform value = scene_.find(selected_)->transform;
    value.scale = scale;
    return setTransform(value);
}

bool PropertiesInspector::setMaterial(MaterialId material) {
    if (!hasSelection())
        return false;

    return scene_.setMaterial(selected_, material);
}

bool PropertiesInspector::setMeshAsset(MeshAssetId asset) {
    if (!hasSelection())
        return false;

    return scene_.setMeshAsset(selected_, asset);
}

} // namespace cinematic
