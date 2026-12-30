import importlib.util
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent
SERVER_SPEC = importlib.util.spec_from_file_location("cinematic_mcp_server_under_test", ROOT / "server.py")
server_module = importlib.util.module_from_spec(SERVER_SPEC)
SERVER_SPEC.loader.exec_module(server_module)


class FakeBridge:
    def live_snapshot(self):
        return {"source": "live_editor", "live_editor_state": True, "entity_count": 0}

    def request_action(self, action, arguments):
        return {"status": "pending", "request_id": "request-1"}

    def action_status(self, request_id):
        return {"status": "approved", "request_id": request_id, "result": {"changed": True}}


class MCPBridgeIntegrationTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.inspector = server_module.ProjectInspector(Path(self.temp.name))

    def tearDown(self):
        self.temp.cleanup()

    def call(self, server, name, arguments):
        return server.dispatch({
            "jsonrpc": "2.0", "id": 12, "method": "tools/call",
            "params": {"name": name, "arguments": arguments},
        })

    def test_bridge_tools_are_not_advertised_without_configuration(self):
        server = server_module.MCPServer(self.inspector)
        result = server.dispatch({"jsonrpc": "2.0", "id": 1, "method": "tools/list"})
        names = {tool["name"] for tool in result["result"]["tools"]}
        self.assertNotIn("editor_live_snapshot", names)
        self.assertNotIn("editor_request_action", names)

    def test_bridge_tools_are_advertised_when_configured(self):
        server = server_module.MCPServer(self.inspector, FakeBridge())
        result = server.dispatch({"jsonrpc": "2.0", "id": 1, "method": "tools/list"})
        names = {tool["name"] for tool in result["result"]["tools"]}
        self.assertIn("editor_live_snapshot", names)
        self.assertIn("editor_request_action", names)

    def test_bridge_only_mode_needs_no_project_filesystem(self):
        server = server_module.MCPServer(None, FakeBridge())
        result = server.dispatch({"jsonrpc": "2.0", "id": 1, "method": "tools/list"})
        names = {tool["name"] for tool in result["result"]["tools"]}
        self.assertIn("editor_live_snapshot", names)
        self.assertNotIn("project_inspect", names)

    def test_live_snapshot_dispatches_through_bridge(self):
        result = self.call(server_module.MCPServer(self.inspector, FakeBridge()),
                           "editor_live_snapshot", {})
        self.assertFalse(result["result"]["isError"])
        self.assertTrue(result["result"]["structuredContent"]["live_editor_state"])

    def test_action_dispatch_returns_pending_not_success(self):
        result = self.call(server_module.MCPServer(self.inspector, FakeBridge()),
                           "editor_request_action",
                           {"action": "scene.rename_entity", "arguments": {"entity_id": 2, "name": "Hero"}})
        self.assertFalse(result["result"]["isError"])
        self.assertEqual(result["result"]["structuredContent"]["status"], "pending")

    def test_action_status_dispatches_approval_result(self):
        result = self.call(server_module.MCPServer(self.inspector, FakeBridge()),
                           "editor_action_status", {"request_id": "request-id-123456"})
        self.assertFalse(result["result"]["isError"])
        self.assertEqual(result["result"]["structuredContent"]["status"], "approved")

    def test_bridge_tools_fail_closed_when_unconfigured(self):
        result = self.call(server_module.MCPServer(self.inspector),
                           "editor_live_snapshot", {})
        self.assertTrue(result["result"]["isError"])


if __name__ == "__main__":
    unittest.main()
