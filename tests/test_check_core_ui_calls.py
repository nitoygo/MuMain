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
            "UI/Guild/GuildInfoWindow.cpp": "void h() { g_pSystemLogBox->AddText(text, kind); }\n",
            "ThirdParty/Lib/x.cpp": "void k() { g_pSystemLogBox->ClearAll(); }\n",
            "UI/GameShop/MsgBoxIGSBuyConfirm.cpp": "void m() { mu::ui::window::g_pGenericConfirmDialog->Show(cfg); }\n",
            "Network/Reply.cpp": "void n() { UI::Dialogs::ShowOk(text); UI::Dialogs::ShowConfirm(request); }\n",
            "Core/Utilities/Log/muConsoleDebug.cpp": "void p() { mu::ui::window::GenericDialogConfig cfg; }\n",
            "Scenes/Main.cpp": "void q() { UI::Windows::Show(id); g_pNewUISystem->Update(); }\n",
            "UI/Guild/GuildMakeWindow.cpp": "void r() { g_pNewUISystem->Hide(INTERFACE_NPCGUILDMASTER); }\n",
        })
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_window_calls_outside_ui_fail(self):
        result = self.run_check({
            "Engine/Use.cpp": "void f()\n{\n    g_pSystemLogBox->AddText(text, kind);\n}\n",
            "Scenes/Main.cpp": "void g() { g_pSystemLogBox->ClearAll(); }\n",
            "Network/Reply.cpp": "void h()\n{\n    mu::ui::window::CreateOkMessageBox(text);\n"
                                 "    mu::ui::window::CreateOkMessageBoxWithTitle(title, text);\n}\n",
            "GameLogic/Event.cpp": "void k() { CreateMessageBox (MSGBOX_LAYOUT_CLASS(CResultMsgBoxLayout)); }\n",
            "Engine/Npc.cpp": "void m() { GenericDialogConfig cfg; g_pGenericConfirmDialog->Show(cfg); }\n",
            "Core/Utilities/Log/muConsoleDebug.cpp": "void p() { CreateOkMessageBox(text); }\n",
            "Engine/Quest.cpp": "void q()\n{\n    if (g_pNewUISystem->IsVisible(id))\n"
                                "        g_pNewUISystem -> HideAll();\n"
                                "    g_pNewUISystem->Show(id);\n    g_pNewUISystem->Toggle(id);\n}\n",
        })
        self.assertEqual(result.returncode, 1)
        for expected in ("src/source/Engine/Use.cpp:3: g_pSystemLogBox",
                         "src/source/Scenes/Main.cpp:1: g_pSystemLogBox",
                         "src/source/Network/Reply.cpp:3: CreateOkMessageBox",
                         "src/source/Network/Reply.cpp:4: CreateOkMessageBoxWithTitle",
                         "src/source/GameLogic/Event.cpp:1: CreateMessageBox",
                         "src/source/Engine/Npc.cpp:1: GenericDialogConfig",
                         "src/source/Engine/Npc.cpp:1: g_pGenericConfirmDialog",
                         "src/source/Core/Utilities/Log/muConsoleDebug.cpp:1: CreateOkMessageBox",
                         "src/source/Engine/Quest.cpp:3: g_pNewUISystem->IsVisible",
                         "src/source/Engine/Quest.cpp:4: g_pNewUISystem -> HideAll",
                         "src/source/Engine/Quest.cpp:5: g_pNewUISystem->Show",
                         "src/source/Engine/Quest.cpp:6: g_pNewUISystem->Toggle"):
            self.assertIn(expected, result.stdout)


if __name__ == "__main__":
    unittest.main()
