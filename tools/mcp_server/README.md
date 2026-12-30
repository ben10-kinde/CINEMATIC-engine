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

Scene inspection reads the last persisted scene snapshot. It does not observe unsaved/live editor state. The server deliberately does not expose scene mutation, arbitrary scripting,
shell execution, or file writes. Those operations must be connected to the
native editor command system with schema validation, permission checks, and
undo/redo before being made available to an AI client. This prevents an MCP
client from bypassing the editor's safety and transaction model.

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

Configure the client to launch the command above as a stdio MCP server. The
project root must be an explicitly selected directory. Do not put API keys in
this server or in the Android APK; the AI host owns model credentials.

## Next integration stage

Add a native editor bridge that exposes a narrow allow-list of undoable actions
and read-only scene snapshots. The bridge should be hosted by the running
desktop/Android editor, and the MCP server should connect to that authenticated
local endpoint rather than attempting to parse or modify engine internals.


## Live editor tools

When `CINEMATIC_BRIDGE_TOKEN` is set, the server also creates an authenticated
loopback bridge client (127.0.0.1:39741 by default). The MCP tool list includes:

- `cinematic_get_session`: live session revision and dirty state.
- `cinematic_inspect_live_scene`: live in-memory scene snapshot.
- `cinematic_inspect_selection`: current editor selection.
- `cinematic_get_history`: undo/redo state.
- `cinematic_propose_operation`: ask the editor to validate a typed proposal.
- `cinematic_apply_operation`: ask the editor to apply a previously approved proposal.

The client authenticates with HMAC-SHA256 challenge response. Set a random
32–4096 byte token in the environment shared with the native endpoint. Do not
put it in command-line arguments, project files, APK resources or source
control. The Android editor now provides this authenticated endpoint while its MCP Bridge is active. Set the copied pairing token in the MCP host process environment as `CINEMATIC_BRIDGE_TOKEN`. If the endpoint is stopped or unavailable, live tools return a safe disconnected error. Saved-scene inspection remains available independently.


## Android pairing steps

1. Open CINEMATIC on the Android device and choose **View → MCP Bridge**.
2. Choose **Start Secure Bridge**, then copy the one-time token from the dialog.
3. In a local Python 3.10+ MCP host on the same device, set the token without putting it in a project file:
   ```sh
   export CINEMATIC_BRIDGE_TOKEN='paste-the-copied-token'
   python3 tools/mcp_server/server.py --project-root /absolute/path/to/project
   ```
4. Configure the MCP host to launch that command as a stdio server. The MCP host and Android app must run on the same device because the listener is loopback-only.
5. Stop the bridge in CINEMATIC to revoke the token. Starting it again generates a new token.

The Android editor presents an approval dialog for each mutation. The stdio adapter never treats an MCP tool call itself as user consent. If the app is closed, the bridge is stopped, or the editor does not approve, the operation fails closed.
