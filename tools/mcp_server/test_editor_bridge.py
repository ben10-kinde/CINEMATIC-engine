import importlib.util
import json
import threading
import unittest
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path

MODULE_PATH = Path(__file__).with_name("editor_bridge.py")
SPEC = importlib.util.spec_from_file_location("cinematic_editor_bridge", MODULE_PATH)
module = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(module)


class BridgeHandler(BaseHTTPRequestHandler):
    response_factory = None
    expected_token = "t" * 40
    received = []

    def do_POST(self):
        if self.headers.get("Authorization") != "Bearer " + self.expected_token:
            self.send_response(401)
            self.end_headers()
            return
        length = int(self.headers.get("Content-Length", "0"))
        payload = json.loads(self.rfile.read(length))
        self.received.append(payload)
        result = type(self).response_factory(payload)
        raw = json.dumps(result).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def log_message(self, *_args):
        pass


class EditorBridgeTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.httpd = HTTPServer(("127.0.0.1", 0), BridgeHandler)
        cls.thread = threading.Thread(target=cls.httpd.serve_forever, daemon=True)
        cls.thread.start()
        cls.endpoint = "http://127.0.0.1:" + str(cls.httpd.server_port)

    @classmethod
    def tearDownClass(cls):
        cls.httpd.shutdown()
        cls.thread.join(timeout=2)
        cls.httpd.server_close()

    def setUp(self):
        BridgeHandler.received = []
        BridgeHandler.response_factory = lambda payload: {
            "protocol": "cinematic-editor-bridge/1",
            "status": "ok",
            "snapshot": {"entity_count": 1, "entities": [{"id": 1}]},
        }

    def client(self):
        return module.EditorBridgeClient(self.endpoint, BridgeHandler.expected_token)

    def test_endpoint_must_be_loopback_http_with_explicit_port(self):
        for endpoint in (
            "https://127.0.0.1:8000",
            "http://192.168.1.5:8000",
            "http://example.com:8000",
            "http://127.0.0.1",
            "http://user:pass@127.0.0.1:8000",
        ):
            with self.subTest(endpoint=endpoint):
                with self.assertRaises(module.EditorBridgeError):
                    module.validate_endpoint(endpoint)

    def test_token_and_timeout_are_bounded(self):
        with self.assertRaises(module.EditorBridgeError):
            module.EditorBridgeClient(self.endpoint, "short")
        with self.assertRaises(module.EditorBridgeError):
            module.EditorBridgeClient(self.endpoint, "t" * 40, timeout=20)

    def test_live_snapshot_is_marked_as_live_editor_state(self):
        snapshot = self.client().live_snapshot()
        self.assertTrue(snapshot["live_editor_state"])
        self.assertEqual(snapshot["source"], "live_editor")

    def test_action_requires_editor_approval(self):
        def pending(payload):
            return {
                "protocol": "cinematic-editor-bridge/1",
                "status": "pending",
                "request_id": payload["request_id"],
                "approval_state": "pending",
            }
        BridgeHandler.response_factory = pending
        result = self.client().request_action("scene.rename_entity", {"entity_id": 1, "name": "Hero"})
        self.assertEqual(result["status"], "pending")
        self.assertEqual(BridgeHandler.received[-1]["action"], "scene.rename_entity")

    def test_approved_action_requires_matching_request_id(self):
        def approved(payload):
            return {
                "protocol": "cinematic-editor-bridge/1",
                "status": "ok",
                "request_id": payload["request_id"],
                "approval_state": "approved",
                "result": {"changed": True},
            }
        BridgeHandler.response_factory = approved
        result = self.client().request_action("lighting.set_intensity", {"value": 1.2})
        self.assertEqual(result["status"], "approved")
        self.assertTrue(result["result"]["changed"])

    def test_rejected_action_is_not_reported_as_success(self):
        def rejected(payload):
            return {
                "protocol": "cinematic-editor-bridge/1",
                "status": "rejected",
                "request_id": payload["request_id"],
                "approval_state": "rejected",
            }
        BridgeHandler.response_factory = rejected
        result = self.client().request_action("scene.delete_entity", {"entity_id": 1})
        self.assertEqual(result["status"], "rejected")

    def test_action_status_reports_pending_approval(self):
        request_id = "request-id-123456"
        BridgeHandler.response_factory = lambda payload: {
            "protocol": "cinematic-editor-bridge/1",
            "status": "pending",
            "request_id": request_id,
            "approval_state": "pending",
        }
        result = self.client().action_status(request_id)
        self.assertEqual(result["status"], "pending")

    def test_action_status_reports_expired_approval(self):
        request_id = "request-id-123456"
        BridgeHandler.response_factory = lambda payload: {
            "protocol": "cinematic-editor-bridge/1",
            "status": "expired",
            "request_id": request_id,
            "approval_state": "expired",
        }
        result = self.client().action_status(request_id)
        self.assertEqual(result["status"], "expired")
        self.assertEqual(result["request_id"], request_id)

    def test_unlisted_actions_are_rejected_before_network_access(self):
        with self.assertRaises(module.EditorBridgeError):
            self.client().request_action("shell.execute", {"command": "anything"})
        self.assertEqual(BridgeHandler.received, [])

    def test_request_id_mismatch_is_rejected(self):
        BridgeHandler.response_factory = lambda payload: {
            "protocol": "cinematic-editor-bridge/1",
            "status": "ok",
            "request_id": "wrong",
            "approval_state": "approved",
        }
        with self.assertRaises(module.EditorBridgeError):
            self.client().request_action("scene.create_entity", {"name": "Cube"})


if __name__ == "__main__":
    unittest.main()
