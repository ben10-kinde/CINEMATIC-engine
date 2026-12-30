# CINEMATIC MCP server

This folder contains a dependency-free Model Context Protocol server using the
MCP stdio transport. It is the first integration slice for connecting an MCP
client (including an AI host) to a CINEMATIC project.

## Current capabilities

- `project_inspect`: bounded inventory of the selected project directory.
- `asset_list`: list supported model, texture, audio, and animation files.
- `scene_inspect`: inspect the last saved `scene/main.scene` hierarchy and entity transforms.
- `scene_get_entity`: inspect one saved scene entity by ID.
- `cinematic://project/summary`: read-only project inventory resource.

Saved-scene inspection reads the last persisted scene snapshot. When the
authenticated bridge is configured, `editor_live_snapshot` observes the
current unsaved editor state. The bridge exposes only allow-listed scene,
transform, material, lighting, animation, particle and weather actions. It
does not expose arbitrary scripting, shell execution, or direct file writes.
Every mutation requires explicit approval in the Android editor and is routed
through native editor APIs; supported changes participate in editor undo/redo.

## Run

Requires Python 3.10+ and no third-party packages:

```sh
python3 tools/mcp_server/server.py --project-root /absolute/path/to/project
```

The process speaks newline-delimited JSON-RPC on stdin/stdout. Diagnostics are
written to stderr so stdout remains protocol-clean.

## Test

```sh
python3 -m unittest discover -s tools/mcp_server -p 'test_*.py' -v
```

## Connect an MCP client

Configure the AI host to launch this command as a stdio MCP server. A project
root is optional when the authenticated live-editor bridge is configured.
Do not put AI provider API keys in this server or in the Android APK; the AI
host owns model credentials.

## Live editor integration

The Android editor hosts the authenticated loopback endpoint and exposes a live
scene hierarchy snapshot. AI mutation requests are presented in an editor-owned
Approve/Reject dialog and are dispatched through existing native editor APIs.
Scene, transform, material, lighting, animation, particle-emitter and weather
operations are restricted to a fixed allow-list; native editor commands provide
undo/redo for the exposed mutation operations.


## Authenticated live-editor bridge client

`editor_bridge.py` defines the versioned client contract for a live editor
endpoint. It accepts only an HTTP loopback URL, requires a bearer token of at
least 32 characters, bounds request/response sizes and timeouts, and rejects
unknown actions. Never expose this endpoint on a LAN interface or put the token
in source control, command history, or an APK.

The editor endpoint contract is:

- `POST /mcp/bridge/v1` with
  `Authorization: Bearer <session-token>` and JSON protocol
  `cinematic-editor-bridge/1`.
- `scene.snapshot` returns `status: ok` and a live `snapshot`.
- `action.request` includes a unique request ID, an allow-listed action and
  validated arguments. The editor must display the request to the user and
  return `approval_state: pending`, `approved`, `rejected`, or `expired`.
- `action.status` lets the MCP client poll a pending request by its opaque ID;
  approved, rejected, and expired outcomes are reported distinctly. Only an
  editor-reported approved result is returned as approved.
- The editor, not the MCP caller, is authoritative for approval. An action may
  execute only after explicit user approval in the editor and must be committed
  through the editor's undoable command/transaction system.

To enable the client, launch the stdio server with `--editor-bridge-url http://127.0.0.1:8765` and set `CINEMATIC_EDITOR_BRIDGE_TOKEN` in the process environment. The token is never passed as a command-line argument. The Android editor now hosts this endpoint on loopback port 8765, creates a fresh
session token on launch, and shows a per-action Approve/Reject dialog. Open
**HELP → AI Bridge Pairing** in the editor to copy the token. The endpoint is
bound to 127.0.0.1, so a local MCP process on the same Android device (for
example, Termux) can connect without exposing the editor to the LAN.

For bridge-only mode, where the project directory is private to the Android
app and cannot be read by Termux, launch:

```sh
export CINEMATIC_EDITOR_BRIDGE_TOKEN='paste-the-session-token'
python3 tools/mcp_server/server.py --editor-bridge-url http://127.0.0.1:8765
```

The MCP process advertises live editor tools only when this authenticated
bridge is configured. The Android endpoint and MCP client have compiled
successfully in CI, and the APK artifact is available from GitHub Actions.
Physical-device pairing and end-to-end approval testing remain necessary
before claiming runtime verification on a specific phone.
