// The options window's Keys tab: every Core::Input::KeyAction with its keys. A click on a row's key
// waits for the next key (UpdateKeyCapture()), which then becomes the action's only key; Escape
// cancels. A row whose key another action also uses says which. Each change is saved at once
// (Core/Input/KeyBindings.h).
#include "stdafx.h"

#include "UI/Options/OptionWindow.h"

#include "Audio/DSPlaySound.h"
#include "Core/Input/KeyBindings.h"
#include "Core/Utilities/StringUtils.h"
#include "I18N/All.h"
#include "UI/Core/WindowCommon.h"

#include <RmlUi/Core/DataModelHandle.h>

namespace
{
using Core::Input::KeyAction;

const wchar_t* ActionLabel(KeyAction action)
{
    switch (action)
    {
    case KeyAction::Inventory:
        return I18N::Game::KeyActionInventory;
    case KeyAction::Character:
        return I18N::Game::KeyActionCharacter;
    case KeyAction::Quest:
        return I18N::Game::KeyActionQuest;
    case KeyAction::Party:
        return I18N::Game::KeyActionParty;
    case KeyAction::Guild:
        return I18N::Game::KeyActionGuild;
    case KeyAction::MasterSkillTree:
        return I18N::Game::KeyActionMasterSkillTree;
    case KeyAction::WindowMenu:
        return I18N::Game::KeyActionWindowMenu;
    case KeyAction::CommandWindow:
        return I18N::Game::KeyActionCommandWindow;
    case KeyAction::Friends:
        return I18N::Game::KeyActionFriends;
    case KeyAction::Help:
        return I18N::Game::KeyActionHelp;
    case KeyAction::ChatCommands:
        return I18N::Game::KeyActionChatCommands;
    case KeyAction::MoveMap:
        return I18N::Game::KeyActionMoveMap;
    case KeyAction::MiniMap:
        return I18N::Game::KeyActionMiniMap;
    case KeyAction::GensRanking:
        return I18N::Game::KeyActionGensRanking;
    case KeyAction::MuHelperToggle:
        return I18N::Game::KeyActionMUHelperToggle;
    case KeyAction::MuHelperWindow:
        return I18N::Game::KeyActionMUHelperWindow;
    case KeyAction::ItemHotKey1:
        return I18N::Game::KeyActionItemHotkey1;
    case KeyAction::ItemHotKey2:
        return I18N::Game::KeyActionItemHotkey2;
    case KeyAction::ItemHotKey3:
        return I18N::Game::KeyActionItemHotkey3;
    case KeyAction::ItemHotKey4:
        return I18N::Game::KeyActionItemHotkey4;
    case KeyAction::Count:
        break;
    }
    return L"";
}

// "I / V" as the row shows an action's keys.
std::wstring KeysText(const Core::Input::ActionKeys& keys)
{
    std::wstring text;
    for (const int key : keys)
    {
        if (key == 0)
            continue;
        if (!text.empty())
            text += L" / ";
        text += Core::Input::KeyLabel(key);
    }
    return text.empty() ? std::wstring(I18N::Game::KeyBindingNone) : text;
}

bool IsAction(int action)
{
    return action >= 0 && action < Core::Input::KeyActionCount;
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

    const Core::Input::KeyBindingTable& table = Core::Input::KeyBindings();
    std::vector<KeyRowModel> rows;
    rows.reserve(Core::Input::KeyActionInfos().size());
    for (const Core::Input::KeyActionInfo& info : Core::Input::KeyActionInfos())
    {
        KeyRowModel row;
        row.action = static_cast<int>(info.action);
        row.label = StringUtils::WideToNarrow(ActionLabel(info.action));
        row.capturing = row.action == m_iCapturingKeyAction;
        const std::wstring keyText =
            row.capturing ? std::wstring(I18N::Game::KeyBindingPress) : KeysText(table.Keys(info.action));
        row.keyText = StringUtils::WideToNarrow(keyText.c_str());
        row.custom = !table.IsDefault(info.action);

        std::wstring note;
        for (const KeyAction other : table.Conflicts(info.action))
        {
            note += note.empty() ? std::wstring(I18N::Game::KeyBindingAlsoUsedBy) + L" " : L", ";
            note += ActionLabel(other);
        }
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
        return true;
    if (!IsVisible() || !IsAction(m_iCapturingKeyAction))
    {
        m_iCapturingKeyAction = -1;
        return true;
    }

    if (mu::ui::window::IsPress(VK_ESCAPE))
    {
        m_iCapturingKeyAction = -1;
        PlayBuffer(SOUND_CLICK01);
        return false;
    }
    for (const int key : Core::Input::BindableKeys())
    {
        if (mu::ui::window::IsPress(key))
        {
            Core::Input::BindKey(static_cast<KeyAction>(m_iCapturingKeyAction), key);
            m_iCapturingKeyAction = -1;
            PlayBuffer(SOUND_CLICK01);
            break;
        }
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
    PlayBuffer(SOUND_CLICK01);
}

void mu::ui::window::COptionWindow::RmlResetKey(int action)
{
    if (!IsAction(action))
        return;
    m_iCapturingKeyAction = -1;
    Core::Input::ResetKeyBinding(static_cast<KeyAction>(action));
    PlayBuffer(SOUND_CLICK01);
}

void mu::ui::window::COptionWindow::RmlResetAllKeys()
{
    m_iCapturingKeyAction = -1;
    Core::Input::ResetAllKeyBindings();
    PlayBuffer(SOUND_CLICK01);
}
