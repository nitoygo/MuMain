// The options window's Controls tab: every action of Data/Input/KeyActions.json with its keys. A click on a row's key
// waits for the next key with the modifiers held (UpdateKeyCapture()), which then becomes that column's key (the third,
// Controller, takes a gamepad button);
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
    &I18N::Game::KeyActionChat,
    &I18N::Game::KeyActionChatMacro1, &I18N::Game::KeyActionChatMacro2, &I18N::Game::KeyActionChatMacro3,
    &I18N::Game::KeyActionChatMacro4, &I18N::Game::KeyActionChatMacro5, &I18N::Game::KeyActionChatMacro6,
    &I18N::Game::KeyActionChatMacro7, &I18N::Game::KeyActionChatMacro8, &I18N::Game::KeyActionChatMacro9,
    &I18N::Game::KeyActionChatMacro10,
    &I18N::Game::KeyActionCameraNextMode, &I18N::Game::KeyActionCameraResetView, &I18N::Game::KeyActionCameraZoomLock,
    &I18N::Game::KeyActionFreeCameraForward, &I18N::Game::KeyActionFreeCameraBack,
    &I18N::Game::KeyActionFreeCameraLeft, &I18N::Game::KeyActionFreeCameraRight, &I18N::Game::KeyActionFreeCameraUp,
    &I18N::Game::KeyActionFreeCameraDown, &I18N::Game::KeyActionFreeCameraFast,
    &I18N::Game::KeyActionMonsterHealthBars, &I18N::Game::KeyActionScreenshot, &I18N::Game::KeyActionInteract,
};
// clang-format on

std::wstring ActionLabel(Core::Input::ActionId action)
{
    return UI::Options::KeyActionLabel(action);
}

} // namespace

// The texts of names the game has no text of its own for: the actions and categories of extra files.
static std::map<std::string, const wchar_t* const*, std::less<>>& ExtraLabels()
{
    static std::map<std::string, const wchar_t* const*, std::less<>> labels;
    return labels;
}

static std::wstring LabelOf(std::string_view name)
{
    const auto found = ExtraLabels().find(name);
    if (found != ExtraLabels().end() && found->second != nullptr)
        return *found->second;
    return std::wstring(name.begin(), name.end());
}

void UI::Options::RegisterKeyLabel(std::string_view name, const wchar_t* const* text)
{
    ExtraLabels()[std::string(name)] = text;
}

std::wstring UI::Options::KeyActionLabel(Core::Input::ActionId action)
{
    if (action.value >= 0 && action.value < Core::Input::KeyActionCount)
        return *s_Labels[static_cast<std::size_t>(action.value)];
    if (!Core::Input::HasKeyActionCatalog())
        return {};
    return LabelOf(Core::Input::KeyBindings().Catalog().Info(action).id);
}

