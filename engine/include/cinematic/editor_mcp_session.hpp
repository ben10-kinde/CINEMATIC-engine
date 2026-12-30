#pragma once

#include "cinematic/scene_editor_bridge.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace cinematic {

enum class McpSceneOperationKind : std::uint8_t {
    Rename,
    SetTransform,
    DeleteSubtree
};

struct McpSceneOperation {
    McpSceneOperationKind kind{McpSceneOperationKind::Rename};
    EntityId entity{};
    std::string name;
    Transform transform{};
};

struct McpSceneSnapshot {
    std::uint64_t revision{};
    std::uint64_t savedRevision{};
    bool dirty{};
    std::vector<SceneNode> nodes;
    std::vector<EntityId> selection;
    bool canUndo{};
    bool canRedo{};
    std::string undoLabel;
    std::string redoLabel;
};

struct McpOperationProposal {
    std::uint64_t proposalId{};
    std::uint64_t basedOnRevision{};
    McpSceneOperation operation;
    std::vector<EntityId> affectedEntities;
    bool destructive{};
    std::string summary;
};

// Portable policy/session core. A transport adapter must authenticate the
// caller, dispatch on the editor-owning thread, and obtain approval from the
// actual editor UI before passing userConfirmed=true.
class EditorMcpSession {
public:
    EditorMcpSession(Scene& scene, SceneEditor& editor,
                     SceneEditorBridge& bridge);

    McpSceneSnapshot inspect();
    void markSaved();

    void setMutationPermission(bool enabled);
    bool mutationPermission() const;

    bool propose(const McpSceneOperation& operation,
                 McpOperationProposal& output);
    bool apply(std::uint64_t proposalId, bool userConfirmed,
               bool destructiveConfirmed, std::string& result);

private:
    std::uint64_t fingerprint() const;
    bool validate(const McpSceneOperation& operation,
                  std::vector<EntityId>& affected,
                  std::string& summary,
                  bool& destructive) const;

    Scene& scene_;
    SceneEditor& editor_;
    SceneEditorBridge& bridge_;
    std::uint64_t revision_{1};
    std::uint64_t savedRevision_{1};
    std::uint64_t savedFingerprint_{};
    std::uint64_t nextProposalId_{1};
    std::uint64_t observedFingerprint_{};
    bool mutationPermission_{false};
    std::unordered_map<std::uint64_t, McpOperationProposal> proposals_;
};

} // namespace cinematic
