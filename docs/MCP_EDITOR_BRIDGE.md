# Secure MCP Editor Bridge

## Status

This document is the implementation contract for the Android/desktop editor bridge. It does not claim that the bridge transport or MCP server is already implemented. The current Android app has JNI scene access, a local llama.cpp client, material/lighting/VFX controls, and a deterministic AI action preview. The current desktop target is a viewport shell. A secure cross-platform bridge must be added before an external MCP client can control either editor.

## Goals

- One editor-session protocol shared by Android and desktop.
- Read the live in-memory scene, including edits that have not been saved to a project.
- Make every AI-authored mutation an editor command with undo/redo.
- Separate proposing a change from applying it.
- Require explicit confirmation for destructive or broad-impact operations.
- Expose only typed, bounded editor operations; never expose a shell, arbitrary filesystem, or arbitrary script execution tool.
- Keep OpenAI credentials outside the APK, desktop binary, project files, and source control.

## Component layout

```text
OpenAI / MCP host
       |
       | authenticated MCP session (TLS when remote)
       v
CINEMATIC MCP adapter (desktop companion process, stdio MCP)
       |
       | authenticated local bridge protocol
       v
Editor bridge endpoint
       |---------------------------|
       v                           v
Android JNI/session adapter     Desktop session adapter
       |                           |
       +------ SceneEditor --------+
              SceneEditorBridge
              Scene / materials / timeline / VFX
```

The MCP adapter is a policy boundary, not a second scene implementation. Both platform adapters must dispatch onto the editor's owning thread (Android GL thread for renderer-owned state) and call the same portable editor/session APIs.

## Session and scene inspection

A session snapshot must be generated from live memory, not by reading the last saved project. Every response includes:

- `session_id`, monotonically increasing `revision`, and `saved_revision`.
- `dirty` derived from `revision != saved_revision`.
- Scene entities: stable ID, name, parent ID, kind, local transform, visibility, lock state, mesh/material references.
- Current selection and active object.
- Material values, light settings, timeline frame/play state, active animation clip, and VFX settings for the supported object types.
- Capability and feature availability flags, plus truncation metadata for large scenes.

The bridge must never mark a project saved merely because a snapshot was read. Mutations increment the session revision. Save/load updates saved revision only after successful persistence. Snapshot pagination and hard response-size limits are required.

## MCP tool contract

Initial read tools:

- `cinematic.get_session`: return editor identity, capabilities, revision and dirty state.
- `cinematic.inspect_scene`: return a bounded scene snapshot, including unsaved in-memory edits.
- `cinematic.inspect_selection`: return selected object properties and supported editable channels.
- `cinematic.get_history`: report undo/redo availability and labels.

Mutation tools use a two-phase flow:

1. `cinematic.propose_operation` validates a typed operation against current revision and returns a preview, affected entity IDs, risk classification, and opaque proposal ID. It does not mutate the scene.
2. `cinematic.apply_operation` accepts the proposal ID and explicit user approval token. It rechecks the revision and permissions, then executes a single `EditorCommand` or atomic transaction through `SceneEditor`. It returns the resulting revision and undo label.

Supported typed operation families:

- Scene: create primitive, duplicate, rename, transform, reparent, delete.
- Material: set base color, roughness, metallic and supported texture slots.
- Lighting: set bounded light parameters and environment settings.
- Animation: create/select clip, set supported keyframes, adjust supported rig/facial channels.
- VFX: set bounded particle and volumetric-weather parameters, start/stop preview.

No operation may accept raw C++, Java, Python, shell text, arbitrary file paths, or unbounded scripts.

## Undo and atomicity

Every successful mutation must enter the same editor history used by the UI. Multi-field changes are one transaction. A failed operation must leave the scene unchanged; if a backend callback partially mutates state, its compensation callback must restore the prior state. AI operations must not bypass `SceneEditor::execute`, `executeGuarded`, or `executeTransaction`.

The existing `applyAiPrompt` path currently dispatches deterministic AI plans through `ScriptingSystem::execute`; it must be migrated to typed editor commands before it can be advertised as undoable AI control. Do not treat a successful scripting call as proof that undo history was updated.

## Permissions and confirmation

Default permission profile is read-only. A user must explicitly enable each mutation capability for the active session.

