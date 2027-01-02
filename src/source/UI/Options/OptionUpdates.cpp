#include "stdafx.h"

#include "UI/Options/OptionUpdates.h"

#include "Core/Input/KeyBindings.h"
#include "Data/GameConfig/PlayOptions.h"
#include "GameLogic/KeyConfiguration/ChatBoxConfiguration.h"
#include "I18N/All.h"
#include "UI/Chat/MessageType.h"
#include "UI/Core/WindowSystem.h"
#include "UI/HUD/ChatLogWindow.h"
#include "UI/Options/OptionWindow.h"

namespace UI::Options
{
void ApplySaved(bool autoAttack, bool whisperSound, bool slideHelp)
{
    Data::Config::PlayOptions& options = Data::Config::CurrentPlayOptions();
    options.autoAttack = autoAttack;
    options.whisperSound = whisperSound;
    options.slideHelp = slideHelp;
}

bool ApplySavedChatBox(std::uint8_t chatBox)
{
    namespace ChatBox = GameLogic::KeyConfiguration::ChatBox;
    const int lines = ChatBox::Lines(chatBox);
    if (lines > 0)
    {
        g_pChatListBox->SetNumberOfShowingLines(lines);
    }
    const float alpha = ChatBox::Alpha(chatBox);
    if (alpha > 0.f)
    {
        g_pChatListBox->SetBackAlpha(alpha);
    }
    return lines > 0 && alpha > 0.f;
}

void ResetForNewCharacter()
{
    Data::Config::PlayOptions& options = Data::Config::CurrentPlayOptions();
    const Data::Config::PlayOptions start;
    options.autoAttack = start.autoAttack;
    options.whisperSound = start.whisperSound;
    options.slideHelp = start.slideHelp;
    g_pChatListBox->SetNumberOfShowingLines(mu::ui::window::CChatLogWindow::DefaultShowingLines);
    g_pChatListBox->SetBackAlpha(mu::ui::window::CChatLogWindow::DefaultBackAlpha);
}

bool IsWhisperSoundOn()
{
    return Data::Config::CurrentPlayOptions().whisperSound;
}

void UpdateWindowOutsideGame()
{
    g_pOption->UpdateMouseEvent();
    g_pOption->UpdateKeyEvent();
    g_pOption->Update();
}

void RenderWindowOutsideGame()
{
    g_pOption->Render();
}

void ReportKeysMovedAtLoad()
{
    const std::vector<Core::Input::ActionId> moved = Core::Input::TakeKeysMovedAtLoad();
    if (moved.empty() || g_pSystemLogBox == nullptr)
        return;
    std::wstring text = I18N::Game::KeyBindingKeysMoved;
    for (std::size_t i = 0; i < moved.size(); ++i)
    {
        text += i == 0 ? L" " : L", ";
        text += KeyActionLabel(moved[i]);
    }
    g_pSystemLogBox->AddText(text.c_str(), mu::ui::window::TYPE_SYSTEM_MESSAGE);
}
}
