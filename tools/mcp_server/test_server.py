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

    def test_live_bridge_tools_describe_expired_action_status(self):
        tools = module.tool_specs(bridge_enabled=True, inspector_enabled=False)
        status_tool = next(tool for tool in tools if tool["name"] == "editor_action_status")
        self.assertIn("expired", status_tool["description"])
        self.assertEqual(set(status_tool["inputSchema"]["required"]), {"request_id"})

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

    def test_non_object_params_are_rejected(self):
        for params in (None, [], "invalid", 7):
            with self.subTest(params=params):
                response = module.MCPServer(self.inspector).dispatch({
                    "jsonrpc": "2.0", "id": 10, "method": "tools/call",
                    "params": params
                })
                self.assertEqual(response["error"]["code"], -32602)

    def test_explicit_non_object_arguments_are_rejected(self):
        for arguments in (None, [], "invalid", 7):
            with self.subTest(arguments=arguments):
                response = module.MCPServer(self.inspector).dispatch({
                    "jsonrpc": "2.0", "id": 11, "method": "tools/call",
                    "params": {"name": "project_inspect", "arguments": arguments}
                })
                self.assertTrue(response["result"]["isError"])
                self.assertIn("arguments must be an object",
                              response["result"]["content"][0]["text"])

    def test_missing_arguments_defaults_to_empty_object(self):
        response = module.MCPServer(self.inspector).dispatch({
            "jsonrpc": "2.0", "id": 12, "method": "tools/call",
            "params": {"name": "project_inspect"}
        })
        self.assertFalse(response["result"]["isError"])

    def test_non_string_tool_name_is_rejected(self):
        response = module.MCPServer(self.inspector).dispatch({
            "jsonrpc": "2.0", "id": 13, "method": "tools/call",
            "params": {"name": ["project_inspect"], "arguments": {}}
        })
        self.assertEqual(response["error"]["code"], -32602)

    def test_unknown_tool_is_rejected(self):
        response = module.MCPServer(self.inspector).dispatch({
            "jsonrpc": "2.0", "id": 3, "method": "tools/call",
            "params": {"name": "delete_everything", "arguments": {}}
        })
        self.assertIn("error", response)


if __name__ == "__main__":
    unittest.main()
