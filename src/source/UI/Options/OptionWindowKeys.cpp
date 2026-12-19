// The options window's Keys tab: every action of Data/Input/KeyActions.json with its keys. A click on a row's key
// waits for the next key with the modifiers held (UpdateKeyCapture()), which then becomes the action's first key;
// Escape cancels. An action of the same context that had that key loses it, and the row says so. Each change is
// saved at once (Core/Input/KeyBindings.h).
#include "stdafx.h"

#include "UI/Options/OptionWindow.h"
#include "UI/Options/OptionUpdates.h"

#include "Audio/DSPlaySound.h"
#include "Core/Input/KeyBindings.h"
#include "Core/Utilities/StringUtils.h"
#include "I18N/All.h"
#include "UI/Core/WindowCommon.h"

#include <RmlUi/Core/DataModelHandle.h>

#include <array>
#include <map>
#include <string>

namespace
{
using Core::Input::KeyAction;

// In KeyAction order.
// clang-format off
const std::array<const wchar_t* const*, Core::Input::KeyActionCount> s_Labels{
    &I18N::Game::KeyActionInventory, &I18N::Game::KeyActionCharacter, &I18N::Game::KeyActionQuest,
    &I18N::Game::KeyActionParty, &I18N::Game::KeyActionGuild, &I18N::Game::KeyActionMasterSkillTree,
    &I18N::Game::KeyActionWindowMenu, &I18N::Game::KeyActionCommandWindow, &I18N::Game::KeyActionFriends,
    &I18N::Game::KeyActionHelp, &I18N::Game::KeyActionChatCommands, &I18N::Game::KeyActionMoveMap,
    &I18N::Game::KeyActionMiniMap, &I18N::Game::KeyActionGensRanking, &I18N::Game::KeyActionInGameShop,
    &I18N::Game::KeyActionMUHelperToggle, &I18N::Game::KeyActionMUHelperWindow, &I18N::Game::KeyActionHideWindows,
    &I18N::Game::KeyActionItemHotkey1, &I18N::Game::KeyActionItemHotkey2, &I18N::Game::KeyActionItemHotkey3,
    &I18N::Game::KeyActionItemHotkey4, &I18N::Game::KeyActionPickUpItems, &I18N::Game::KeyActionInventoryExtension,
    &I18N::Game::KeyActionRepairMode, &I18N::Game::KeyActionPersonalShop, &I18N::Game::KeyActionStorageExtension,
    &I18N::Game::KeyActionShopRepair, &I18N::Game::KeyActionShopRepairAll,
    &I18N::Game::KeyActionSkillSlot1, &I18N::Game::KeyActionSkillSlot2, &I18N::Game::KeyActionSkillSlot3,
    &I18N::Game::KeyActionSkillSlot4, &I18N::Game::KeyActionSkillSlot5, &I18N::Game::KeyActionSkillSlot6,
    &I18N::Game::KeyActionSkillSlot7, &I18N::Game::KeyActionSkillSlot8, &I18N::Game::KeyActionSkillSlot9,
    &I18N::Game::KeyActionSkillSlot10, &I18N::Game::KeyActionAssignHotkey,
    &I18N::Game::KeyActionPetCommand1, &I18N::Game::KeyActionPetCommand2, &I18N::Game::KeyActionPetCommand3,
    &I18N::Game::KeyActionPetCommand4,
    &I18N::Game::KeyActionForceAttack, &I18N::Game::KeyActionStandAndAttack, &I18N::Game::KeyActionGuildSkill,
    &I18N::Game::KeyActionItemNames,
    &I18N::Game::KeyActionWalkForward, &I18N::Game::KeyActionWalkBack, &I18N::Game::KeyActionWalkLeft,
    &I18N::Game::KeyActionWalkRight,
    &I18N::Game::KeyActionChatMessagesOnly, &I18N::Game::KeyActionChatWhisperLock, &I18N::Game::KeyActionChatResize,
    &I18N::Game::KeyActionChatFrame, &I18N::Game::KeyActionChatScrollUp, &I18N::Game::KeyActionChatScrollDown,
    &I18N::Game::KeyActionChatMacro1, &I18N::Game::KeyActionChatMacro2, &I18N::Game::KeyActionChatMacro3,
    &I18N::Game::KeyActionChatMacro4, &I18N::Game::KeyActionChatMacro5, &I18N::Game::KeyActionChatMacro6,
    &I18N::Game::KeyActionChatMacro7, &I18N::Game::KeyActionChatMacro8, &I18N::Game::KeyActionChatMacro9,
    &I18N::Game::KeyActionChatMacro10,
    &I18N::Game::KeyActionCameraNextMode, &I18N::Game::KeyActionCameraResetView, &I18N::Game::KeyActionCameraZoomLock,
    &I18N::Game::KeyActionFreeCameraForward, &I18N::Game::KeyActionFreeCameraBack,
    &I18N::Game::KeyActionFreeCameraLeft, &I18N::Game::KeyActionFreeCameraRight, &I18N::Game::KeyActionFreeCameraUp,
    &I18N::Game::KeyActionFreeCameraDown, &I18N::Game::KeyActionFreeCameraFast,
    &I18N::Game::KeyActionMonsterHealthBars, &I18N::Game::KeyActionScreenshot,
};
// clang-format on

std::wstring ActionLabel(Core::Input::ActionId action)
{
    return UI::Options::KeyActionLabel(action);
}

} // namespace

