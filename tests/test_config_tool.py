"""Harmless host checks for settings validation and script image boundaries."""
import json
from pathlib import Path
import tempfile
import unittest
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from octopus import validate_settings, validate_script


class ConfigToolTests(unittest.TestCase):
    def setUp(self):
        self.data = json.loads((Path(__file__).resolve().parents[1] / "config/settings.json").read_text())

    def check(self, value):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "settings.json"
            path.write_text(json.dumps(value), encoding="utf-8")
            return validate_settings(path)

    def test_factory_defaults(self):
        self.assertIn(b'"schema_version":1', self.check(self.data))

    def test_valid_update(self):
        self.data["keyboard"]["typing_interval_ms"] = 70
        self.assertIn(b'"typing_interval_ms":70', self.check(self.data))

    def test_missing_fields_use_firmware_defaults(self):
        self.assertEqual(self.check({"schema_version": 1}), b'{"schema_version":1}')

    def test_invalid_json(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "bad.json"
            path.write_text("{invalid", encoding="utf-8")
            with self.assertRaises(ValueError):
                validate_settings(path)

    def test_duplicate_field(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "bad.json"
            path.write_text('{"schema_version":1,"schema_version":2}', encoding="utf-8")
            with self.assertRaises(ValueError):
                validate_settings(path)

    def test_unsupported_schema(self):
        self.data["schema_version"] = 2
        with self.assertRaises(ValueError):
            self.check(self.data)

    def test_out_of_range(self):
        self.data["button"]["debounce_ms"] = 999
        with self.assertRaises(ValueError):
            self.check(self.data)

    def test_wrong_type(self):
        self.data["button"]["debounce_ms"] = True
        with self.assertRaises(ValueError):
            self.check(self.data)

    def test_unknown_field(self):
        self.data["keyboard"]["future_layout"] = "US"
        with self.assertRaises(ValueError):
            self.check(self.data)

    def test_unexportable_string(self):
        self.data["device"]["name"] = 'Bad"Name'
        with self.assertRaises(ValueError):
            self.check(self.data)

    def test_script_long_text_line_and_command_limit(self):
        validate_script(b"STRING " + b"a" * 357 + b"\n", "harmless")
        with self.assertRaises(ValueError):
            validate_script(b"ENTER " + b"a" * 257 + b"\n", "harmless")


if __name__ == "__main__":
    unittest.main()
