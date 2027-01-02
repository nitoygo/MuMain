#!/usr/bin/env python3
"""check_core_ui_includes.py against throwaway source trees."""

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent / "check_core_ui_includes.py"
HEADERS = {
    "UI/Chat/ChatMessages.h": "namespace UI::Chat {}\n",
    "UI/Core/WindowSystem.h": "namespace mu::ui::window {}\n",
    "UI/HUD/Notices.h": "namespace UI::Notices {}\n",
}
ALLOWANCE = ("# comment kept by --update\n"
             "UI/Chat/ChatMessages.h\t2\tfacade: UI::Chat\n"
             "UI/Core/WindowSystem.h\t1\tg_pNewUISystem\n")


class CheckCoreUiIncludesTests(unittest.TestCase):
    def run_check(self, files, allowance=ALLOWANCE, update=False):
        tree = dict(HEADERS)
        tree.update(files)
        with tempfile.TemporaryDirectory() as root:
            for name, text in tree.items():
                path = Path(root, "src", "source", name)
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(text, encoding="utf-8")
            Path(root, "tests").mkdir()
            allowance_file = Path(root, "tests", "check_core_ui_includes_allowed.txt")
            allowance_file.write_text(allowance, encoding="utf-8")
            arguments = [sys.executable, str(SCRIPT), root] + (["--update"] if update else [])
            result = subprocess.run(arguments, capture_output=True, text=True)
            result.allowance = allowance_file.read_text(encoding="utf-8")
            return result

    def test_allowed_includes_pass(self):
        result = self.run_check({
            "Network/Handler.cpp": '#include "UI/Chat/ChatMessages.h"\n#include "UI/Core/WindowSystem.h"\n',
            "Scenes/Main.cpp": '  #  include "UI/Chat/ChatMessages.h"\n// #include "UI/HUD/Notices.h"\n',
            "UI/HUD/Bar.cpp": '#include "UI/HUD/Notices.h"\n',
            "ThirdParty/Lib/x.cpp": '#include "UI/HUD/Notices.h"\n',
            "Core/Editor.cpp": '#include "UI/Console/EditorConsole.h"\n',
        })
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_header_not_allowed_fails(self):
        result = self.run_check({
            "Network/Handler.cpp": '#include "UI/Chat/ChatMessages.h"\n#include "UI/HUD/Notices.h"\n',
            "Scenes/Main.cpp": '#include "UI/Chat/ChatMessages.h"\n',
            "World/Map.cpp": '#include "UI/Core/WindowSystem.h"\n',
        })
        self.assertEqual(result.returncode, 1)
        self.assertIn("src/source/Network/Handler.cpp: includes UI/HUD/Notices.h", result.stdout)

    def test_more_files_than_allowed_fails(self):
        result = self.run_check({
            "Network/Handler.cpp": '#include "UI/Chat/ChatMessages.h"\n#include "UI/Core/WindowSystem.h"\n',
            "Scenes/Main.cpp": '#include "UI/Chat/ChatMessages.h"\n#include "UI/Core/WindowSystem.h"\n',
        })
        self.assertEqual(result.returncode, 1)
        self.assertIn("UI/Core/WindowSystem.h: included by 2 game files, 1 allowed", result.stdout)

    def test_fewer_files_than_allowed_fails_until_lowered(self):
        files = {"Network/Handler.cpp": '#include "UI/Chat/ChatMessages.h"\n'}
        result = self.run_check(files)
        self.assertEqual(result.returncode, 1)
        self.assertIn("UI/Chat/ChatMessages.h: included by 1 game files, the allowance still allows 2", result.stdout)
        self.assertIn("UI/Core/WindowSystem.h: included by 0 game files, the allowance still allows 1", result.stdout)

        updated = self.run_check(files, update=True)
        self.assertEqual(updated.returncode, 0)
        self.assertEqual(updated.allowance, "# comment kept by --update\nUI/Chat/ChatMessages.h\t1\tfacade: UI::Chat\n")
        self.assertEqual(self.run_check(files, allowance=updated.allowance).returncode, 0)

    def test_update_never_adds_a_header(self):
        files = {
            "Network/Handler.cpp": '#include "UI/Chat/ChatMessages.h"\n#include "UI/HUD/Notices.h"\n',
            "Scenes/Main.cpp": '#include "UI/Chat/ChatMessages.h"\n',
            "World/Map.cpp": '#include "UI/Core/WindowSystem.h"\n',
        }
        updated = self.run_check(files, update=True)
        self.assertNotIn("Notices", updated.allowance)
        self.assertEqual(self.run_check(files, allowance=updated.allowance).returncode, 1)


if __name__ == "__main__":
    unittest.main()