static std::map<std::string, const wchar_t* const*, std::less<>>& ExtraLabels()
{
    static std::map<std::string, const wchar_t* const*, std::less<>> labels;
    return labels;
}

void UI::Options::RegisterKeyActionLabel(std::string_view id, const wchar_t* const* text)
{
    ExtraLabels()[std::string(id)] = text;
}

std::wstring UI::Options::KeyActionLabel(Core::Input::ActionId action)
{
    if (action.value >= 0 && action.value < Core::Input::KeyActionCount)
        return *s_Labels[static_cast<std::size_t>(action.value)];
    if (!Core::Input::HasKeyActionCatalog())
        return {};
    const std::string& id = Core::Input::KeyBindings().Catalog().Info(action).id;
    const auto found = ExtraLabels().find(id);
    if (found != ExtraLabels().end() && found->second != nullptr)
        return *found->second;
    return std::wstring(id.begin(), id.end());
}

namespace
{
// "I / Ctrl+V" as the row shows an action's keys.
std::wstring KeysText(const Core::Input::ActionKeys& keys)
{
    std::wstring text;
    for (const Core::Input::KeyChord& chord : keys)
    {
        if (!chord.IsSet())
            continue;
        if (!text.empty())
            text += L" / ";
        text += Core::Input::ChordLabel(chord);
    }
    return text.empty() ? std::wstring(I18N::Game::KeyBindingNone) : text;
}

bool IsAction(int action)
{
    return action >= 0 && Core::Input::HasKeyActionCatalog() &&
           static_cast<std::size_t>(action) < Core::Input::KeyBindings().Catalog().Size();
}

std::wstring ActionList(const std::wstring& lead, const std::vector<Core::Input::ActionId>& actions)
{
    std::wstring text;
    for (const Core::Input::ActionId other : actions)
    {
        text += text.empty() ? lead + L" " : L", ";
        text += ActionLabel(other);
    }
    return text;
}
} // namespace

