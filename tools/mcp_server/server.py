#!/usr/bin/env python3
"""CINEMATIC Engine MCP server (stdio transport, Python standard library only).

Saved-project and asset inspection remain read-only. When an authenticated
loopback editor bridge is available, the server also exposes live session,
scene, selection and history inspection plus typed two-phase mutation proposals.
The Android editor owns final approval and applies changes through undoable
commands; the MCP host never edits project files directly.
"""
from __future__ import annotations

import argparse
import json
import math
import os
import shlex
import sys
from pathlib import Path

from live_bridge import AuthenticatedEditorBridge, BridgeError
from typing import Any

PROTOCOL_VERSION = "2024-11-05"
SERVER_NAME = "cinematic-engine"
SERVER_VERSION = "0.1.0"
MAX_ENTRIES = 5000
MAX_ASSET_BYTES = 512 * 1024 * 1024
ASSET_EXTENSIONS = {
    ".obj", ".stl", ".gltf", ".glb", ".fbx", ".dae",
    ".png", ".jpg", ".jpeg", ".webp", ".ppm", ".wav", ".ogg",
    ".mp3", ".flac", ".anim", ".cinanim",
}


class ProjectAccessError(Exception):
    pass


class ProjectInspector:
    def __init__(self, root: Path):
        self.root = root.resolve(strict=True)
        if not self.root.is_dir():
            raise ProjectAccessError("Project root must be a directory")

    def _files(self) -> list[Path]:
        files: list[Path] = []
        try:
            for current, dirs, names in os.walk(self.root, followlinks=False):
                dirs[:] = sorted(
                    d for d in dirs
                    if not d.startswith(".")
                    and not (Path(current) / d).is_symlink()
                )
                for name in sorted(names):
                    path = Path(current) / name
                    if name.startswith(".") or path.is_symlink():
                        continue
                    try:
                        resolved = path.resolve(strict=True)
                        resolved.relative_to(self.root)
                        if resolved.is_file():
                            files.append(resolved)
                    except (OSError, ValueError):
                        continue
                    if len(files) >= MAX_ENTRIES:
                        return files
        except OSError as exc:
            raise ProjectAccessError(f"Cannot inspect project: {exc}") from exc
        return files

    def summary(self) -> dict[str, Any]:
        files = self._files()
        extensions: dict[str, int] = {}
        total_bytes = 0
        assets = 0
        for path in files:
            suffix = path.suffix.lower()
            extensions[suffix or "[no extension]"] = (
                extensions.get(suffix or "[no extension]", 0) + 1
            )
            try:
                total_bytes += path.stat().st_size
            except OSError:
                pass
            if suffix in ASSET_EXTENSIONS:
                assets += 1
        return {
            "project_root": str(self.root),
            "files_scanned": len(files),
            "scan_truncated": len(files) >= MAX_ENTRIES,
            "asset_files": assets,
            "total_file_bytes": total_bytes,
            "extensions": dict(sorted(extensions.items())),
            "mode": "read-only",
        }

    def list_assets(self, category: str = "all", limit: int = 100) -> dict[str, Any]:
        categories = {
            "models": {".obj", ".stl", ".gltf", ".glb", ".fbx", ".dae"},
            "textures": {".png", ".jpg", ".jpeg", ".webp", ".ppm"},
            "audio": {".wav", ".ogg", ".mp3", ".flac"},
            "animations": {".anim", ".cinanim"},
            "all": ASSET_EXTENSIONS,
        }
        if category not in categories:
            raise ProjectAccessError("category must be all, models, textures, audio, or animations")
        if not isinstance(limit, int) or isinstance(limit, bool) or not 1 <= limit <= 500:
            raise ProjectAccessError("limit must be an integer from 1 to 500")
        found = []
        truncated = False
        for path in self._files():
            if path.suffix.lower() not in categories[category]:
                continue
            try:
                size = path.stat().st_size
                relative = path.relative_to(self.root).as_posix()
            except OSError:
                continue
            if len(found) == limit:
                truncated = True
                break
            found.append({"path": relative, "type": path.suffix.lower(), "bytes": size})
        return {"category": category, "assets": found, "truncated": truncated}

    def scene_snapshot(self) -> dict[str, Any]:
        """Read the last saved scene using CINEMATIC_SCENE v1-v3 format."""
        path = self.root / "scene" / "main.scene"
        try:
            resolved = path.resolve(strict=True)
            resolved.relative_to(self.root)
            if not resolved.is_file() or resolved.stat().st_size > 32 * 1024 * 1024:
                raise ProjectAccessError("Saved scene is missing, not a regular file, or exceeds 32 MiB")
            lines = resolved.read_text(encoding="utf-8").splitlines()
        except (OSError, UnicodeError, ValueError) as exc:
            raise ProjectAccessError(f"Cannot read saved scene: {exc}") from exc
        if len(lines) < 2:
            raise ProjectAccessError("Saved scene is incomplete")
        header = lines[0].split()
        if len(header) != 2 or header[0] != "CINEMATIC_SCENE":
            raise ProjectAccessError("Unsupported scene file header")
        try:
            version = int(header[1])
            count = int(lines[1].strip())
        except ValueError as exc:
            raise ProjectAccessError("Invalid scene version or entity count") from exc
        if version not in (1, 2, 3) or not 0 <= count <= 100000:
            raise ProjectAccessError("Unsupported scene version or entity count outside limits")
        if len(lines) != count + 2:
            raise ProjectAccessError("Scene entity count does not match file contents")

        entities: list[dict[str, Any]] = []
        by_id: dict[int, dict[str, Any]] = {}
        for line_number, line in enumerate(lines[2:], start=3):
            try:
                fields = shlex.split(line, posix=True)
                expected = 13 + (version >= 2) + (version >= 3)
                if len(fields) != expected:
                    raise ValueError("wrong field count")
                entity_id, parent_id, kind = map(int, fields[:3])
                name = fields[3]
                values = [float(value) for value in fields[4:13]]
                material_id = int(fields[13]) if version >= 2 else 0
                mesh_asset_id = int(fields[14]) if version >= 3 else 0
                if entity_id <= 0 or parent_id < 0 or kind not in (0, 1, 2, 3):
                    raise ValueError("invalid identity, parent, or node kind")
                if not name or not all(math.isfinite(value) for value in values):
                    raise ValueError("empty name or non-finite transform")
                if material_id < 0 or mesh_asset_id < 0:
                    raise ValueError("negative asset identity")
                if entity_id in by_id:
                    raise ValueError("duplicate entity ID")
                entity = {
                    "id": entity_id, "parent_id": parent_id, "name": name,
                    "kind": {0: "empty", 1: "mesh", 2: "camera", 3: "light"}[kind],
                    "position": values[0:3], "rotation_euler_radians": values[3:6],
                    "scale": values[6:9], "material_id": material_id,
                    "mesh_asset_id": mesh_asset_id,
                }
                entities.append(entity)
                by_id[entity_id] = entity
            except (ValueError, IndexError) as exc:
                raise ProjectAccessError(f"Invalid scene entity on line {line_number}: {exc}") from exc

        for entity in entities:
            parent_id = entity["parent_id"]
            if parent_id and parent_id not in by_id:
                raise ProjectAccessError(f"Entity {entity['id']} references missing parent {parent_id}")
            seen: set[int] = set()
            current = entity["id"]
            while current:
                if current in seen:
                    raise ProjectAccessError(f"Hierarchy cycle detected at entity {current}")
                seen.add(current)
                current = by_id[current]["parent_id"]
        return {
            "source": "saved_scene_snapshot",
            "live_editor_state": False,
            "scene_version": version,
            "entity_count": len(entities),
            "entities": entities,
            "mode": "read-only",
        }

    def get_scene_entity(self, entity_id: int) -> dict[str, Any]:
        if not isinstance(entity_id, int) or isinstance(entity_id, bool) or entity_id <= 0:
            raise ProjectAccessError("entity_id must be a positive integer")
        snapshot = self.scene_snapshot()
        for entity in snapshot["entities"]:
            if entity["id"] == entity_id:
                return {"source": snapshot["source"], "live_editor_state": False, "entity": entity}
        raise ProjectAccessError(f"Scene entity {entity_id} was not found")