| Operation | Default | Confirmation |
|---|---|---|
| Inspect scene / selection / history | Allow | No |
| Create or adjust a non-destructive object | Deny until enabled | Preview + Apply |
| Change material, light, animation or VFX values | Deny until enabled | Preview + Apply |
| Duplicate or reparent | Deny until enabled | Preview + Apply |
| Delete object(s), clear scene, overwrite project, or bulk replace | Deny | Separate explicit confirmation naming affected objects |
| Execute arbitrary code, shell, or filesystem commands | Never exposed | Not applicable |

Approval is short-lived, bound to the proposal ID, session ID, revision, and exact operation digest. A stale proposal or changed scene revision must be rejected and previewed again. Destructive operations require a second confirmation in the editor UI; an MCP caller cannot self-approve.

## Secure OpenAI / MCP connection

- The MCP adapter is a local stdio server for the MCP host. If a remote transport is later added, require TLS and authenticated, scoped sessions.
- Keep OpenAI API credentials in the MCP host's secret store or environment, never in Android resources, Gradle files, logs, source code, or project archives.
- Bind the Android bridge to loopback by default. For desktop-to-phone access, use an authenticated pairing flow and encrypted transport; do not expose an unauthenticated LAN listener.
- Pairing tokens must be random, revocable, short-lived, and stored using platform secure storage. Do not log tokens or prompts containing secrets.
- Validate message size, schema, numeric ranges, entity ownership, revision, and capability on both sides of the bridge.
- Rate-limit requests and apply timeouts. Reject unknown tool names and unknown fields.
- Treat model output as untrusted proposals. Never execute model-generated scripts or tool arguments without schema validation and policy checks.

## Acceptance tests

1. Inspect a scene after an edit but before save; the changed value appears and `dirty=true`.
2. Save the project; `saved_revision` advances and `dirty=false`.
3. Propose and apply a transform; the scene changes and one Undo restores the exact previous transform.
4. Redo restores the AI-authored transform.
5. A failed or stale proposal does not mutate the scene or history.
6. Delete and bulk operations are blocked without the editor-side confirmation.
7. A read-only session cannot call mutation tools.
8. Android and desktop snapshots use the same schema and report their platform/capabilities.
9. Requests with oversized payloads, invalid numbers, unknown entity IDs, expired approvals, or wrong revisions are rejected.
10. No credential is present in APK contents, desktop artifacts, logs, or repository history.

## Implemented portable foundation

The branch now contains `EditorMcpSession` (`editor_mcp_session.hpp/.cpp`) and a regression demo. It provides:

- Live in-memory scene snapshots, including current unsaved node state.
- A deterministic scene fingerprint that detects edits made through direct mutable scene-node access when the next snapshot or proposal is requested.
- Session and saved revisions, dirty state, current selection, and undo/redo labels.
- An opt-in mutation permission gate.
- Typed rename, transform, and subtree-delete proposals with affected-entity previews.
- Revision-bound proposals that are invalidated when the scene changes.
- Explicit apply confirmation, plus a separate destructive confirmation for subtree deletion.
- Undoable execution through `SceneEditor` / `SceneEditorBridge`.

This is a portable policy/session core, not an MCP server. The confirmation booleans are trusted only as inputs from a future authenticated adapter that must obtain approval from the editor UI; they are not a substitute for transport authentication or UI confirmation. The current snapshot covers scene nodes and editor history, not complete material, light, animation, and VFX state.

## Remaining integration gaps

The Android native target now owns an `EditorMcpSession` instance and exposes JNI methods for live snapshots, mutation permission, typed rename/transform/delete proposals, and apply. Successful Android project save/load paths update the session's saved fingerprint. The Android View menu includes an MCP Bridge panel for live inspection and an explicit mutation-permission toggle. The desktop shell also owns the same portable session core; F1 prints a live snapshot and F2 toggles the local mutation-permission gate. These are platform-local integration points, not a cross-process transport.

Still required: material/light/animation/VFX snapshot DTOs and typed operations; per-capability permission scopes; a real Android confirmation surface; a desktop confirmation panel; authenticated pairing and secure transport; integration with the existing read-only stdio MCP server merged from PR #62; and end-to-end cross-process tests. The merged PR #62 server reads saved project files and is not yet connected to this live in-memory session. The Android UI already exposes material, lighting, animation and VFX controls, but external AI/MCP access is not yet connected to those controls. The desktop target remains a viewport shell and does not yet have editor parity.


## Authenticated loopback adapter foundation (in progress)