void mu::ui::window::COptionWindow::BindKeyBindingModel(Rml::DataModelConstructor& c, OptionRmlModel& model)
{
    c.Bind("tab_keys_label", &model.tabKeysLabel);
    c.Bind("keys_hint", &model.keysHint);
    c.Bind("key_default_label", &model.keyDefaultLabel);
    c.Bind("keys_reset_all_label", &model.keysResetAllLabel);
    auto keyRow = c.RegisterStruct<KeyRowModel>();
    keyRow.RegisterMember("action", &KeyRowModel::action);
    keyRow.RegisterMember("label", &KeyRowModel::label);
    keyRow.RegisterMember("key_text", &KeyRowModel::keyText);
    keyRow.RegisterMember("note", &KeyRowModel::note);
    keyRow.RegisterMember("capturing", &KeyRowModel::capturing);
    keyRow.RegisterMember("custom", &KeyRowModel::custom);
    c.RegisterArray<std::vector<KeyRowModel>>();
    c.Bind("key_rows", &model.keyRows);

    c.BindEventCallback("option_capture_key",
                        [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& arguments)
                        {
                            if (arguments.size() == 1)
                                RmlCaptureKey(arguments[0].Get<int>(-1));
                        });
    c.BindEventCallback("option_reset_key",
                        [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& arguments)
                        {
                            if (arguments.size() == 1)
                                RmlResetKey(arguments[0].Get<int>(-1));
                        });
    c.BindEventCallback("option_reset_all_keys",
                        [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { RmlResetAllKeys(); });
}

void mu::ui::window::COptionWindow::SyncKeyBindingModel(OptionRmlModel& model)
{
    SyncLabel(model.tabKeysLabel, "tab_keys_label", I18N::Game::KeysTab);
    SyncLabel(model.keysHint, "keys_hint", I18N::Game::KeysTabHint);
    SyncLabel(model.keyDefaultLabel, "key_default_label", I18N::Game::KeyBindingDefault);
    SyncLabel(model.keysResetAllLabel, "keys_reset_all_label", I18N::Game::KeyBindingsResetAll);
    if (!Core::Input::HasKeyActionCatalog())
        return;

    const Core::Input::KeyBindingTable& table = Core::Input::KeyBindings();
    std::vector<KeyRowModel> rows;
    rows.reserve(table.Catalog().actions.size());
    for (const Core::Input::KeyActionInfo& info : table.Catalog().actions)
    {
        // An action whose feature is off is not listed.
        if (!table.IsAvailable(info.action))
            continue;
        KeyRowModel row;
        row.action = info.action.value;
        row.label = StringUtils::WideToNarrow(ActionLabel(info.action).c_str());
        row.capturing = row.action == m_iCapturingKeyAction;
        const std::wstring keyText =
            row.capturing ? std::wstring(I18N::Game::KeyBindingPress) : KeysText(table.Keys(info.action));
        row.keyText = StringUtils::WideToNarrow(keyText.c_str());
        row.custom = !table.IsDefault(info.action);

        std::wstring note = ActionList(I18N::Game::KeyBindingAlsoUsedBy, table.Conflicts(info.action));
        if (note.empty() && row.action == m_iLastBoundKeyAction)
            note = ActionList(I18N::Game::KeyBindingRemovedFrom, m_LastKeyLosers);
        row.note = StringUtils::WideToNarrow(note.c_str());
        rows.push_back(std::move(row));
    }

    if (model.keyRows != rows)
    {
        model.keyRows = std::move(rows);
        m_RmlView.MarkDirty("key_rows");
    }
}

bool mu::ui::window::COptionWindow::UpdateKeyCapture()
{
    if (m_iCapturingKeyAction == -1)
    {
        Core::Input::SetActionsSuspended(false);
        return true;
    }
    if (!IsVisible() || !IsAction(m_iCapturingKeyAction) || !Core::Input::HasKeyActionCatalog())
    {
        m_iCapturingKeyAction = -1;
        return true;
    }
    Core::Input::SetActionsSuspended(true);

    if (mu::ui::window::IsPress(VK_ESCAPE))
    {
        m_iCapturingKeyAction = -1;
        PlayBuffer(SOUND_CLICK01);
        return false;
    }

    const Core::Input::ActionId action(m_iCapturingKeyAction);
    const bool modifierAction =
        Core::Input::KeyBindings().Catalog().Info(action).kind == Core::Input::KeyKind::Modifier;
    std::optional<Core::Input::KeyChord> chord;
    if (modifierAction)
    {
        for (const int key : Core::Input::ModifierKeys())
        {
            if (mu::ui::window::IsPress(key))
                chord = Core::Input::KeyChord{key};
        }
    }
    else
    {
        for (const int key : Core::Input::BindableKeys())
        {
            if (mu::ui::window::IsPress(key))
                chord = Core::Input::KeyChord{key, Core::Input::HeldModifiers()};
        }
    }
    if (chord)
    {
        m_LastKeyLosers = Core::Input::BindKey(action, 0, *chord);
        m_iLastBoundKeyAction = m_iCapturingKeyAction;
        m_iCapturingKeyAction = -1;
        PlayBuffer(SOUND_CLICK01);
    }
    // The key that was taken, and any other key while waiting, reaches no other window.
    return false;
}

void mu::ui::window::COptionWindow::RmlCaptureKey(int action)
{
    if (!IsAction(action))
        return;
    // A second click on the waiting row cancels it.
    m_iCapturingKeyAction = m_iCapturingKeyAction == action ? -1 : action;
    m_iLastBoundKeyAction = -1;
    PlayBuffer(SOUND_CLICK01);
}

void mu::ui::window::COptionWindow::RmlResetKey(int action)
{
    if (!IsAction(action) || !Core::Input::HasKeyActionCatalog())
        return;
    m_iCapturingKeyAction = -1;
    m_iLastBoundKeyAction = -1;
    Core::Input::ResetKeyBinding(Core::Input::ActionId(action));
    PlayBuffer(SOUND_CLICK01);
}

void mu::ui::window::COptionWindow::RmlResetAllKeys()
{
    if (!Core::Input::HasKeyActionCatalog())
        return;
    m_iCapturingKeyAction = -1;
    m_iLastBoundKeyAction = -1;
    Core::Input::ResetAllKeyBindings();
    PlayBuffer(SOUND_CLICK01);
}
