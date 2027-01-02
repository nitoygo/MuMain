#!/usr/bin/env python3
"""check_core_ui_calls.py against throwaway source trees."""

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent / "check_core_ui_calls.py"


class CheckCoreUiCallsTests(unittest.TestCase):
    def run_check(self, files):
        with tempfile.TemporaryDirectory() as root:
            for name, text in files.items():
                path = Path(root, "src", "source", name)
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(text, encoding="utf-8")
            return subprocess.run([sys.executable, str(SCRIPT), root], capture_output=True, text=True)

    def test_facade_calls_and_ui_code_pass(self):
        result = self.run_check({
            "Engine/Use.cpp": "void f() { UI::Chat::PostSystem(L\"g_pSystemLogBox->AddText(\", kind); }\n"
                              "// g_pSystemLogBox->AddText(text, kind);\n",
            "UI/Chat/ChatMessages.cpp": "void g() { g_pSystemLogBox->AddText(text, kind); }\n",
            "Guild/GuildInfoWindow.cpp": "void h() { g_pSystemLogBox->AddText(text, kind); }\n",
            "ThirdParty/Lib/x.cpp": "void k() { g_pSystemLogBox->ClearAll(); }\n",
        })
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_window_calls_outside_ui_fail(self):
        result = self.run_check({
            "Engine/Use.cpp": "void f()\n{\n    g_pSystemLogBox->AddText(text, kind);\n}\n",
            "Scenes/Main.cpp": "void g() { g_pSystemLogBox->ClearAll(); }\n",
        })
        self.assertEqual(result.returncode, 1)
        for expected in ("src/source/Engine/Use.cpp:3: g_pSystemLogBox", "src/source/Scenes/Main.cpp:1: g_pSystemLogBox"):
            self.assertIn(expected, result.stdout)


if __name__ == "__main__":
    unittest.main()
