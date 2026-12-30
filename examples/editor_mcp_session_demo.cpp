#include "cinematic/editor_mcp_session.hpp"

#include <iostream>

using namespace cinematic;

int main() {
    Scene scene;
    SceneEditor editor;
    SceneHierarchy hierarchy;
    SceneEditorBridge bridge(scene, editor, hierarchy);
    const EntityId object = scene.createNode("Original");
    if (!object || !bridge.synchronize()) return 1;

    EditorMcpSession session(scene, editor, bridge);
    auto initial = session.inspect();
    if (initial.dirty || initial.nodes.size() != 1) return 2;

    McpSceneOperation rename;
    rename.kind = McpSceneOperationKind::Rename;
    rename.entity = object;
    rename.name = "AI Renamed";
    McpOperationProposal proposal;
    if (session.propose(rename, proposal)) return 3;

    session.setMutationPermission(true);
    if (!session.propose(rename, proposal)) return 4;
    std::string result;
    if (session.apply(proposal.proposalId, false, false, result)) return 5;
    if (!session.apply(proposal.proposalId, true, false, result)) return 6;
    auto changed = session.inspect();
    if (!changed.dirty || scene.find(object)->name != "AI Renamed" ||
        !changed.canUndo) return 7;
    if (!editor.undo() || scene.find(object)->name != "Original") return 8;
    if (!editor.redo() || scene.find(object)->name != "AI Renamed") return 9;

    McpSceneOperation transform;
    transform.kind = McpSceneOperationKind::SetTransform;
    transform.entity = object;
    transform.transform.position = {3.0f, 2.0f, 1.0f};
    if (!session.propose(transform, proposal)) return 10;

    // A direct in-memory edit after preview invalidates the proposal.
    scene.find(object)->transform.position.x = 9.0f;
    if (session.apply(proposal.proposalId, true, false, result)) return 11;
    if (scene.find(object)->transform.position.x != 9.0f) return 12;

    if (!session.propose(transform, proposal)) return 13;
    if (!session.apply(proposal.proposalId, true, false, result)) return 14;
    if (scene.find(object)->transform.position.x != 3.0f) return 15;
    if (!editor.undo() || scene.find(object)->transform.position.x != 9.0f)
        return 16;
    if (!editor.redo() || scene.find(object)->transform.position.x != 3.0f)
        return 17;

    McpSceneOperation deletion;
    deletion.kind = McpSceneOperationKind::DeleteSubtree;
    deletion.entity = object;
    if (!session.propose(deletion, proposal)) return 18;
    if (session.apply(proposal.proposalId, true, false, result)) return 19;
    if (!session.propose(deletion, proposal)) return 20;
    if (!session.apply(proposal.proposalId, true, true, result)) return 21;
    if (scene.find(object) || !editor.canUndo()) return 22;
    if (!editor.undo() || !scene.find(object)) return 23;

    session.markSaved();
    if (session.inspect().dirty) return 24;
    scene.find(object)->transform.position.y = 4.0f;
    const auto unsaved = session.inspect();
    if (!unsaved.dirty || unsaved.savedRevision >= unsaved.revision)
        return 25;

    std::cout << "MCP editor session OK: live unsaved inspection, stale "
                 "proposal rejection, permission gate, destructive approval, "
                 "transform/rename undo and redo passed.\n";
    return 0;
}