`tools/mcp_server/live_bridge.py` now contains a standard-library-only Python client for a narrowly allow-listed editor bridge protocol. It requires a 32–4096-byte `CINEMATIC_BRIDGE_TOKEN`, restricts the destination to `127.0.0.1`, validates a fresh 32-byte server challenge, and proves possession of the token using HMAC-SHA256. It uses bounded newline-delimited JSON frames, request IDs, timeouts, strict result shapes, and an allow-list of inspection/proposal/apply method names. `test_live_bridge.py` exercises successful authentication and rejects short tokens, non-loopback hosts, and unapproved methods.

This is the authenticated MCP-adapter client and its protocol contract only. It does not yet create a native listener, perform Android/desktop pairing or secure token storage, or connect the existing MCP `tools/call` dispatcher to the live client. Therefore live MCP calls still cannot reach the editor until the native endpoint and dispatcher integration are implemented. Material, lighting, animation and VFX operation DTOs and UI approvals are also still outstanding.


## Android authenticated MCP bridge implementation

The Android app now includes a loopback-only Java endpoint on `127.0.0.1:39741`. It uses a fresh 32-byte nonce for each connection and verifies HMAC-SHA256 proofs with constant-time comparison. The pairing token is generated randomly when the user starts the bridge, shown once for copying into the MCP host environment, held only for the active bridge session, and revoked when the bridge stops or the activity is destroyed. The listener is not exposed on the LAN.

The Android MCP Bridge panel starts/stops the endpoint and enables the session mutation gate. The endpoint dispatches editor requests onto the GL thread. Every operation proposal is shown to the user in an Android approval dialog before apply; subtree deletion additionally requires a second destructive confirmation. The currently implemented typed operation families are:
- Scene rename, transform and subtree deletion through `EditorMcpSession`.
- Material base color, roughness and metallic through the existing undoable material command.
- Directional-light intensity through a new undoable editor command.
- Facial-control and rig-bone rotation through existing undoable animation commands.
- Particle-emitter settings through a new undoable VFX editor command.

The Python stdio MCP server now advertises live session, scene, selection and history inspection plus propose/apply tools. It forwards these over the authenticated loopback protocol when `CINEMATIC_BRIDGE_TOKEN` is configured. The older saved-project inspection tools remain available without a running editor.

The endpoint and adapter are now connected for Android. The Linux desktop SDL editor now has its own authenticated loopback endpoint on port 39741 and an editor-thread approval surface. It shares the Python MCP adapter protocol and portable `EditorMcpSession` policy core. Desktop currently exposes live scene/session/selection/history inspection and typed rename, transform and subtree-delete proposals; material, lighting, animation and VFX mutation parity is not yet implemented on desktop. Android build and MCP test workflows must pass before this integration is considered validated. Physical-device pairing and user-confirmation testing remain required.


## Desktop authenticated bridge (Linux SDL editor)

The Linux desktop target now builds a native authenticated loopback listener using
OpenSSL HMAC-SHA256 and a bounded JSON frame parser. It binds only to
`127.0.0.1:39741`, creates a fresh 32-byte challenge for each connection,
compares proofs in constant time, limits frames to 1 MiB, and accepts only the
same six allow-listed bridge methods as the Android adapter. The socket worker
queues requests; scene/session access and all mutation calls run on the SDL
editor thread.

Start the desktop editor with the same `CINEMATIC_BRIDGE_TOKEN` environment
variable used by the Python MCP host. The token must be 32–4096 bytes. For
example, in a local terminal:

```sh
export CINEMATIC_BRIDGE_TOKEN='use-a-private-random-token-of-at-least-32-bytes'
./cinematic_desktop_editor
```

In the desktop editor, press **F2** to enable or disable MCP mutation permission.
Inspection is available while the bridge is running; mutation proposals are
rejected until permission is enabled. Applying a proposal pauses for an explicit
editor decision: press **Y** to apply or **N** to reject. A subtree deletion
requires a second **Y** confirmation. Successful scene changes go through
`EditorMcpSession` and the editor command history, so Undo/Redo remains the
same history used by the editor. The editor window title displays the pending
operation and confirmation instructions.

The current desktop adapter supports live session, scene, selection and history
inspection, plus rename, transform and subtree-delete operations. Desktop
material, lighting, animation and VFX mutation tools report unavailable
capabilities rather than pretending to apply unsupported operations. The
desktop build now requires SDL2, OpenSSL development headers and
nlohmann-json 3.10 or newer.

The Linux desktop CI workflow compiles the integrated target. This is compile
coverage only; it does not replace interactive approval, loopback authentication,
undo/redo, or physical Android end-to-end testing.
