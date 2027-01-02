#!/usr/bin/env python3
"""check_ui_game_access.py against throwaway source trees."""

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent / "check_ui_game_access.py"

HEADER = ("namespace Network::GameServer\n{\nbool HasConnection();\nvoid SendTradeCancel();\n"
          "void SendDropItemRequest(std::uint8_t targetX, std::uint8_t targetY, std::uint8_t itemSlot);\n"
          "void SendGuildRoleAssignRequest(std::uint32_t role, const char16_t* playerName, std::uint8_t type = 1);\n"
          "}\nnamespace Network::ConnectServer\n{\nvoid SendConnectionInfoRequest(std::uint16_t serverId);\n}\n")
SOURCE = ("bool HasConnection()\n{\n    return SocketClient != nullptr && SocketClient->ToGameServer() != nullptr;\n}\n"
          "void SendTradeCancel()\n{\n    Server().SendTradeCancel();\n}\n"
          "void SendDropItemRequest(std::uint8_t targetX, std::uint8_t targetY, std::uint8_t itemSlot)\n{\n"
          "    Server().SendDropItemRequest(targetX, targetY, itemSlot);\n}\n"
          "void SendGuildRoleAssignRequest(std::uint32_t role, const char16_t* playerName, std::uint8_t type)\n{\n"
          "    Server().SendGuildRoleAssignRequest(role, playerName, type);\n}\n"
          "void SendConnectionInfoRequest(std::uint16_t serverId)\n{\n"
          "    SocketClient->ToConnectServer()->SendConnectionInfoRequest(serverId);\n}\n")


