import importlib.util
import json
import tempfile
import unittest
from pathlib import Path

MODULE_PATH = Path(__file__).with_name("server.py")
SPEC = importlib.util.spec_from_file_location("cinematic_mcp_server", MODULE_PATH)
module = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(module)


class ProjectInspectorTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        (self.root / "models").mkdir()
        (self.root / "textures").mkdir()
        (self.root / "models" / "hero.glb").write_bytes(b"glTF")
        (self.root / "textures" / "albedo.png").write_bytes(b"PNG")
        (self.root / "scene").mkdir()
        (self.root / "scene" / "main.scene").write_text(
            'CINEMATIC_SCENE 3\n2\n'
            '1 0 1 "Hero Character" 1 2 3 0 0 0 1 1 1 4 7\n'
            '2 1 0 "Camera" 0 1 5 0 0 0 1 1 1 0 0\n', encoding="utf-8")
        (self.root / "notes.txt").write_text("project notes", encoding="utf-8")
        self.inspector = module.ProjectInspector(self.root)

    def tearDown(self):
        self.temp.cleanup()

    def test_summary_counts_files_and_assets(self):
        summary = self.inspector.summary()
        self.assertEqual(summary["files_scanned"], 4)
        self.assertEqual(summary["asset_files"], 2)
        self.assertEqual(summary["mode"], "read-only")

    def test_asset_filter(self):
        result = self.inspector.list_assets("models")
        self.assertEqual([x["path"] for x in result["assets"]], ["models/hero.glb"])

    def test_asset_limit_and_validation(self):
        with self.assertRaises(module.ProjectAccessError):
            self.inspector.list_assets("models", 0)
        with self.assertRaises(module.ProjectAccessError):
            self.inspector.list_assets("unknown")

    def test_mcp_initialize_and_tool_call(self):
        server = module.MCPServer(self.inspector)
        init = server.dispatch({"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}})
        self.assertEqual(init["result"]["serverInfo"]["name"], "cinematic-engine")
        call = server.dispatch({"jsonrpc": "2.0", "id": 2, "method": "tools/call",
                                "params": {"name": "asset_list", "arguments": {"category": "textures"}}})
        self.assertFalse(call["result"]["isError"])
        payload = json.loads(call["result"]["content"][0]["text"])
        self.assertEqual(payload["assets"][0]["path"], "textures/albedo.png")

    def test_saved_scene_snapshot_parses_hierarchy_and_transform(self):
        snapshot = self.inspector.scene_snapshot()
        self.assertEqual(snapshot["entity_count"], 2)
        self.assertFalse(snapshot["live_editor_state"])
        self.assertEqual(snapshot["entities"][0]["name"], "Hero Character")
        self.assertEqual(snapshot["entities"][1]["parent_id"], 1)
        self.assertEqual(snapshot["entities"][0]["position"], [1.0, 2.0, 3.0])

    def test_get_scene_entity_and_missing_id(self):
        entity = self.inspector.get_scene_entity(2)["entity"]
        self.assertEqual(entity["name"], "Camera")
        with self.assertRaises(module.ProjectAccessError):
            self.inspector.get_scene_entity(999)

    def test_scene_tool_dispatch(self):
        call = module.MCPServer(self.inspector).dispatch({
            "jsonrpc": "2.0", "id": 8, "method": "tools/call",
            "params": {"name": "scene_inspect", "arguments": {}}
        })
        self.assertFalse(call["result"]["isError"])
        self.assertEqual(call["result"]["structuredContent"]["entity_count"], 2)

    def test_scene_hierarchy_cycle_is_rejected(self):
        scene_path = self.root / "scene" / "main.scene"
        scene_path.write_text(
            'CINEMATIC_SCENE 3\n2\n'
            '1 2 0 "A" 0 0 0 0 0 0 1 1 1 0 0\n'
            '2 1 0 "B" 0 0 0 0 0 0 1 1 1 0 0\n', encoding="utf-8")
        with self.assertRaises(module.ProjectAccessError):
            self.inspector.scene_snapshot()

    def test_live_tools_require_authenticated_bridge(self):
        server = module.MCPServer(self.inspector)
        response = server.dispatch({
            "jsonrpc": "2.0", "id": 20, "method": "tools/call",
            "params": {"name": "cinematic_get_session", "arguments": {}}
        })
        self.assertTrue(response["result"]["isError"])
        self.assertIn("authenticated live editor bridge", response["result"]["content"][0]["text"])

    def test_live_tools_dispatch_through_bridge(self):
        class FakeBridge:
            def __init__(self):
                self.calls = []
            def request(self, method, params=None):
                self.calls.append((method, params))
                return {"revision": 12, "dirty": True}
        bridge = FakeBridge()
        server = module.MCPServer(self.inspector, bridge)
        response = server.dispatch({
            "jsonrpc": "2.0", "id": 21, "method": "tools/call",
            "params": {"name": "cinematic_get_session", "arguments": {}}
        })
        self.assertFalse(response["result"]["isError"])
        self.assertEqual(bridge.calls, [("session.inspect", None)])

    def test_bridge_connection_failure_is_returned_as_tool_error(self):
        class BrokenBridge:
            def request(self, method, params=None):
                raise module.BridgeError("Editor endpoint is unavailable")
        server = module.MCPServer(self.inspector, BrokenBridge())
        response = server.dispatch({
            "jsonrpc": "2.0", "id": 22, "method": "tools/call",
            "params": {"name": "cinematic_get_session", "arguments": {}}
        })
        self.assertTrue(response["result"]["isError"])
        self.assertIn("unavailable", response["result"]["content"][0]["text"])

    def test_unknown_tool_is_rejected(self):
        response = module.MCPServer(self.inspector).dispatch({
            "jsonrpc": "2.0", "id": 3, "method": "tools/call",
            "params": {"name": "delete_everything", "arguments": {}}
        })
        self.assertIn("error", response)


if __name__ == "__main__":
    unittest.main()