def tool_specs() -> list[dict[str, Any]]:
    return [
        {
            "name": "project_inspect",
            "description": "Return a bounded inventory of the opened CINEMATIC project. Read-only.",
            "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
        },
        {
            "name": "scene_inspect",
            "description": "Inspect the last saved CINEMATIC scene, including entity hierarchy and transforms. This is not live editor state. Read-only.",
            "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
        },
        {
            "name": "scene_get_entity",
            "description": "Get one entity from the last saved CINEMATIC scene by numeric entity ID. Read-only.",
            "inputSchema": {"type": "object", "properties": {"entity_id": {"type": "integer", "minimum": 1}}, "required": ["entity_id"], "additionalProperties": False},
        },
        {
            "name": "cinematic_get_session",
            "description": "Inspect the running editor live session, including unsaved changes, when an authenticated bridge is connected.",
            "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
        },
        {
            "name": "cinematic_inspect_live_scene",
            "description": "Inspect the running editor live in-memory scene, not the last saved file.",
            "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
        },
        {
            "name": "cinematic_inspect_selection",
            "description": "Inspect the running editor current selection.",
            "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
        },
        {
            "name": "cinematic_get_history",
            "description": "Inspect undo and redo availability in the running editor.",
            "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
        },
        {
            "name": "cinematic_propose_operation",
            "description": "Create a non-mutating typed proposal in the running editor.",
            "inputSchema": {
                "type": "object", "required": ["operation"], "additionalProperties": False,
                "properties": {"operation": {"oneOf": [
                    {"type": "object", "properties": {"kind": {"const": "rename"}, "entity_id": {"type": "integer", "minimum": 1}, "name": {"type": "string", "minLength": 1, "maxLength": 128}}, "required": ["kind", "entity_id", "name"], "additionalProperties": False},
                    {"type": "object", "properties": {"kind": {"const": "delete"}, "entity_id": {"type": "integer", "minimum": 1}}, "required": ["kind", "entity_id"], "additionalProperties": False},
                    {"type": "object", "properties": {"kind": {"const": "transform"}, "entity_id": {"type": "integer", "minimum": 1}, "position": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3}, "rotation": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3}, "scale": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3}}, "required": ["kind", "entity_id", "position", "rotation", "scale"], "additionalProperties": False},
                    {"type": "object", "properties": {"kind": {"const": "material"}, "entity_id": {"type": "integer", "minimum": 1}, "base_color": {"type": "array", "items": {"type": "number", "minimum": 0, "maximum": 1}, "minItems": 3, "maxItems": 3}, "roughness": {"type": "number", "minimum": 0, "maximum": 1}, "metallic": {"type": "number", "minimum": 0, "maximum": 1}}, "required": ["kind", "entity_id", "base_color", "roughness", "metallic"], "additionalProperties": False},
                    {"type": "object", "properties": {"kind": {"const": "lighting"}, "intensity": {"type": "number", "minimum": 0, "maximum": 3}}, "required": ["kind", "intensity"], "additionalProperties": False},
                    {"type": "object", "properties": {"kind": {"const": "animation"}, "entity_id": {"type": "integer", "minimum": 1}, "channel": {"enum": ["facial_control", "bone_rotation"]}, "name": {"type": "string", "maxLength": 64}, "value": {"type": "number"}, "bone_index": {"type": "integer", "minimum": 0}, "rotation": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3}}, "required": ["kind", "entity_id", "channel"], "additionalProperties": False},
                    {"type": "object", "properties": {"kind": {"const": "vfx"}, "emission_rate": {"type": "number", "minimum": 0, "maximum": 240}, "lifetime": {"type": "number", "minimum": 0.1, "maximum": 10}, "particle_size": {"type": "number", "minimum": 0.01, "maximum": 1}, "gravity_y": {"type": "number", "minimum": -20, "maximum": 20}, "maximum_particles": {"type": "integer", "minimum": 1, "maximum": 256}, "velocity": {"type": "array", "items": {"type": "number", "minimum": -20, "maximum": 20}, "minItems": 3, "maxItems": 3}}, "required": ["kind", "emission_rate", "lifetime", "particle_size", "gravity_y", "maximum_particles", "velocity"], "additionalProperties": False},
                    {"type": "object", "properties": {"kind": {"const": "weather"}, "density": {"type": "number", "minimum": 0, "maximum": 1}, "wind_x": {"type": "number", "minimum": -3, "maximum": 3}, "wind_z": {"type": "number", "minimum": -3, "maximum": 3}, "steps": {"type": "integer", "minimum": 0, "maximum": 8}}, "required": ["kind", "density", "wind_x", "wind_z", "steps"], "additionalProperties": False}
                ]}}
            },
        },
        {
            "name": "cinematic_apply_operation",
            "description": "Request application of a proposal; the editor must independently obtain user approval.",
            "inputSchema": {"type": "object", "properties": {"proposal_id": {"type": "integer", "minimum": 1}}, "required": ["proposal_id"], "additionalProperties": False},
        },
        {
            "name": "asset_list",
            "description": "List supported model, texture, audio, or animation files in the project. Read-only.",
            "inputSchema": {
                "type": "object",
                "properties": {
                    "category": {"type": "string", "enum": ["all", "models", "textures", "audio", "animations"]},
                    "limit": {"type": "integer", "minimum": 1, "maximum": 500, "default": 100},
                },
                "additionalProperties": False,
            },
        },
    ]


