import json
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
from validate_app_manifest import validate

MANIFEST = ROOT / "userspace/apps/manifest.json"


class AppManifestTests(unittest.TestCase):
    def test_manifest_is_valid_and_has_one_welcome_app(self) -> None:
        value = validate(MANIFEST)
        self.assertEqual(1, value["schema_version"])
        self.assertEqual(
            {"explorer", "terminal", "settings", "about", "system-info"},
            {app["id"] for app in value["apps"]},
        )
        self.assertEqual(["about"], [app["id"] for app in value["apps"] if app["autostart"]])
        self.assertEqual(
            ["my-files", "settings", "system-info", "time-zone"],
            [item["id"] for item in value["start_menu"]],
        )

    def test_rejects_shortcut_without_manifest_app(self) -> None:
        value = json.loads(MANIFEST.read_text(encoding="utf-8"))
        value["start_menu"][0]["app_id"] = "missing"
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "manifest.json"
            path.write_text(json.dumps(value), encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "reference"):
                validate(path)

    def test_rejects_non_printable_shortcut_labels(self) -> None:
        value = json.loads(MANIFEST.read_text(encoding="utf-8"))
        value["start_menu"][0]["label"] = "MY\nFILES"
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "manifest.json"
            path.write_text(json.dumps(value), encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "printable ASCII"):
                validate(path)

    def test_rejects_duplicate_ids_and_unknown_capabilities(self) -> None:
        value = json.loads(MANIFEST.read_text(encoding="utf-8"))
        value["apps"][1]["id"] = value["apps"][0]["id"]
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "manifest.json"
            path.write_text(json.dumps(value), encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "duplicated"):
                validate(path)

    def test_accepts_bounded_log_capability(self) -> None:
        value = json.loads(MANIFEST.read_text(encoding="utf-8"))
        value["apps"][1]["capabilities"].append("log.write")
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "manifest.json"
            path.write_text(json.dumps(value), encoding="utf-8")
            self.assertEqual("log.write", validate(path)["apps"][1]["capabilities"][-1])
        value = json.loads(MANIFEST.read_text(encoding="utf-8"))
        value["apps"][0]["capabilities"].append("kernel.raw-io")
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "manifest.json"
            path.write_text(json.dumps(value), encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "capabilities"):
                validate(path)


if __name__ == "__main__":
    unittest.main()
