#!/usr/bin/env python3
"""CINEMATIC Engine MCP server with read-only inspection and optional bridge tools.

The bridge client is enabled only when an authenticated loopback editor endpoint
is explicitly configured. Mutation requests remain pending until the editor's
own approval interface authorizes them.
"""
from __future__ import annotations

import argparse
import json
import math
import os
import shlex
import sys
from pathlib import Path
from typing import Any

from editor_bridge import ALLOWED_ACTIONS, EditorBridgeClient, EditorBridgeError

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


def tool_specs(bridge_enabled: bool = False, inspector_enabled: bool = True) -> list[dict[str, Any]]:
    tools: list[dict[str, Any]] = []
    if inspector_enabled:
        tools.extend([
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
        ])
    if bridge_enabled:
        tools.extend([
            {"name": "editor_live_snapshot", "description": "Read the current live editor scene through the authenticated local editor bridge.", "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False}},
            {"name": "editor_request_action", "description": "Request an allow-listed editor action. The editor must show an approval prompt; pending or rejected requests never execute.", "inputSchema": {"type": "object", "properties": {"action": {"type": "string", "enum": sorted(ALLOWED_ACTIONS)}, "arguments": {"type": "object"}}, "required": ["action", "arguments"], "additionalProperties": False}},
            {"name": "editor_action_status", "description": "Check whether a previously requested editor action is pending, approved, rejected, or expired.", "inputSchema": {"type": "object", "properties": {"request_id": {"type": "string", "minLength": 16, "maxLength": 128}}, "required": ["request_id"], "additionalProperties": False}},
        ])
    return tools


class MCPServer:
    def __init__(self, inspector: ProjectInspector | None, bridge: EditorBridgeClient | None = None):
        self.inspector = inspector
        self.bridge = bridge

    def dispatch(self, message: dict[str, Any]) -> dict[str, Any] | None:
        if message.get("jsonrpc") != "2.0":
            return self._error(message.get("id"), -32600, "Invalid JSON-RPC request")
        method = message.get("method")
        request_id = message.get("id")
        params = message.get("params", {})
        if not isinstance(params, dict):
            return self._error(request_id, -32602, "params must be an object")
        if method == "notifications/initialized":
            return None
        if method == "initialize":
            return self._result(request_id, {
                "protocolVersion": PROTOCOL_VERSION,
                "capabilities": {"tools": {}, "resources": {"subscribe": False, "listChanged": False}},
                "serverInfo": {"name": SERVER_NAME, "version": SERVER_VERSION},
                "instructions": "Saved-project inspection is read-only. When configured, live snapshots and allow-listed action requests use an authenticated loopback editor bridge. The editor must obtain explicit user approval before any mutation; pending and rejected requests do not execute.",
            })
        if method == "ping":
            return self._result(request_id, {})
        if method == "tools/list":
            return self._result(request_id, {"tools": tool_specs(self.bridge is not None, self.inspector is not None)})
        if method == "resources/list":
            resources = [] if self.inspector is None else [{
                "uri": "cinematic://project/summary",
                "name": "CINEMATIC project summary",
                "description": "Current read-only project file inventory.",
                "mimeType": "application/json",
            }]
            return self._result(request_id, {"resources": resources})
        if method == "resources/read":
            if self.inspector is None:
                return self._error(request_id, -32602, "Project inspection is not configured")
            if params.get("uri") != "cinematic://project/summary":
                return self._error(request_id, -32602, "Unknown resource URI")
            return self._result(request_id, {"contents": [{
                "uri": "cinematic://project/summary",
                "mimeType": "application/json",
                "text": json.dumps(self.inspector.summary(), indent=2),
            }]})
        if method == "tools/call":
            name = params.get("name")
            if not isinstance(name, str) or not name:
                return self._error(request_id, -32602, "tool name must be a non-empty string")
            args = params.get("arguments", {})
            try:
                if not isinstance(args, dict):
                    raise ProjectAccessError("arguments must be an object")
                if name in {"project_inspect", "scene_inspect", "scene_get_entity", "asset_list"} and self.inspector is None:
                    raise ProjectAccessError("Project inspection is not configured")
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
                elif name == "asset_list":
                    unknown = set(args) - {"category", "limit"}
                    if unknown:
                        raise ProjectAccessError("Unknown arguments: " + ", ".join(sorted(unknown)))
                    data = self.inspector.list_assets(args.get("category", "all"), args.get("limit", 100))
                elif name in {"editor_live_snapshot", "editor_request_action", "editor_action_status"}:
                    if self.bridge is None:
                        raise ProjectAccessError("Authenticated live editor bridge is not configured")
                    if name == "editor_live_snapshot":
                        if args:
                            raise ProjectAccessError("editor_live_snapshot accepts no arguments")
                        data = self.bridge.live_snapshot()
                    elif name == "editor_request_action":
                        if set(args) != {"action", "arguments"}:
                            raise ProjectAccessError("editor_request_action requires action and arguments")
                        data = self.bridge.request_action(args["action"], args["arguments"])
                    else:
                        if set(args) != {"request_id"}:
                            raise ProjectAccessError("editor_action_status requires request_id")
                        data = self.bridge.action_status(args["request_id"])
                else:
                    return self._error(request_id, -32602, "Unknown tool")
                return self._result(request_id, {
                    "content": [{"type": "text", "text": json.dumps(data, indent=2)}],
                    "structuredContent": data,
                    "isError": False,
                })
            except (ProjectAccessError, EditorBridgeError) as exc:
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
    parser.add_argument("--project-root", help="Optional path to a project directory accessible to this process")
    parser.add_argument("--editor-bridge-url", help="Optional loopback editor bridge URL, e.g. http://127.0.0.1:8765")
    args = parser.parse_args()
    try:
        inspector = ProjectInspector(Path(args.project_root)) if args.project_root else None
        bridge = None
        if args.editor_bridge_url:
            token = os.environ.get("CINEMATIC_EDITOR_BRIDGE_TOKEN", "")
            bridge = EditorBridgeClient(args.editor_bridge_url, token)
        if inspector is None and bridge is None:
            raise ProjectAccessError("Provide --project-root or --editor-bridge-url")
        server = MCPServer(inspector, bridge)
    except (OSError, ProjectAccessError, EditorBridgeError) as exc:
        print(f"cinematic-mcp: {exc}", file=sys.stderr)
        return 2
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
