#include "stdafx.h"

#include "Core/Input/KeyBindings.h"

#include "Core/Input/ControlActions.h"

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
// The Controller column, a line of its own so an older line of keyboard keys keeps its meaning; an empty value is no
// button.
constexpr wchar_t PadSection[] = L"PadBindings";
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
    std::vector<ActionId> movedKeys;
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

std::map<std::string, FeatureQuery, std::less<>>& FeatureQueries()
{
    static std::map<std::string, FeatureQuery, std::less<>> queries;
    return queries;
}

// An action without a feature is always there; one whose feature no code registered is not.
bool FeatureOn(const KeyActionInfo& info)
{
    if (info.feature.empty())
        return true;
    const auto& queries = FeatureQueries();
    const auto found = queries.find(info.feature);
    return found != queries.end() && found->second != nullptr && found->second();
}

std::wstring ConfigPath()
{
    return GameConfig::GetInstance().GetConfigPath().wstring();
}

std::wstring Widened(std::string_view text)
{
    return std::wstring(text.begin(), text.end());
}

void Save(ActionId action)
{
    const KeyBindingTable& table = *Bindings().table;
    const std::wstring id = Widened(table.Catalog().Info(action).id);
    const std::wstring value = FormatKeys(table.Keys(action));
    // A default needs no line; a null value removes it (Windows INI API).
    WritePrivateProfileStringW(Section, id.c_str(), table.KeyboardIsDefault(action) ? nullptr : value.c_str(),
                               ConfigPath().c_str());
    const std::wstring pad = FormatChord(table.Keys(action)[PadColumn]);
    WritePrivateProfileStringW(PadSection, id.c_str(), table.PadIsDefault(action) ? nullptr : pad.c_str(),
                               ConfigPath().c_str());
}

// [Render] WasdMovement=1 of an older config.ini becomes the walking actions on W, S, A and D, taking those keys from
// the actions that had them; the line is removed so this happens once.
// The player's keys over the defaults. A key the player gave an action leaves any other action that had it, as a
// bind in the Controls tab does: a default the game added later, or a line edited by hand. Those other actions are
// saved and returned. Between two of the player's own lines the later action of the catalog keeps the key.
void Load(KeyBindingTable& table, std::vector<ActionId>& moved)
{
    const std::wstring path = ConfigPath();
    // The columns a line gives: the keyboard's two, or the Controller's one.
    struct Line
    {
        ActionId action;
        ActionKeys keys;
        int first;
        int count;
    };
    std::vector<Line> lines;
    for (const KeyActionInfo& info : table.Catalog().actions)
    {
        std::array<wchar_t, 64> value{};
        const std::wstring id = Widened(info.id);
        GetPrivateProfileStringW(Section, id.c_str(), Missing, value.data(), static_cast<DWORD>(value.size()),
                                 path.c_str());
        const std::optional<ActionKeys> keys = ParseKeys(value.data());
        if (keys && std::all_of(keys->begin(), keys->end(),
                                [&](const KeyChord& chord) { return !chord.IsSet() || FitsKind(info.kind, chord); }))
            lines.push_back({info.action, *keys, 0, KeyboardColumns});

        std::array<wchar_t, 64> pad{};
        GetPrivateProfileStringW(PadSection, id.c_str(), Missing, pad.data(), static_cast<DWORD>(pad.size()),
                                 path.c_str());
        const std::wstring_view padText(pad.data());
        if (padText == Missing)
            continue;
        ActionKeys padKeys{};
        if (!padText.empty())
        {
            const std::optional<KeyChord> chord = ParseChord(padText);
            if (!chord || !FitsColumn(PadColumn, *chord) || !FitsKind(info.kind, *chord))
                continue;
            padKeys[PadColumn] = *chord;
        }
        lines.push_back({info.action, padKeys, PadColumn, 1});
    }
    for (const Line& line : lines)
    {
        for (int column = line.first; column < line.first + line.count; ++column)
        {
            for (const ActionId loser : table.Bind(line.action, column, line.keys[static_cast<std::size_t>(column)]))
            {
                if (std::find(moved.begin(), moved.end(), loser) == moved.end())
                    moved.push_back(loser);
            }
        }
    }
    for (const ActionId loser : moved)
        Save(loser);
}

void MoveOldWasdSetting(KeyBindingTable& table, std::vector<ActionId>& moved)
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
            for (const ActionId loser : table.Bind(action, 0, KeyChord{key}))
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
        if (info.action == owner.action || info.kind == KeyKind::Modifier || info.context > owner.context ||
            !FeatureOn(info))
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

// `controlTest`: an on-screen control pressing the action (ControlActions) counts as its chord would.
template <typename KeyTest, typename ControlTest>
bool ActionMatches(ActionId action, KeyTest&& keyTest, ControlTest&& controlTest)
{
    State& state = Bindings();
    if (!state.table || state.suspended)
        return false;
    if (action.value < 0 || static_cast<std::size_t>(action.value) >= state.catalog.Size())
        return false;
    const KeyActionInfo& info = state.catalog.Info(action);
    if (!ContextOn(info.context) || !FeatureOn(info))
        return false;
    if (controlTest(action.value))
        return true;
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
    Load(*state.table, state.movedKeys);
    MoveOldWasdSetting(*state.table, state.movedKeys);
    Core::Platform::UserFilesChanged();
}

bool HasKeyActionCatalog()
{
    return Bindings().table.has_value();
}

void SetFeatureQuery(std::string_view feature, FeatureQuery query)
{
    FeatureQueries()[std::string(feature)] = query;
}

bool IsFeatureOn(std::string_view feature)
{
    KeyActionInfo info;
    info.feature = std::string(feature);
    return FeatureOn(info);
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

std::vector<ActionId> BindKey(ActionId action, int column, const KeyChord& chord)
{
    State& state = Bindings();
    std::vector<ActionId> losers = state.table->Bind(action, column, chord);
    for (const ActionId loser : losers)
        Save(loser);
    Save(action);
    Core::Platform::UserFilesChanged();
    return losers;
}

void ResetKeyBinding(ActionId action)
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

std::vector<ActionId> TakeKeysMovedAtLoad()
{
    return std::exchange(Bindings().movedKeys, {});
}

std::wstring KeyLabel(int virtualKey)
{
    if (const std::wstring_view pad = PadKeyLabel(virtualKey); !pad.empty())
        return std::wstring(pad);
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
    // Each modifier held with the key, then the key, as KeyLabel() shows them ("Ctrl+F", "RT+X").
    std::wstring text;
    for (const int modifier : ModifierKeys())
    {
        if ((chord.mods & ModifierBit(modifier)) != 0 && modifier != chord.key)
            text += KeyLabel(modifier) + L'+';
    }
    return text + KeyLabel(chord.key);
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

bool IsActionPressed(ActionId action)
{
    return ActionMatches(action, [](int key) { return mu::ui::window::IsPress(key); }, ControlActions::WasPressed);
}

bool IsActionDown(ActionId action)
{
    return ActionMatches(action, [](int key) { return IsKeyDown(key); }, ControlActions::IsHeld);
}

std::optional<ActionId> FindAction(std::string_view id)
{
    const State& state = Bindings();
    return state.table ? state.catalog.Find(id) : std::nullopt;
}

bool IsActionPressed(std::string_view id)
{
    const std::optional<ActionId> action = FindAction(id);
    return action && IsActionPressed(*action);
}

bool IsActionDown(std::string_view id)
{
    const std::optional<ActionId> action = FindAction(id);
    return action && IsActionDown(*action);
}

} // namespace Core::Input
