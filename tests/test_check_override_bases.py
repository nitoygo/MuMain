#!/usr/bin/env python3
"""check_override_bases.py against throwaway client folders."""

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent / "check_override_bases.py"


class CheckOverrideBasesTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.client = self.root / "src" / "bin"

    def tearDown(self):
        self.temp.cleanup()

    def write(self, logical, text):
        path = self.client / logical
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")

    def run_check(self, *options):
        return subprocess.run([sys.executable, str(SCRIPT), str(self.root), *options], capture_output=True, text=True)

    def test_a_client_without_overrides_passes(self):
        self.write("Data/Gate.bmd", "base")
        self.assertEqual(self.run_check().returncode, 0)

    def test_an_unrecorded_override_fails_until_recorded(self):
        self.write("Data/Gate.bmd", "base")
        self.write("Override/data/gate.bmd", "mine")
        result = self.run_check()
        self.assertEqual(result.returncode, 1)
        self.assertIn("does not name", result.stdout)
        self.assertEqual(self.run_check("--update").returncode, 0)
        self.assertEqual(self.run_check().returncode, 0)

    def test_a_changed_base_fails(self):
        self.write("Data/Gate.bmd", "base")
        self.write("Override/Data/Gate.bmd", "mine")
        self.run_check("--update")
        self.write("Data/Gate.bmd", "base, changed upstream")
        result = self.run_check()
        self.assertEqual(result.returncode, 1)
        self.assertIn("changed since", result.stdout)

    def test_line_endings_do_not_change_a_base(self):
        self.write("Data/Gate.txt", "one\ntwo\n")
        self.write("Override/Data/Gate.txt", "mine")
        self.run_check("--update")
        (self.client / "Data/Gate.txt").write_bytes(b"one\r\ntwo\r\n")
        self.assertEqual(self.run_check().returncode, 0)

    def write_table(self, logical, entries):
        self.write(logical, json.dumps({"formatVersion": 1, "items": entries}))

    def table_client(self):
        self.write("Data/Tables.json", json.dumps(
            {"formatVersion": 1, "tables": [{"files": "Data/Items/Group*.json", "entries": "items", "key": "number"}]}))
        self.write_table("Data/Items/Group08_Armor.json", [{"number": 0, "name": "Bronze"}, {"number": 1, "name": "Dragon"}])
        self.write_table("Override/Data/Items/Group08_Armor.json",
                         [{"number": 1, "name": "Dragon, ours"}, {"number": 7, "name": "New"}])
        self.assertEqual(self.run_check("--update").returncode, 0)

    def test_a_table_records_only_the_shipped_entries_it_replaces(self):
        self.table_client()
        bases = json.loads((self.client / "Override/Bases.json").read_text(encoding="utf-8"))["bases"]
        self.assertEqual(list(bases[0]["entries"]), ["1"])

    def test_a_table_passes_when_shipped_entries_it_leaves_alone_change(self):
        self.table_client()
        self.write_table("Data/Items/Group08_Armor.json",
                         [{"number": 0, "name": "Bronze, changed"}, {"number": 1, "name": "Dragon"}, {"number": 2}])
        self.assertEqual(self.run_check().returncode, 0)

    def test_a_table_fails_when_a_replaced_entry_changes(self):
        self.table_client()
        self.write_table("Data/Items/Group08_Armor.json", [{"number": 0}, {"number": 1, "name": "Dragon, changed"}])
        result = self.run_check()
        self.assertEqual(result.returncode, 1)
        self.assertIn("entry 1 changed", result.stdout)

    def test_a_table_fails_when_the_shipped_side_adds_a_key_the_override_uses(self):
        self.table_client()
        self.write_table("Data/Items/Group08_Armor.json", [{"number": 0}, {"number": 1, "name": "Dragon"}, {"number": 7}])
        result = self.run_check()
        self.assertEqual(result.returncode, 1)
        self.assertIn("entry 7 is replaced", result.stdout)

    def test_an_override_without_a_base_needs_no_record(self):
        self.write("Override/Data/New.glb", "mine")
        self.assertEqual(self.run_check().returncode, 0)

    def test_a_removed_override_or_base_fails(self):
        self.write("Data/Gate.bmd", "base")
        self.write("Data/Player/player.glb", "base")
        self.write("Override/Data/Gate.bmd", "mine")
        self.write("Override/Data/Player/player.glb", "mine")
        self.run_check("--update")
        (self.client / "Override/Data/Gate.bmd").unlink()
        (self.client / "Data/Player/player.glb").unlink()
        result = self.run_check()
        self.assertEqual(result.returncode, 1)
        self.assertIn("which is not there", result.stdout)
        self.assertIn("no longer ships", result.stdout)


if __name__ == "__main__":
    unittest.main()
