#!/usr/bin/env python3
"""Code outside UI/ reaches the UI through its facade functions and core interfaces, never through the window objects:

- System log lines go through UI::Chat (UI/Chat/ChatMessages.h), not g_pSystemLogBox.
- Notices, confirmations and event result boxes go through UI::Dialogs (UI/Dialogs/ConfirmRequest.h), not
  CreateOkMessageBox, CreateMessageBox or the generic confirm dialog.
- Windows are shown, hidden and asked about through UI::Windows (UI/Core/WindowAccess.h), not g_pNewUISystem.
- The hero's items and the shops are asked about through GameLogic::Inventory (GameLogic/Inventory/InventoryAccess.h),
  which the item windows answer, not through the item windows (g_pMyInventory, g_pNPCShop, ...) or g_IsPurchaseShop.
- The option window's switches are Data::Config::PlayOptions (Data/GameConfig/PlayOptions.h) and the sound volume is
  GameConfig's; the scenes that run the option window themselves do it through UI::Options. None names g_pOption.

A different UI can then take these calls by implementing the facades, without the game naming its windows.

Usage: check_core_ui_calls.py <repo root>
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from cpp_text import code_only, source_files  # noqa: E402

SUFFIXES = (".cpp", ".h", ".inl")
SKIPPED_DIRS = {"ThirdParty", "UI"}
# A rule's name allows the rule in the file, a call as reported (spaces left out) allows only that call.
CONTROL_SOCKET_WINDOWS = {"item window"}
ALLOWED = {
    # The developer console's test dialog with an item preview, an option no facade offers.
    "src/source/Core/Utilities/Log/muConsoleDebug.cpp": {"confirm dialog"},
    # The control socket's window commands click and read the item windows' grids as a player does, for tests.
    "src/source/App/Control/ControlCommandsUi.cpp": CONTROL_SOCKET_WINDOWS,
    "src/source/App/Control/ControlCommandsWorld.cpp": CONTROL_SOCKET_WINDOWS,
    "src/source/App/Control/ControlState.cpp": CONTROL_SOCKET_WINDOWS,
    # A branch under LJH_ADD_SYSTEM_OF_EQUIPPING_ITEM_FROM_INVENTORY, which nothing defines.
    "src/source/Engine/Object/ZzzInventory.cpp": {"g_pMyInventory->IsInvenItem"},
}
ITEM_WINDOWS = ("MyInventory", "MyInventoryExt", "MyShopInventory", "PurchaseShopInventory", "StorageInventory",
                "StorageInventoryExt", "MixInventory", "NPCShop", "Trade")

RULES = (
    ("system log", re.compile(r"\bg_pSystemLogBox\b"), "UI::Chat::PostSystem, HasSystemLine or ClearSystemLog"),
    ("ok box", re.compile(r"\bCreateOkMessageBox(?:WithTitle)?\b"), "UI::Dialogs::ShowOk or ShowOkWithTitle"),
    ("confirm dialog", re.compile(r"\b(?:GenericDialogConfig|g_pGenericConfirmDialog)\b"),
     "UI::Dialogs::ConfirmRequest and ShowConfirm"),
    ("message box", re.compile(r"\bCreateMessageBox\s*\("), "a UI::Dialogs function for that box"),
    ("window visibility", re.compile(r"\bg_pNewUISystem\s*->\s*(?:Show|Hide|Toggle|IsVisible|HideAll)\b"),
     "UI::Windows::Show, Hide, Toggle, IsVisible or HideAll"),
    ("item window", re.compile(r"\bg_p(?:%s)\b(?:\s*->\s*\w+)?" % "|".join(ITEM_WINDOWS)),
     "GameLogic::Inventory::Access()"),
    ("personal shop type", re.compile(r"\bg_IsPurchaseShop\b"),
     "GameLogic::Inventory::Access()->OpenPersonalShopType()"),
    ("option window", re.compile(r"\bg_pOption\b(?:\s*->\s*\w+)?"),
     "Data::Config::CurrentPlayOptions(), GameConfig's sound volume or UI::Options"),
)


def problems(root):
    found = []
    for file in source_files(root / "src" / "source", SKIPPED_DIRS, SUFFIXES):
        path = file.relative_to(root).as_posix()
        allowed = ALLOWED.get(path, set())
        text = code_only(file.read_text(encoding="utf-8", errors="replace"))
        for name, pattern, fix in RULES:
            if name in allowed:
                continue
            found += [f"{path}:{text.count(chr(10), 0, match.start()) + 1}: {match.group(0).rstrip('( ')}: use {fix}"
                      for match in pattern.finditer(text) if re.sub(r"\s", "", match.group(0)) not in allowed]
    return found


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    found = problems(Path(argv[1]).resolve())
    for problem in found:
        print(problem)
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