class MCPServer:
    def __init__(self, inspector: ProjectInspector, bridge: AuthenticatedEditorBridge | None = None):
        self.inspector = inspector
        self.bridge = bridge

    def dispatch(self, message: dict[str, Any]) -> dict[str, Any] | None:
        if message.get("jsonrpc") != "2.0":
            return self._error(message.get("id"), -32600, "Invalid JSON-RPC request")
        method = message.get("method")
        request_id = message.get("id")
        params = message.get("params") or {}
        if method == "notifications/initialized":
            return None
        if method == "initialize":
            return self._result(request_id, {
                "protocolVersion": PROTOCOL_VERSION,
                "capabilities": {"tools": {}, "resources": {"subscribe": False, "listChanged": False}},
                "serverInfo": {"name": SERVER_NAME, "version": SERVER_VERSION},
                "instructions": "Saved project inspection is read-only. When an authenticated Android or Linux desktop editor bridge is paired, live scene inspection and supported typed, undoable editor proposals are available. Desktop currently supports scene rename, transform and deletion; Android supports additional material, lighting, animation and VFX operations. Each mutation requires confirmation in the editor UI; destructive deletion requires a second confirmation. No shell, arbitrary scripting, or filesystem mutation tools are exposed.",
            })
        if method == "ping":
            return self._result(request_id, {})
        if method == "tools/list":
            return self._result(request_id, {"tools": tool_specs()})
        if method == "resources/list":
            return self._result(request_id, {"resources": [{
                "uri": "cinematic://project/summary",
                "name": "CINEMATIC project summary",
                "description": "Current read-only project file inventory.",
                "mimeType": "application/json",
            }]})
        if method == "resources/read":
            if params.get("uri") != "cinematic://project/summary":
                return self._error(request_id, -32602, "Unknown resource URI")
            return self._result(request_id, {"contents": [{
                "uri": "cinematic://project/summary",
                "mimeType": "application/json",
                "text": json.dumps(self.inspector.summary(), indent=2),
            }]})
        if method == "tools/call":
            name = params.get("name")
            args = params.get("arguments") or {}
            try:
                if not isinstance(args, dict):
                    raise ProjectAccessError("arguments must be an object")
                if name == "project_inspect":
                    if args:
                        raise ProjectAccessError("project_inspect accepts no arguments")
                    data = self.inspector.summary()
                elif name == "scene_inspect":
                    if args:
                        raise ProjectAccessError("scene_inspect accepts no arguments")
                    data = self.inspector.scene_snapshot()
                elif name == "scene_get_entity":
                    if set(args) != {"entity_id"}:
                        raise ProjectAccessError("scene_get_entity requires only entity_id")
                    data = self.inspector.get_scene_entity(args["entity_id"])
                elif name in {"cinematic_get_session", "cinematic_inspect_live_scene", "cinematic_inspect_selection", "cinematic_get_history"}:
                    if args:
                        raise ProjectAccessError(name + " accepts no arguments")
                    if self.bridge is None:
                        raise ProjectAccessError("No authenticated live editor bridge is connected")
                    method = {"cinematic_get_session": "session.inspect", "cinematic_inspect_live_scene": "scene.inspect", "cinematic_inspect_selection": "selection.inspect", "cinematic_get_history": "history.inspect"}[name]
                    data = self.bridge.request(method)
                elif name == "cinematic_propose_operation":
                    if set(args) != {"operation"} or not isinstance(args["operation"], dict):
                        raise ProjectAccessError("cinematic_propose_operation requires one operation object")
                    if self.bridge is None:
                        raise ProjectAccessError("No authenticated live editor bridge is connected")
                    data = self.bridge.request("operation.propose", {"operation": args["operation"]})
                elif name == "cinematic_apply_operation":
                    proposal_id = args.get("proposal_id")
                    if set(args) != {"proposal_id"} or not isinstance(proposal_id, int) or isinstance(proposal_id, bool) or proposal_id <= 0:
                        raise ProjectAccessError("cinematic_apply_operation requires a positive proposal_id")
                    if self.bridge is None:
                        raise ProjectAccessError("No authenticated live editor bridge is connected")
                    data = self.bridge.request("operation.apply", {"proposal_id": proposal_id})
                elif name == "asset_list":
                    unknown = set(args) - {"category", "limit"}
                    if unknown:
                        raise ProjectAccessError("Unknown arguments: " + ", ".join(sorted(unknown)))
                    data = self.inspector.list_assets(args.get("category", "all"), args.get("limit", 100))
                else:
                    return self._error(request_id, -32602, "Unknown tool")
                return self._result(request_id, {
                    "content": [{"type": "text", "text": json.dumps(data, indent=2)}],
                    "structuredContent": data,
                    "isError": False,
                })
            except (ProjectAccessError, BridgeError, OSError) as exc:
                return self._result(request_id, {
                    "content": [{"type": "text", "text": str(exc)}],
                    "isError": True,
                })
        return self._error(request_id, -32601, "Method not found")

    @staticmethod
    def _result(request_id: Any, result: dict[str, Any]) -> dict[str, Any]:
        return {"jsonrpc": "2.0", "id": request_id, "result": result}

    @staticmethod
    def _error(request_id: Any, code: int, message: str) -> dict[str, Any]:
        return {"jsonrpc": "2.0", "id": request_id, "error": {"code": code, "message": message}}


