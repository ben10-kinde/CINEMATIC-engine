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
        (self.root / "notes.txt").write_text("project notes", encoding="utf-8")
        self.inspector = module.ProjectInspector(self.root)

    def tearDown(self):
        self.temp.cleanup()

    def test_summary_counts_files_and_assets(self):
        summary = self.inspector.summary()
        self.assertEqual(summary["files_scanned"], 3)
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

    def test_unknown_tool_is_rejected(self):
        response = module.MCPServer(self.inspector).dispatch({
            "jsonrpc": "2.0", "id": 3, "method": "tools/call",
            "params": {"name": "delete_everything", "arguments": {}}
        })
        self.assertIn("error", response)


if __name__ == "__main__":
    unittest.main()
