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
    def run_check(self, files):
        tree = {"Network/ServerCommands.h": HEADER, "Network/ServerCommands.cpp": SOURCE}
        tree.update(files)
        with tempfile.TemporaryDirectory() as root:
            for name, text in tree.items():
                if text is None:
                    continue
                path = Path(root, "src", "source", name)
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(text, encoding="utf-8")
            return subprocess.run([sys.executable, str(SCRIPT), root], capture_output=True, text=True)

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


if __name__ == "__main__":
    unittest.main()