def main() -> int:
    parser = argparse.ArgumentParser(description="CINEMATIC Engine MCP server")
    parser.add_argument("--project-root", required=True, help="Path to the opened CINEMATIC project")
    args = parser.parse_args()
    try:
        inspector = ProjectInspector(Path(args.project_root))
    except (OSError, ProjectAccessError) as exc:
        print(f"cinematic-mcp: {exc}", file=sys.stderr)
        return 2
    bridge = None
    if os.environ.get("CINEMATIC_BRIDGE_TOKEN"):
        try:
            bridge = AuthenticatedEditorBridge()
        except BridgeError as exc:
            print(f"cinematic-mcp: live bridge disabled: {exc}", file=sys.stderr)
    server = MCPServer(inspector, bridge)
    for line in sys.stdin:
        try:
            message = json.loads(line)
            if not isinstance(message, dict):
                raise ValueError("request must be a JSON object")
            response = server.dispatch(message)
            if response is not None:
                sys.stdout.write(json.dumps(response, separators=(",", ":")) + "\n")
                sys.stdout.flush()
        except (json.JSONDecodeError, ValueError) as exc:
            response = MCPServer._error(None, -32700, f"Parse error: {exc}")
            sys.stdout.write(json.dumps(response, separators=(",", ":")) + "\n")
            sys.stdout.flush()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
