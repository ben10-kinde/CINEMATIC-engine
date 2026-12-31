"""Authenticated loopback transport for the CINEMATIC live-editor MCP adapter.

Wire protocol (one JSON object per UTF-8 line):
  server -> {"type":"challenge","nonce":"<64 lowercase hex>"}
  client -> {"type":"authenticate","proof":"<HMAC-SHA256(token, nonce)>"}
  server -> {"type":"authenticated"} or {"type":"error","message":"..."}
  client -> {"id":N,"method":"...","params":{...}}
  server -> {"id":N,"ok":true,"result":{...}} or {"id":N,"ok":false,"error":"..."}

The native endpoint must bind only 127.0.0.1, use a fresh nonce for every
connection, compare proofs in constant time, enforce the same message limits,
and dispatch requests on the editor-owning thread. This module intentionally
does not launch processes, execute scripts, or expose filesystem operations.
"""
from __future__ import annotations

import hashlib
import hmac
import json
import os
import socket
import time
from typing import Any

MAX_FRAME_BYTES = 1_048_576
MAX_TOKEN_BYTES = 4096
DEFAULT_PORT = 39741
ALLOWED_METHODS = frozenset({
    "session.inspect",
    "scene.inspect",
    "selection.inspect",
    "history.inspect",
    "operation.propose",
    "operation.apply",
})


class BridgeError(RuntimeError):
    """Raised when the authenticated editor bridge cannot be used."""


def _encode_frame(value: dict[str, Any]) -> bytes:
    try:
        payload = json.dumps(value, separators=(",", ":"), allow_nan=False).encode("utf-8")
    except (TypeError, ValueError) as exc:
        raise BridgeError("Bridge request is not valid JSON data") from exc
    if len(payload) > MAX_FRAME_BYTES:
        raise BridgeError("Bridge frame exceeds the 1 MiB limit")
    return payload + b"\n"


def _read_frame(reader: Any) -> dict[str, Any]:
    """Read exactly one bounded line without discarding a following frame."""
    try:
        payload = reader.readline(MAX_FRAME_BYTES + 2)
    except OSError as exc:
        raise BridgeError("Cannot read editor bridge response") from exc
    if not payload:
        raise BridgeError("Editor bridge closed the connection")
    if not payload.endswith(b"\\n"):
        raise BridgeError("Editor bridge frame exceeds the 1 MiB limit or is incomplete")
    payload = payload[:-1]
    if payload.endswith(b"\\r"):
        payload = payload[:-1]
    if len(payload) > MAX_FRAME_BYTES:
        raise BridgeError("Editor bridge frame exceeds the 1 MiB limit")
    try:
        value = json.loads(payload.decode("utf-8"))
    except (UnicodeError, json.JSONDecodeError) as exc:
        raise BridgeError("Editor bridge returned malformed JSON") from exc
    if not isinstance(value, dict):
        raise BridgeError("Editor bridge response must be a JSON object")
    return value

class AuthenticatedEditorBridge:
    """One-request-per-connection HMAC-authenticated loopback client."""

    def __init__(
        self,
        token: str | None = None,
        host: str = "127.0.0.1",
        port: int = DEFAULT_PORT,
        timeout: float = 75.0,
    ) -> None:
        secret = token if token is not None else os.environ.get("CINEMATIC_BRIDGE_TOKEN", "")
        if not isinstance(secret, str) or not 32 <= len(secret.encode("utf-8")) <= MAX_TOKEN_BYTES:
            raise BridgeError("CINEMATIC_BRIDGE_TOKEN must contain 32 to 4096 UTF-8 bytes")
        if host != "127.0.0.1":
            raise BridgeError("The live editor bridge is restricted to IPv4 loopback")
        if isinstance(port, bool) or not isinstance(port, int) or not 1 <= port <= 65535:
            raise BridgeError("Invalid bridge port")
        if not isinstance(timeout, (int, float)) or not 0.1 <= timeout <= 120:
            raise BridgeError("Bridge timeout must be between 0.1 and 120 seconds")
        self._token = secret.encode("utf-8")
        self.host, self.port, self.timeout = host, port, float(timeout)

    def request(self, method: str, params: dict[str, Any] | None = None) -> dict[str, Any]:
        if method not in ALLOWED_METHODS:
            raise BridgeError("Unsupported live-editor method")
        if params is None:
            params = {}
        if not isinstance(params, dict):
            raise BridgeError("Bridge params must be an object")
        request_id = int(time.monotonic_ns() & 0x7FFFFFFF)
        with socket.create_connection((self.host, self.port), timeout=self.timeout) as stream:
            stream.settimeout(self.timeout)
            with stream.makefile("rb") as reader:
                challenge = _read_frame(reader)
                nonce = challenge.get("nonce")
                if challenge.get("type") != "challenge" or not isinstance(nonce, str) or len(nonce) != 64:
                    raise BridgeError("Editor bridge sent an invalid authentication challenge")
                try:
                    nonce_bytes = bytes.fromhex(nonce)
                except ValueError as exc:
                    raise BridgeError("Editor bridge challenge is not hexadecimal") from exc
                if len(nonce_bytes) != 32:
                    raise BridgeError("Editor bridge challenge has an invalid length")
                proof = hmac.new(self._token, nonce_bytes, hashlib.sha256).hexdigest()
                stream.sendall(_encode_frame({"type": "authenticate", "proof": proof}))
                authenticated = _read_frame(reader)
                if authenticated.get("type") != "authenticated":
                    raise BridgeError("Editor bridge authentication failed")
                stream.sendall(_encode_frame({
                    "id": request_id, "method": method, "params": params,
                }))
                response = _read_frame(reader)
        if response.get("id") != request_id:
            raise BridgeError("Editor bridge response ID mismatch")
        if response.get("ok") is not True:
            message = response.get("error", "Editor bridge request failed")
            raise BridgeError(str(message)[:512])
        result = response.get("result")
        if not isinstance(result, dict):
            raise BridgeError("Editor bridge result must be an object")
        return result
