#include "stdafx.h"

#include "Core/Input/KeyBindings.h"

#include "Core/Input/KeyState.h"
#include "Core/Platform/UserFolder.h"
#include "Core/Platform/WinCompat.h"
#include "Core/Platform/WinIni.h" // private-profile (.ini) API
#include "Data/GameConfig/GameConfig.h"
#include "UI/Core/WindowCommon.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cwctype>
#include <map>
#include <memory>
#include <optional>
#include <utility>

#include <SDL3/SDL.h>

namespace Core::Input
{
namespace
{
constexpr wchar_t Section[] = L"KeyBindings";
// What a missing line reads as: not a key name, so the action keeps its default.
constexpr wchar_t Missing[] = L"?";
// The old on/off setting of WASD movement, which the walking actions replace.
constexpr wchar_t OldWasdSection[] = L"Render";
constexpr wchar_t OldWasdKey[] = L"WasdMovement";

struct State
{
    KeyActionCatalog catalog;
    std::optional<KeyBindingTable> table;
    std::vector<ContextQuery> queries; // by context index
    std::vector<KeyAction> movedByWalkingKeys;
    bool suspended = false;
};

State& Bindings()
{
    static State state;
    return state;
}

std::map<std::string, ContextQuery, std::less<>>& PendingQueries()
{
    static std::map<std::string, ContextQuery, std::less<>> queries;
    return queries;
}

std::wstring ConfigPath()
{
    return GameConfig::GetInstance().GetConfigPath().wstring();
}

std::wstring Widened(std::string_view text)
{
    return std::wstring(text.begin(), text.end());
}

void Load(KeyBindingTable& table)
{
    const std::wstring path = ConfigPath();
    for (const KeyActionInfo& info : table.Catalog().actions)
    {
        std::array<wchar_t, 64> value{};
        const std::wstring id = Widened(IdOf(info.action));
        GetPrivateProfileStringW(Section, id.c_str(), Missing, value.data(), static_cast<DWORD>(value.size()),
                                 path.c_str());
        const std::optional<ActionKeys> keys = ParseKeys(value.data());
        if (keys && std::all_of(keys->begin(), keys->end(),
                                [&](const KeyChord& chord) { return !chord.IsSet() || FitsKind(info.kind, chord); }))
            table.SetKeys(info.action, *keys);
    }
}

void Save(KeyAction action)
{
    const KeyBindingTable& table = *Bindings().table;
    const std::wstring id = Widened(IdOf(action));
    const std::wstring value = FormatKeys(table.Keys(action));
    // A default needs no line; a null value removes it (Windows INI API).
    WritePrivateProfileStringW(Section, id.c_str(), table.IsDefault(action) ? nullptr : value.c_str(),
                               ConfigPath().c_str());
}

// [Render] WasdMovement=1 of an older config.ini becomes the walking actions on W, S, A and D, taking those keys from
// the actions that had them; the line is removed so this happens once.
void MoveOldWasdSetting(KeyBindingTable& table, std::vector<KeyAction>& moved)
{
    const std::wstring path = ConfigPath();
    const UINT old = GetPrivateProfileIntW(OldWasdSection, OldWasdKey, -1, path.c_str());
    if (old == static_cast<UINT>(-1))
        return;
    if (old != 0)
    {
        constexpr std::array<std::pair<KeyAction, int>, 4> walking{{{KeyAction::WalkForward, 'W'},
                                                                    {KeyAction::WalkBack, 'S'},
                                                                    {KeyAction::WalkLeft, 'A'},
                                                                    {KeyAction::WalkRight, 'D'}}};
        for (const auto& [action, key] : walking)
        {
            if (table.HasKey(action))
                continue;
            for (const KeyAction loser : table.Bind(action, 0, KeyChord{key}))
            {
                Save(loser);
                moved.push_back(loser);
            }
            Save(action);
        }
    }
    WritePrivateProfileStringW(OldWasdSection, OldWasdKey, nullptr, path.c_str());
}

bool ContextOn(int context)
{
    const std::vector<ContextQuery>& queries = Bindings().queries;
    const auto index = static_cast<std::size_t>(context);
    return index >= queries.size() || queries[index] == nullptr || queries[index]();
}

bool Held(const KeyChord& chord, std::uint8_t held)
{
    return (chord.mods & ~held) == 0;
}

// Whether `chord` of `action`, matching the keys now, is the one that counts: no action of a higher context that is
// on matches the same key, and none of the same context matches it with more modifiers.
bool Wins(const KeyActionInfo& owner, const KeyChord& chord, std::uint8_t held)
{
    const State& state = Bindings();
    const int modifiers = std::popcount(chord.mods);
    for (const KeyActionInfo& info : state.catalog.actions)
    {
        if (info.action == owner.action || info.kind == KeyKind::Modifier || info.context > owner.context)
            continue;
        for (const KeyChord& other : state.table->Keys(info.action))
        {
            if (other.key != chord.key || !Held(other, held))
                continue;
            if (info.context < owner.context && ContextOn(info.context))
                return false;
            if (info.context == owner.context && std::popcount(other.mods) > modifiers)
                return false;
        }
    }
    return true;
}

template <typename KeyTest> bool ActionMatches(KeyAction action, KeyTest&& keyTest)
{
    State& state = Bindings();
    if (!state.table || state.suspended)
        return false;
    const KeyActionInfo& info = state.catalog.Info(action);
    if (!ContextOn(info.context))
        return false;
    const std::uint8_t held = HeldModifiers();
    for (const KeyChord& chord : state.table->Keys(action))
    {
        if (!chord.IsSet() || !keyTest(chord.key))
            continue;
        if (info.kind == KeyKind::Modifier || (Held(chord, held) && Wins(info, chord, held)))
            return true;
    }
    return false;
}
} // namespace

void SetKeyActionCatalog(KeyActionCatalog catalog)
{
    State& state = Bindings();
    state.catalog = std::move(catalog);
    state.table.emplace(state.catalog);
    state.queries.assign(state.catalog.contexts.size(), nullptr);
    for (const auto& [context, query] : PendingQueries())
    {
        const int index = state.catalog.ContextIndex(context);
        if (index >= 0)
            state.queries[static_cast<std::size_t>(index)] = query;
    }
}

void LoadPlayerKeyBindings()
{
    State& state = Bindings();
    Load(*state.table);
    MoveOldWasdSetting(*state.table, state.movedByWalkingKeys);
    Core::Platform::UserFilesChanged();
}

bool HasKeyActionCatalog()
{
    return Bindings().table.has_value();
}

void SetContextQuery(std::string_view context, ContextQuery query)
{
    PendingQueries()[std::string(context)] = query;
    State& state = Bindings();
    const int index = state.catalog.ContextIndex(context);
    if (index >= 0 && static_cast<std::size_t>(index) < state.queries.size())
        state.queries[static_cast<std::size_t>(index)] = query;
}

const KeyBindingTable& KeyBindings()
{
    return *Bindings().table;
}

std::vector<KeyAction> BindKey(KeyAction action, int column, const KeyChord& chord)
{
    State& state = Bindings();
    std::vector<KeyAction> losers = state.table->Bind(action, column, chord);
    for (const KeyAction loser : losers)
        Save(loser);
    Save(action);
    Core::Platform::UserFilesChanged();
    return losers;
}

void ResetKeyBinding(KeyAction action)
{
    Bindings().table->Reset(action);
    Save(action);
    Core::Platform::UserFilesChanged();
}

void ResetAllKeyBindings()
{
    KeyBindingTable& table = *Bindings().table;
    for (const KeyActionInfo& info : table.Catalog().actions)
    {
        if (!table.IsDefault(info.action))
        {
            table.Reset(info.action);
            Save(info.action);
        }
    }
    Core::Platform::UserFilesChanged();
}

std::vector<KeyAction> TakeMovedByWalkingKeys()
{
    return std::exchange(Bindings().movedByWalkingKeys, {});
}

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

std::wstring ChordLabel(const KeyChord& chord)
{
    if (!chord.IsSet())
        return {};
    // FormatChord's modifier names, then the key as this layout shows it.
    const std::wstring text = FormatChord(chord);
    const std::wstring_view name = KeyName(chord.key);
    return text.substr(0, text.size() - name.size()) + KeyLabel(chord.key);
}

std::uint8_t HeldModifiers()
{
    std::uint8_t held = ModNone;
    for (const int key : ModifierKeys())
    {
        if (IsKeyDown(key))
            held = static_cast<std::uint8_t>(held | ModifierBit(key));
    }
    return held;
}

void SetActionsSuspended(bool suspended)
{
    Bindings().suspended = suspended;
}

bool IsActionPressed(KeyAction action)
{
    return ActionMatches(action, [](int key) { return mu::ui::window::IsPress(key); });
}

bool IsActionDown(KeyAction action)
{
    return ActionMatches(action, [](int key) { return IsKeyDown(key); });
}

} // namespace Core::Input
