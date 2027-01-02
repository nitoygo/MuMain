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

    def test_core_state_through_interfaces_and_allowed_windows_pass(self):
        result = self.run_check({
            "Engine/Use.cpp": "void f() { GameLogic::Inventory::Access()->FindManaItemIndex(); }\n"
                              "// g_pMyInventory->FindManaItemIndex();\n",
            "Engine/Draw.cpp": "bool g() { return Data::Config::CurrentPlayOptions().renderAllEffects; }\n",
            "UI/Inventory/Answers.cpp": "int h() { return g_pMyInventory->FindManaItemIndex() + g_IsPurchaseShop; }\n",
            "UI/Options/OptionUpdates.cpp": "void k() { g_pOption->Render(); }\n",
            "App/Control/ControlState.cpp": "void m() { g_pTrade->GetMyTradeGold(); g_pNPCShop->GetTaxRate(); }\n",
            "Engine/Object/ZzzInventory.cpp": "void n() { g_pMyInventory -> IsInvenItem(type); }\n",
        })
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_core_state_read_from_windows_fails(self):
        result = self.run_check({
            "GameLogic/Combat/Cast.cpp": "void f()\n{\n    g_pMyInventory->FindManaItemIndex();\n}\n",
            "Engine/Shop.cpp": "void g() { g_pNPCShop->GetTaxRate(); g_pMyInventoryExt->FindItem(slot); }\n",
            "Network/Reply.cpp": "void h() { if (g_IsPurchaseShop == PSHOPWNDTYPE_SALE) {} }\n",
            "Scenes/Login.cpp": "void k()\n{\n    g_pOption->Render();\n"
                                "    bool on = g_pOption -> IsAutoAttack();\n}\n",
            "App/Control/ControlState.cpp": "void m() { g_pOption->IsAutoAttack(); }\n",
            "Engine/Object/ZzzInventory.cpp": "void n() { g_pMyInventory->FindItem(slot); }\n",
        })
        self.assertEqual(result.returncode, 1)
        for expected in ("src/source/GameLogic/Combat/Cast.cpp:3: g_pMyInventory->FindManaItemIndex",
                         "src/source/Engine/Shop.cpp:1: g_pNPCShop->GetTaxRate",
                         "src/source/Engine/Shop.cpp:1: g_pMyInventoryExt->FindItem",
                         "src/source/Network/Reply.cpp:1: g_IsPurchaseShop",
                         "src/source/Scenes/Login.cpp:3: g_pOption->Render",
                         "src/source/Scenes/Login.cpp:4: g_pOption -> IsAutoAttack",
                         "src/source/App/Control/ControlState.cpp:1: g_pOption->IsAutoAttack",
                         "src/source/Engine/Object/ZzzInventory.cpp:1: g_pMyInventory->FindItem"):
            self.assertIn(expected, result.stdout)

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