namespace
{
// The shipped categories' texts; an extra file's category shows its registered text, else its name.
// clang-format off
constexpr std::array<std::pair<std::string_view, const wchar_t* const*>, 8> s_Categories{{
    {"Windows", &I18N::Game::KeyCategoryWindows},
    {"Items", &I18N::Game::KeyCategoryItems},
    {"Skills", &I18N::Game::KeyCategorySkills},
    {"Combat", &I18N::Game::KeyCategoryCombat},
    {"Movement", &I18N::Game::KeyCategoryMovement},
    {"Chat", &I18N::Game::KeyCategoryChat},
    {"Camera", &I18N::Game::KeyCategoryCamera},
    {"System", &I18N::Game::KeyCategorySystem},
}};
// clang-format on

std::wstring CategoryLabel(std::string_view category)
{
    for (const auto& [name, text] : s_Categories)
    {
        if (name == category)
            return *text;
    }
    return LabelOf(category);
}

std::string KeyText(const Core::Input::KeyChord& chord)
{
    return StringUtils::WideToNarrow(chord.IsSet() ? Core::Input::ChordLabel(chord).c_str() : L"");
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
    c.Bind("key_action_column_label", &model.keyActionColumnLabel);
    c.Bind("key_primary_label", &model.keyPrimaryLabel);
    c.Bind("key_secondary_label", &model.keySecondaryLabel);
    c.Bind("key_pad_label", &model.keyPadLabel);
    c.Bind("key_default_label", &model.keyDefaultLabel);
    c.Bind("keys_reset_all_label", &model.keysResetAllLabel);
    auto keyRow = c.RegisterStruct<KeyRowModel>();
    keyRow.RegisterMember("action", &KeyRowModel::action);
    keyRow.RegisterMember("label", &KeyRowModel::label);
    keyRow.RegisterMember("primary", &KeyRowModel::primary);
    keyRow.RegisterMember("secondary", &KeyRowModel::secondary);
    keyRow.RegisterMember("pad", &KeyRowModel::pad);
    keyRow.RegisterMember("note", &KeyRowModel::note);
    keyRow.RegisterMember("capturing", &KeyRowModel::capturing);
    keyRow.RegisterMember("custom", &KeyRowModel::custom);
    c.RegisterArray<std::vector<KeyRowModel>>();
    c.Bind("key_rows", &model.keyRows);

    c.BindEventCallback("option_capture_key",
                        [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& arguments)
                        {
                            if (arguments.size() == 2)
                                RmlCaptureKey(arguments[0].Get<int>(-1), arguments[1].Get<int>(-1));
                        });
    // Mouseup fires for every button; "button" == 1 is the right one, which clears the key.
    c.BindEventCallback("option_clear_key",
                        [this](Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& arguments)
                        {
                            if (event.GetParameter<int>("button", -1) == 1 && arguments.size() == 2)
                                RmlClearKey(arguments[0].Get<int>(-1), arguments[1].Get<int>(-1));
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
    SyncLabel(model.tabKeysLabel, "tab_keys_label", I18N::Game::ControlsTab);
    SyncLabel(model.keysHint, "keys_hint", I18N::Game::ControlsTabHint);
    SyncLabel(model.keyActionColumnLabel, "key_action_column_label", I18N::Game::KeyBindingActionColumn);
    SyncLabel(model.keyPrimaryLabel, "key_primary_label", I18N::Game::KeyBindingPrimary);
    SyncLabel(model.keySecondaryLabel, "key_secondary_label", I18N::Game::KeyBindingSecondary);
    SyncLabel(model.keyPadLabel, "key_pad_label", I18N::Game::KeyBindingController);
    SyncLabel(model.keyDefaultLabel, "key_default_label", I18N::Game::KeyBindingDefault);
    SyncLabel(model.keysResetAllLabel, "keys_reset_all_label", I18N::Game::KeyBindingsResetAll);
    if (!Core::Input::HasKeyActionCatalog())
        return;

    const Core::Input::KeyBindingTable& table = Core::Input::KeyBindings();
    const Core::Input::KeyActionCatalog& catalog = table.Catalog();
    std::vector<KeyRowModel> rows;
    rows.reserve(catalog.actions.size() + catalog.categories.size());
    const std::string press = StringUtils::WideToNarrow(I18N::Game::KeyBindingPress);
    for (const std::string& category : catalog.categories)
    {
        bool heading = false;
        for (const Core::Input::KeyActionInfo& info : catalog.actions)
        {
            // An action whose feature is off is not listed; a category without one shown is not either.
            if (info.category != category || !Core::Input::IsFeatureOn(info.feature))
                continue;
            if (!heading)
            {
                KeyRowModel header;
                header.label = StringUtils::WideToNarrow(CategoryLabel(category).c_str());
                rows.push_back(std::move(header));
                heading = true;
            }
            KeyRowModel row;
            row.action = info.action.value;
            row.label = StringUtils::WideToNarrow(ActionLabel(info.action).c_str());
            if (row.action == m_iCapturingKeyAction)
                row.capturing = m_iCapturingKeyColumn;
            const Core::Input::ActionKeys& keys = table.Keys(info.action);
            row.primary = row.capturing == 0 ? press : KeyText(keys[0]);
            row.secondary = row.capturing == 1 ? press : KeyText(keys[1]);
            row.pad = row.capturing == Core::Input::PadColumn ? press : KeyText(keys[Core::Input::PadColumn]);
            row.custom = !table.IsDefault(info.action);
            if (row.action == m_iLastBoundKeyAction)
                row.note =
                    StringUtils::WideToNarrow(ActionList(I18N::Game::KeyBindingRemovedFrom, m_LastKeyLosers).c_str());
            rows.push_back(std::move(row));
        }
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
    // Only keys of the waiting column count: a controller button for the Controller column, held with the pad's
    // modifier; a keyboard key for the others, held with the keyboard's.
    const int column = m_iCapturingKeyColumn;
    const auto heldMods = static_cast<std::uint8_t>(
        Core::Input::HeldModifiers() & (column == Core::Input::PadColumn ? Core::Input::ModPad : ~Core::Input::ModPad));
    std::optional<Core::Input::KeyChord> chord;
    for (const int key : modifierAction ? Core::Input::ModifierKeys() : Core::Input::BindableKeys())
    {
        const Core::Input::KeyChord pressed{key, modifierAction ? std::uint8_t{0} : heldMods};
        if (mu::ui::window::IsPress(key) && Core::Input::FitsColumn(column, pressed))
            chord = pressed;
    }
    if (chord)
    {
        m_LastKeyLosers = Core::Input::BindKey(action, m_iCapturingKeyColumn, *chord);
        m_iLastBoundKeyAction = m_iCapturingKeyAction;
        m_iCapturingKeyAction = -1;
        PlayBuffer(SOUND_CLICK01);
    }
    // The key that was taken, and any other key while waiting, reaches no other window.
    return false;
}

void mu::ui::window::COptionWindow::RmlCaptureKey(int action, int column)
{
    if (!IsAction(action) || column < 0 || column >= Core::Input::MaxKeysPerAction)
        return;
    // A second click on the waiting key cancels it.
    const bool waiting = m_iCapturingKeyAction == action && m_iCapturingKeyColumn == column;
    m_iCapturingKeyAction = waiting ? -1 : action;
    m_iCapturingKeyColumn = column;
    m_iLastBoundKeyAction = -1;
    PlayBuffer(SOUND_CLICK01);
}

void mu::ui::window::COptionWindow::RmlClearKey(int action, int column)
{
    if (!IsAction(action) || column < 0 || column >= Core::Input::MaxKeysPerAction ||
        !Core::Input::HasKeyActionCatalog())
        return;
    m_iCapturingKeyAction = -1;
    m_iLastBoundKeyAction = -1;
    Core::Input::BindKey(Core::Input::ActionId(action), column, {});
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
