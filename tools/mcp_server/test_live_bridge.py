from __future__ import annotations

import hashlib
import io
import hmac
import json
import socketserver
import threading
import unittest

from live_bridge import AuthenticatedEditorBridge, BridgeError, MAX_FRAME_BYTES, _read_frame


TOKEN = "test-token-with-at-least-32-bytes-long"


class Handler(socketserver.StreamRequestHandler):
    def handle(self):
        nonce = bytes(range(32))
        self.wfile.write(json.dumps({
            "type": "challenge", "nonce": nonce.hex(),
        }).encode() + b"\n")
        auth = json.loads(self.rfile.readline())
        expected = hmac.new(TOKEN.encode(), nonce, hashlib.sha256).hexdigest()
        if auth.get("type") != "authenticate" or not hmac.compare_digest(
            str(auth.get("proof", "")), expected
        ):
            self.wfile.write(b'{"type":"error"}\n')
            return
        self.wfile.write(b'{"type":"authenticated"}\n')
        request = json.loads(self.rfile.readline())
        self.server.last_request = request
        self.wfile.write(json.dumps({
            "id": request["id"], "ok": True,
            "result": {"revision": 7, "dirty": True},
        }).encode() + b"\n")


class BridgeTests(unittest.TestCase):
    def setUp(self):
        self.server = socketserver.ThreadingTCPServer(("127.0.0.1", 0), Handler)
        self.server.daemon_threads = True
        self.server.last_request = None
        self.thread = threading.Thread(target=self.server.serve_forever, daemon=True)
        self.thread.start()

    def tearDown(self):
        self.server.shutdown()
        self.server.server_close()
        self.thread.join(timeout=1)

    def test_authenticated_live_session_request(self):
        client = AuthenticatedEditorBridge(TOKEN, port=self.server.server_address[1])
        result = client.request("session.inspect")
        self.assertEqual(result, {"revision": 7, "dirty": True})
        self.assertEqual(self.server.last_request["method"], "session.inspect")

    def test_rejects_short_token(self):
        with self.assertRaises(BridgeError):
            AuthenticatedEditorBridge("short")

    def test_rejects_non_loopback_host(self):
        with self.assertRaises(BridgeError):
            AuthenticatedEditorBridge(TOKEN, host="0.0.0.0")

    def test_rejects_unallowlisted_method_before_connect(self):
        client = AuthenticatedEditorBridge(TOKEN, port=1)
        with self.assertRaises(BridgeError):
            client.request("shell.execute", {"command": "whoami"})

    def test_frame_reader_preserves_following_frame(self):
        reader = io.BytesIO(b'{"type":"challenge"}\\n{"type":"authenticated"}\\n')
        self.assertEqual(_read_frame(reader), {"type": "challenge"})
        self.assertEqual(_read_frame(reader), {"type": "authenticated"})

    def test_frame_reader_accepts_crlf(self):
        self.assertEqual(_read_frame(io.BytesIO(b'{"ok":true}\\r\\n')), {"ok": True})

    def test_frame_reader_rejects_oversized_line(self):
        reader = io.BytesIO(b'{"data":"' + b"x" * MAX_FRAME_BYTES + b'"}\\n')
        with self.assertRaises(BridgeError):
            _read_frame(reader)

    def test_frame_reader_rejects_incomplete_line(self):
        with self.assertRaises(BridgeError):
            _read_frame(io.BytesIO(b'{"type":"challenge"}'))


if __name__ == "__main__":
    unittest.main()
