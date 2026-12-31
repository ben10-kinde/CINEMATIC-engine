# CINEMATIC MCP server

CINEMATIC exposes a dependency-free Model Context Protocol (MCP) server over
stdio. It can inspect saved project files without a running editor and, when
paired with an Android or Linux desktop editor, forward live inspection and supported typed mutation
proposals over an authenticated loopback connection.

## Requirements

- Python 3.10 or newer.
- A local MCP host that can launch a stdio server.
- For live editor tools: either the Android app with **View → MCP Bridge → Start Secure Bridge** active, or the Linux SDL desktop editor started with `CINEMATIC_BRIDGE_TOKEN` set.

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

## Pairing and start-up

**Android:** Open CINEMATIC → View → MCP Bridge → Start Secure Bridge. Copy
the one-time token into `CINEMATIC_BRIDGE_TOKEN` in the Termux environment
used by the MCP host. Stop the bridge to revoke it.

**Linux desktop:** Start the desktop editor with `CINEMATIC_BRIDGE_TOKEN` set
to a private random token of at least 32 bytes. Press **F2** inside the editor
to enable or disable MCP mutation permission. Applying a proposal requires
editor confirmation; subtree deletion requires a second confirmation. Stop
the editor to revoke the active token.

In either case, launch the stdio MCP adapter with the same token in its
environment:

```sh
export CINEMATIC_BRIDGE_TOKEN='paste-the-private-token'
python3 tools/mcp_server/server.py --project-root /absolute/path/to/project
```

Both native endpoints bind only to `127.0.0.1:39741`; neither is a LAN
service. Android generates a fresh one-session token in the app. Desktop uses
the private token supplied to its process environment. Keep tokens out of
source control, project files, APK resources, logs and command-line arguments.

**Platform boundary:** Android supports scene, material, lighting, animation
and VFX typed operations. Linux desktop currently supports live
scene/session/selection/history inspection and typed scene rename, transform
and subtree deletion. Desktop material, lighting, animation and VFX mutation
operations are not yet supported. Both platforms require runtime end-to-end
verification; Android pairing and confirmation still require physical-device
testing.

## Tests

```sh
python3 -m unittest discover -s tools/mcp_server -p 'test_*.py' -v
```

The server does not expose shell execution, arbitrary scripting, arbitrary
filesystem writes, or raw code execution. The AI host owns model credentials;
do not place API keys in this server or in the Android app.
