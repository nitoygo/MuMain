#include "stdafx.h"

#include "Core/Input/KeyBindings.h"

#include "Core/Input/KeyState.h"
#include "Core/Platform/UserFolder.h"
#include "Core/Platform/WinCompat.h"
#include "Core/Platform/WinIni.h" // private-profile (.ini) API
#include "Data/GameConfig/GameConfig.h"
#include "UI/Core/WindowCommon.h"

#include <array>
#include <cwctype>

#include <SDL3/SDL.h>

namespace Core::Input
{
namespace
{
constexpr wchar_t Section[] = L"KeyBindings";
// What a missing line reads as: not a key name, so the action keeps its default.
constexpr wchar_t Missing[] = L"?";

std::wstring ConfigPath()
{
    return GameConfig::GetInstance().GetConfigPath().wstring();
}

KeyBindingTable Load()
{
    KeyBindingTable table;
    const std::wstring path = ConfigPath();
    for (const KeyActionInfo& info : KeyActionInfos())
    {
        std::array<wchar_t, 64> value{};
        const std::wstring id(info.id);
        GetPrivateProfileStringW(Section, id.c_str(), Missing, value.data(), static_cast<DWORD>(value.size()),
                                 path.c_str());
        if (const auto keys = ParseKeys(value.data()))
            table.SetKeys(info.action, *keys);
    }
    return table;
}

KeyBindingTable& Table()
{
    static KeyBindingTable table = Load();
    return table;
}

void Save(KeyAction action)
{
    const KeyBindingTable& table = Table();
    const std::wstring id(InfoOf(action).id);
    const std::wstring value = FormatKeys(table.Keys(action));
    // A default needs no line; a null value removes it (Windows INI API).
    WritePrivateProfileStringW(Section, id.c_str(), table.IsDefault(action) ? nullptr : value.c_str(),
                               ConfigPath().c_str());
    Core::Platform::UserFilesChanged();
}
} // namespace

std::wstring KeyLabel(int virtualKey)
{
    const std::wstring_view symbol = KeySymbol(virtualKey);
    if (symbol.empty())
        return std::wstring(KeyName(virtualKey));

    const SDL_Scancode scancode = VkToScancode(virtualKey);
    const SDL_Keycode keycode =
        scancode == SDL_SCANCODE_UNKNOWN ? SDLK_UNKNOWN : SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, false);
    // A printable key: what this layout prints (a C cedilla on a Brazilian keyboard where a US one has ;).
    const bool printable = keycode > 0x20 && keycode <= 0xFFFF && (keycode < 0x7F || keycode >= 0xA0);
    if (printable)
        return std::wstring(1, static_cast<wchar_t>(std::towupper(static_cast<wint_t>(keycode))));
    return std::wstring(symbol);
}

const KeyBindingTable& KeyBindings()
{
    return Table();
}

void BindKey(KeyAction action, int virtualKey)
{
    Table().Set(action, virtualKey);
    Save(action);
}

void ResetKeyBinding(KeyAction action)
{
    Table().Reset(action);
    Save(action);
}

void ResetAllKeyBindings()
{
    for (const KeyActionInfo& info : KeyActionInfos())
    {
        if (!Table().IsDefault(info.action))
            ResetKeyBinding(info.action);
    }
}

bool IsActionPressed(KeyAction action)
{
    for (const int key : Table().Keys(action))
    {
        if (key != 0 && mu::ui::window::IsPress(key))
            return true;
    }
    return false;
}

} // namespace Core::Input
