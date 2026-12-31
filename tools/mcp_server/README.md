# CINEMATIC MCP server

CINEMATIC exposes a dependency-free Model Context Protocol (MCP) server over
stdio. It can inspect saved project files without a running editor and, when
paired with the Android editor, forward live inspection and typed mutation
proposals over an authenticated loopback connection.

## Requirements

- Python 3.10 or newer.
- A local MCP host that can launch a stdio server.
- For live editor tools: CINEMATIC running on the same Android device, with
  **View → MCP Bridge → Start Secure Bridge** active.

No third-party Python packages are required.

## Start

```sh
python3 tools/mcp_server/server.py --project-root /absolute/path/to/project
```

The process reads and writes newline-delimited JSON-RPC on stdin/stdout.
Diagnostics go to stderr; stdout is reserved for MCP protocol messages.

## Tools

Saved-project tools work without the editor:

- `project_inspect`: bounded project inventory.
- `asset_list`: supported model, texture, audio, and animation inventory.
- `scene_inspect`: last saved `scene/main.scene` hierarchy and transforms.
- `scene_get_entity`: one saved scene entity.
- `cinematic://project/summary`: read-only project summary resource.

Live tools are available only while an authenticated editor bridge is paired:

- `cinematic_get_session`: live revision, saved revision, dirty state and history flags.
- `cinematic_inspect_live_scene`: in-memory scene snapshot, including unsaved edits.
- `cinematic_inspect_selection`: current selection.
- `cinematic_get_history`: undo/redo availability and labels.
- `cinematic_propose_operation`: validate and preview a typed operation.
- `cinematic_apply_operation`: request application of a previously approved proposal.

The current typed proposal schema covers scene rename, transform and subtree
delete, plus material, directional-light, rig/facial animation, particle
emitter and volumetric-weather settings. The editor owns final approval and
applies supported changes through its editor command/history system. A delete
requires a separate destructive confirmation. An MCP caller cannot approve
its own operation. Unsupported or stale proposals fail closed.

## Android pairing

1. Open CINEMATIC and choose **View → MCP Bridge**.
2. Start the secure bridge and copy the one-time pairing token.
3. On the same Android device, set the token in the environment used to launch
   the MCP host. For example in Termux:

   ```sh
   export CINEMATIC_BRIDGE_TOKEN='paste-the-copied-token'
   python3 tools/mcp_server/server.py --project-root /absolute/path/to/project
   ```

4. Configure the MCP host to launch that command as a stdio server.
5. Stop the bridge in CINEMATIC to revoke the token. Restarting generates a
   fresh token.

The editor endpoint binds only to `127.0.0.1:39741`; it is not a LAN service.
The Python adapter requires a 32–4096-byte token, verifies a fresh 32-byte
challenge using HMAC-SHA256, restricts methods to an allow-list, and applies
bounded frames and timeouts. Keep the token out of source control, project
files, APK resources, logs and command-line arguments. The token must be
available to the MCP host process through its environment.

**Platform boundary:** live authenticated transport and approval are currently
implemented for Android. The desktop shell has the portable MCP session core
but does not yet expose a desktop authenticated endpoint or approval surface.
Do not configure desktop live MCP as supported until that work and its tests
are complete. Android pairing, live operations and confirmation still require
physical-device verification.

## Tests

```sh
python3 -m unittest discover -s tools/mcp_server -p 'test_*.py' -v
```

The server does not expose shell execution, arbitrary scripting, arbitrary
filesystem writes, or raw code execution. The AI host owns model credentials;
do not place API keys in this server or in the Android app.
