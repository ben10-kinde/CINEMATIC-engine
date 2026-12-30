#!/usr/bin/env python3
"""CINEMATIC Engine MCP server (stdio transport, Python standard library only).

This first integration exposes bounded, read-only project and asset inspection.
Editor mutations are deliberately not exposed until the native editor bridge can
validate and undo every requested operation.
"""
from __future__ import annotations

import argparse
import json
import os
import sys
from pathlib import Path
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


def tool_specs() -> list[dict[str, Any]]:
    return [
        {
            "name": "project_inspect",
            "description": "Return a bounded inventory of the opened CINEMATIC project. Read-only.",
            "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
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
    def __init__(self, inspector: ProjectInspector):
        self.inspector = inspector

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
                "instructions": "CINEMATIC project inspection is read-only. No scene edits or file writes are exposed.",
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
            except ProjectAccessError as exc:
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
    server = MCPServer(inspector)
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