class CheckUiGameAccessTests(unittest.TestCase):
    def run_check(self, files, baseline="", update=False):
        tree = {"Network/ServerCommands.h": HEADER, "Network/ServerCommands.cpp": SOURCE}
        tree.update(files)
        with tempfile.TemporaryDirectory() as root:
            for name, text in tree.items():
                path = Path(root, "src", "source", name)
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(text, encoding="utf-8")
            Path(root, "tests").mkdir()
            Path(root, "tests", "check_ui_game_access_baseline.txt").write_text(baseline, encoding="utf-8")
            arguments = [sys.executable, str(SCRIPT), root] + (["--update"] if update else [])
            result = subprocess.run(arguments, capture_output=True, text=True)
            result.baseline = Path(root, "tests", "check_ui_game_access_baseline.txt").read_text(encoding="utf-8")
            return result

    def test_command_calls_and_game_code_pass(self):
        result = self.run_check({
            "UI/Inventory/Trade.cpp": "void f()\n{\n    Network::GameServer::SendTradeCancel();\n"
                                      "    // SocketClient->ToGameServer()->SendTradeCancel();\n"
                                      "    Log(L\"SocketClient->ToGameServer()\");\n}\n",
            "UI/Windows/ServerSelWin.cpp": "void g() { Network::ConnectServer::SendConnectionInfoRequest(1); }\n",
            "UI/Social/ChatRoomWindow.cpp": "void h() { connection->ToChatServer()->SendChatMessageExt(0, t); }\n",
            "Network/Server/WSclient.cpp": "void k() { SocketClient->ToGameServer()->SendTradeCancel(); }\n",
        })
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_connection_in_ui_fails(self):
        result = self.run_check({
            "UI/Inventory/Trade.cpp": "void f()\n{\n    SocketClient->ToGameServer()->SendTradeCancel();\n}\n",
            "UI/Windows/ServerSelWin.cpp": "void g() { SocketClient -> ToConnectServer ()->SendX(1); }\n",
            "UI/HUD/Bar.h": "inline bool Ready() { return SocketClient != nullptr; }\n",
        })
        self.assertEqual(result.returncode, 1)
        for expected in ("src/source/UI/Inventory/Trade.cpp:3: SocketClient",
                         "src/source/UI/Inventory/Trade.cpp:3: ToGameServer",
                         "src/source/UI/Windows/ServerSelWin.cpp:1: SocketClient",
                         "src/source/UI/Windows/ServerSelWin.cpp:1: ToConnectServer",
                         "src/source/UI/HUD/Bar.h:1: SocketClient"):
            self.assertIn(expected, result.stdout)

    def test_forwarding_to_another_packet_or_order_fails(self):
        source = (SOURCE.replace("Server().SendTradeCancel()", "Server().SendTradeRequest()")
                  .replace("(targetX, targetY, itemSlot);", "(targetY, targetX, itemSlot);")
                  .replace("(role, playerName, type);", "(role, playerName);"))
        result = self.run_check({"Network/ServerCommands.cpp": source})
        self.assertEqual(result.returncode, 1)
        for expected in ("SendTradeCancel sends SendTradeRequest",
                         "SendDropItemRequest passes (targetY, targetX, itemSlot)",
                         "SendGuildRoleAssignRequest passes (role, playerName)"):
            self.assertIn(expected, result.stdout)

    def test_declared_function_without_forwarder_fails(self):
        result = self.run_check({"Network/ServerCommands.h": HEADER.replace(
            "void SendTradeCancel();", "void SendTradeCancel();\nvoid SendVaultClosed();")})
        self.assertEqual(result.returncode, 1)
        self.assertIn("SendVaultClosed is declared but does not forward to its packet", result.stdout)


    def test_hero_reads_within_the_baseline_pass(self):
        result = self.run_check({
            "UI/HUD/Bar.cpp": "void f()\n{\n    if (GameLogic::HeroState::InSafeZone()) Show(Hero->Key);\n"
                              "    // Hero->CurrentSkill = 3;\n    Log(L\"Hero->Key\");\n}\n",
            "Engine/Object/Walk.cpp": "void g() { Hero->CurrentSkill = 3; Hero->Key++; }\n",
        }, baseline="# header\nsrc/source/UI/HUD/Bar.cpp\t1\n")
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_more_hero_uses_than_the_baseline_fail(self):
        result = self.run_check({
            "UI/HUD/Bar.cpp": "void f() { Show(Hero->Key, Hero->PositionX); }\n",
            "UI/HUD/Map.cpp": "bool g() { return Hero != nullptr; }\n",
        }, baseline="src/source/UI/HUD/Bar.cpp\t1\n")
        self.assertEqual(result.returncode, 1)
        self.assertIn("src/source/UI/HUD/Bar.cpp: 2 use(s) of the Hero global, 1 allowed", result.stdout)
        self.assertIn("src/source/UI/HUD/Map.cpp: 1 use(s) of the Hero global, 0 allowed", result.stdout)

    def test_fewer_hero_uses_than_the_baseline_ask_to_lower_it(self):
        result = self.run_check({"UI/HUD/Bar.cpp": "void f() { Show(GameLogic::HeroState::Key()); }\n"},
                                baseline="src/source/UI/HUD/Bar.cpp\t1\n")
        self.assertEqual(result.returncode, 1)
        self.assertIn("src/source/UI/HUD/Bar.cpp: 0 use(s) of the Hero global, the baseline still allows 1",
                      result.stdout)

    def test_hero_field_writes_fail_even_within_the_baseline(self):
        result = self.run_check({
            "UI/HUD/Skills.cpp": "void f()\n{\n    Hero->CurrentSkill = 3;\n    Hero -> Object.Angle[2] = 90.f;\n"
                                 "    Hero->m_CursedTempleCurSkill += 1;\n    ++Hero->Key;\n"
                                 "    if (Hero->Key == 3) {}\n}\n",
        }, baseline="src/source/UI/HUD/Skills.cpp\t5\n")
        self.assertEqual(result.returncode, 1)
        for expected in ("src/source/UI/HUD/Skills.cpp:3: Hero->CurrentSkill =",
                         "src/source/UI/HUD/Skills.cpp:4: Hero -> Object.Angle[2] =",
                         "src/source/UI/HUD/Skills.cpp:5: Hero->m_CursedTempleCurSkill +=",
                         "src/source/UI/HUD/Skills.cpp:6: ++Hero->"):
            self.assertIn(expected, result.stdout)
        self.assertNotIn("Skills.cpp:7:", result.stdout)

    def test_update_writes_the_counts(self):
        result = self.run_check({"UI/HUD/Bar.cpp": "void f() { Show(Hero->Key, Hero->PositionX); }\n"}, update=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn("src/source/UI/HUD/Bar.cpp\t2\n", result.baseline)


if __name__ == "__main__":
    unittest.main()
