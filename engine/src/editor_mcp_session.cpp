#include "cinematic/editor_mcp_session.hpp"

#include <cmath>
#include <cstring>
#include <limits>
#include <utility>

namespace cinematic {
namespace {

void hashBytes(std::uint64_t& hash, const void* data, std::size_t size) {
    const auto* bytes = static_cast<const unsigned char*>(data);
    for (std::size_t i = 0; i < size; ++i) {
        hash ^= bytes[i];
        hash *= 1099511628211ull;
    }
}

template <typename T>
void hashValue(std::uint64_t& hash, const T& value) {
    hashBytes(hash, &value, sizeof(T));
}

void hashString(std::uint64_t& hash, const std::string& value) {
    hashBytes(hash, value.data(), value.size());
    const unsigned char separator = 0xff;
    hashBytes(hash, &separator, 1);
}

bool validTransform(const Transform& transform) {
    const auto validScale = [](float value) {
        return std::isfinite(value) && std::fabs(value) > 1.0e-6f &&
               std::fabs(value) <= 100000.0f;
    };
    return finite(transform.position) && finite(transform.rotationEuler) &&
           finite(transform.scale) &&
           std::fabs(transform.position.x) <= 1.0e7f &&
           std::fabs(transform.position.y) <= 1.0e7f &&
           std::fabs(transform.position.z) <= 1.0e7f &&
           validScale(transform.scale.x) &&
           validScale(transform.scale.y) &&
           validScale(transform.scale.z);
}

} // namespace

EditorMcpSession::EditorMcpSession(
    Scene& scene, SceneEditor& editor, SceneEditorBridge& bridge)
    : scene_(scene), editor_(editor), bridge_(bridge) {
    observedFingerprint_ = fingerprint();
    savedFingerprint_ = observedFingerprint_;
}

std::uint64_t EditorMcpSession::fingerprint() const {
    std::uint64_t hash = 1469598103934665603ull;
    for (const auto& node : scene_.nodes()) {
        hashValue(hash, node.id);
        hashValue(hash, node.parent);
        hashValue(hash, node.kind);
        hashString(hash, node.name);
        hashValue(hash, node.transform.position.x);
        hashValue(hash, node.transform.position.y);
        hashValue(hash, node.transform.position.z);
        hashValue(hash, node.transform.rotationEuler.x);
        hashValue(hash, node.transform.rotationEuler.y);
        hashValue(hash, node.transform.rotationEuler.z);
        hashValue(hash, node.transform.scale.x);
        hashValue(hash, node.transform.scale.y);
        hashValue(hash, node.transform.scale.z);
        hashValue(hash, node.material);
        hashValue(hash, node.meshAsset);
    }
    return hash;
}

McpSceneSnapshot EditorMcpSession::inspect() {
    const auto current = fingerprint();
    if (current != observedFingerprint_) {
        observedFingerprint_ = current;
        ++revision_;
        proposals_.clear();
    }

    McpSceneSnapshot snapshot;
    snapshot.revision = revision_;
    snapshot.savedRevision = savedRevision_;
    snapshot.dirty = savedFingerprint_ != current;
    snapshot.nodes = scene_.nodes();
    snapshot.canUndo = editor_.canUndo();
    snapshot.canRedo = editor_.canRedo();
    if (const auto* label = editor_.history().undoLabel())
        snapshot.undoLabel = *label;
    if (const auto* label = editor_.history().redoLabel())
        snapshot.redoLabel = *label;
    for (auto id : editor_.selection().objects())
        if (id <= std::numeric_limits<EntityId>::max())
            snapshot.selection.push_back(static_cast<EntityId>(id));
    return snapshot;
}

void EditorMcpSession::markSaved() {
    const auto current = fingerprint();
    if (current != observedFingerprint_) {
        observedFingerprint_ = current;
        ++revision_;
        proposals_.clear();
    }
    savedFingerprint_ = current;
    savedRevision_ = revision_;
}

void EditorMcpSession::setMutationPermission(bool enabled) {
    mutationPermission_ = enabled;
    proposals_.clear();
}

bool EditorMcpSession::mutationPermission() const {
    return mutationPermission_;
}

bool EditorMcpSession::validate(
    const McpSceneOperation& operation,
    std::vector<EntityId>& affected,
    std::string& summary,
    bool& destructive) const {
    affected.clear();
    destructive = false;
    const SceneNode* node = scene_.find(operation.entity);
    if (!node || operation.entity == 0)
        return false;

    switch (operation.kind) {
        case McpSceneOperationKind::Rename:
            if (operation.name.empty() || operation.name.size() > 128)
                return false;
            summary = "Rename '" + node->name + "' to '" + operation.name + "'";
            affected.push_back(node->id);
            return true;
        case McpSceneOperationKind::SetTransform:
            if (!validTransform(operation.transform))
                return false;
            summary = "Set transform of '" + node->name + "'";
            affected.push_back(node->id);
            return true;
        case McpSceneOperationKind::DeleteSubtree: {
            destructive = true;
            summary = "Delete '" + node->name + "' and its descendants";
            std::vector<EntityId> pending{node->id};
            while (!pending.empty()) {
                const EntityId id = pending.back();
                pending.pop_back();
                const SceneNode* current = scene_.find(id);
                if (!current) return false;
                affected.push_back(id);
                for (EntityId child : current->children)
                    pending.push_back(child);
                if (affected.size() > 4096) return false;
            }
            return true;
        }
    }
    return false;
}

bool EditorMcpSession::propose(
    const McpSceneOperation& operation, McpOperationProposal& output) {
    if (!mutationPermission_)
        return false;
    const auto current = fingerprint();
    if (current != observedFingerprint_) {
        observedFingerprint_ = current;
        ++revision_;
        proposals_.clear();
    }

    McpOperationProposal proposal;
    if (!validate(operation, proposal.affectedEntities,
                  proposal.summary, proposal.destructive))
        return false;
    proposal.proposalId = nextProposalId_++;
    proposal.basedOnRevision = revision_;
    proposal.operation = operation;
    proposals_.emplace(proposal.proposalId, proposal);
    output = proposal;
    return true;
}

bool EditorMcpSession::apply(
    std::uint64_t proposalId, bool userConfirmed,
    bool destructiveConfirmed, std::string& result) {
    result.clear();
    if (!mutationPermission_ || !userConfirmed)
        return false;
    auto it = proposals_.find(proposalId);
    if (it == proposals_.end())
        return false;

    const McpOperationProposal proposal = it->second;
    proposals_.erase(it);
    const auto current = fingerprint();
    if (current != observedFingerprint_) {
        observedFingerprint_ = current;
        ++revision_;
        proposals_.clear();
    }
    if (proposal.basedOnRevision != revision_ ||
        (proposal.destructive && !destructiveConfirmed))
        return false;

    bool succeeded = false;
    const auto& operation = proposal.operation;
    switch (operation.kind) {
        case McpSceneOperationKind::Rename:
            succeeded = bridge_.renameSceneEntity(operation.entity,
                                                   operation.name);
            break;
        case McpSceneOperationKind::SetTransform: {
            const SceneNode* node = scene_.find(operation.entity);
            if (!node) return false;
            const Transform before = node->transform;
            const Transform after = operation.transform;
            EditorCommand command;
            command.label = "AI: Set transform";
            command.redo = [this, id = operation.entity, after]() {
                return scene_.setTransform(id, after);
            };
            command.undo = [this, id = operation.entity, before]() {
                return scene_.setTransform(id, before);
            };
            succeeded = editor_.execute(std::move(command));
            break;
        }
        case McpSceneOperationKind::DeleteSubtree:
            succeeded = bridge_.deleteSceneEntity(operation.entity);
            break;
    }
    if (!succeeded)
        return false;

    observedFingerprint_ = fingerprint();
    ++revision_;
    result = proposal.summary;
    return true;
}

} // namespace cinematic
