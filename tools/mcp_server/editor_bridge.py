"""Authenticated client for the CINEMATIC live-editor bridge.

The editor owns the endpoint and the approval UI. This client never treats a
caller-supplied approval flag as authorization: mutation results are accepted
only when the editor endpoint reports an approved request.
"""
from __future__ import annotations

import json
import secrets
import urllib.error
import urllib.parse
import urllib.request
from typing import Any

MAX_REQUEST_BYTES = 64 * 1024
MAX_RESPONSE_BYTES = 1024 * 1024
ALLOWED_ACTIONS = {
    "scene.create_entity",
    "scene.duplicate_entity",
    "scene.delete_entity",
    "scene.rename_entity",
    "scene.reparent_entity",
    "scene.set_transform",
    "material.set_properties",
    "lighting.set_intensity",
    "animation.add_keyframe",
    "animation.select_clip",
    "vfx.set_emitter",
    "vfx.set_weather",
}


class EditorBridgeError(Exception):
    """A safe, user-displayable bridge failure."""


def validate_endpoint(endpoint: str) -> str:
    try:
        parsed = urllib.parse.urlsplit(endpoint)
        port = parsed.port
    except ValueError as exc:
        raise EditorBridgeError("Invalid editor bridge URL") from exc
    if parsed.scheme != "http" or parsed.hostname not in {"127.0.0.1", "localhost", "::1"}:
        raise EditorBridgeError("Editor bridge must use plain HTTP on loopback only")
    if parsed.username or parsed.password or parsed.query or parsed.fragment:
        raise EditorBridgeError("Editor bridge URL must not contain credentials, query, or fragment")
    if parsed.path not in {"", "/"} or port is None or not 1 <= port <= 65535:
        raise EditorBridgeError("Editor bridge URL must include a port and no path")
    host = "[::1]" if parsed.hostname == "::1" else parsed.hostname
    return f"http://{host}:{port}/mcp/bridge/v1"


class _NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


class EditorBridgeClient:
    def __init__(self, endpoint: str, token: str, timeout: float = 2.0):
        self.endpoint = validate_endpoint(endpoint)
        if (not isinstance(token, str) or len(token) < 32 or len(token) > 512
                or any(ch not in "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_" for ch in token)):
            raise EditorBridgeError("Bridge token must be 32 to 512 URL-safe characters")
        if not isinstance(timeout, (int, float)) or not 0.1 <= timeout <= 10:
            raise EditorBridgeError("Bridge timeout must be between 0.1 and 10 seconds")
        self._token = token
        self._timeout = float(timeout)

    def _post(self, payload: dict[str, Any]) -> dict[str, Any]:
        try:
            body = json.dumps(payload, separators=(",", ":"), allow_nan=False).encode("utf-8")
        except (TypeError, ValueError) as exc:
            raise EditorBridgeError("Bridge request contains invalid data") from exc
        if len(body) > MAX_REQUEST_BYTES:
            raise EditorBridgeError("Bridge request exceeds 64 KiB")
        request = urllib.request.Request(
            self.endpoint,
            data=body,
            headers={
                "Authorization": "Bearer " + self._token,
                "Content-Type": "application/json",
                "Accept": "application/json",
            },
            method="POST",
        )
        try:
            opener = urllib.request.build_opener(_NoRedirect)
            with opener.open(request, timeout=self._timeout) as response:
                if response.status != 200:
                    raise EditorBridgeError("Editor bridge returned an unexpected status")
                raw = response.read(MAX_RESPONSE_BYTES + 1)
        except urllib.error.HTTPError as exc:
            if exc.code in (401, 403):
                raise EditorBridgeError("Editor bridge authentication failed") from exc
            if exc.code == 409:
                raise EditorBridgeError("Editor bridge rejected the request state") from exc
            raise EditorBridgeError(f"Editor bridge request failed (HTTP {exc.code})") from exc
        except (urllib.error.URLError, TimeoutError, OSError) as exc:
            raise EditorBridgeError("Editor bridge is unavailable or timed out") from exc
        if len(raw) > MAX_RESPONSE_BYTES:
            raise EditorBridgeError("Editor bridge response exceeds 1 MiB")
        try:
            result = json.loads(raw.decode("utf-8"))
        except (UnicodeError, json.JSONDecodeError) as exc:
            raise EditorBridgeError("Editor bridge returned invalid JSON") from exc
        if not isinstance(result, dict) or result.get("protocol") != "cinematic-editor-bridge/1":
            raise EditorBridgeError("Editor bridge protocol mismatch")
        return result

    def live_snapshot(self) -> dict[str, Any]:
        result = self._post({"protocol": "cinematic-editor-bridge/1", "method": "scene.snapshot"})
        snapshot = result.get("snapshot")
        if result.get("status") != "ok" or not isinstance(snapshot, dict):
            raise EditorBridgeError("Editor did not provide a live scene snapshot")
        snapshot["source"] = "live_editor"
        snapshot["live_editor_state"] = True
        return snapshot

    def action_status(self, request_id: str) -> dict[str, Any]:
        if not isinstance(request_id, str) or not 16 <= len(request_id) <= 128:
            raise EditorBridgeError("Invalid editor action request ID")
        result = self._post({
            "protocol": "cinematic-editor-bridge/1",
            "method": "action.status",
            "request_id": request_id,
        })
        if result.get("request_id") != request_id:
            raise EditorBridgeError("Editor bridge request ID mismatch")
        state = result.get("approval_state")
        if state not in {"pending", "approved", "rejected", "expired"}:
            raise EditorBridgeError("Editor returned an invalid approval state")
        if state == "pending":
            return {"status": "pending", "request_id": request_id,
                    "message": "Waiting for approval in the CINEMATIC editor."}
        if state == "expired":
            return {"status": "expired", "request_id": request_id,
                    "message": "The CINEMATIC editor approval request expired."}
        if state == "rejected":
            return {"status": "rejected", "request_id": request_id,
                    "message": "The CINEMATIC editor user rejected this action."}
        if result.get("status") != "ok":
            raise EditorBridgeError("Approved editor action failed")
        return {"status": "approved", "request_id": request_id,
                "result": result.get("result", {})}

    def request_action(self, action: str, arguments: dict[str, Any]) -> dict[str, Any]:
        if action not in ALLOWED_ACTIONS:
            raise EditorBridgeError("Action is not in the CINEMATIC MCP allow-list")
        if not isinstance(arguments, dict):
            raise EditorBridgeError("Action arguments must be an object")
        request_id = secrets.token_urlsafe(18)
        result = self._post({
            "protocol": "cinematic-editor-bridge/1",
            "method": "action.request",
            "request_id": request_id,
            "action": action,
            "arguments": arguments,
        })
        if result.get("request_id") != request_id:
            raise EditorBridgeError("Editor bridge request ID mismatch")
        state = result.get("approval_state")
        if state not in {"pending", "approved", "rejected"}:
            raise EditorBridgeError("Editor returned an invalid approval state")
        if state == "pending":
            return {"status": "pending", "request_id": request_id,
                    "message": "Waiting for approval in the CINEMATIC editor."}
        if state == "rejected":
            return {"status": "rejected", "request_id": request_id,
                    "message": "The CINEMATIC editor user rejected this action."}
        if result.get("status") != "ok":
            raise EditorBridgeError("Approved editor action failed")
        return {"status": "approved", "request_id": request_id,
                "result": result.get("result", {})}
