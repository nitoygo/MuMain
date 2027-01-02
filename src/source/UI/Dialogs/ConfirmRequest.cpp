#include "stdafx.h"

#include "UI/Dialogs/ConfirmRequest.h"

#include "UI/Core/WindowCommon.h"
#include "UI/Core/WindowSystem.h"
#include "UI/Dialogs/CustomMessageBox.h"
#include "UI/Dialogs/GenericConfirmDialog.h"
#include "UI/Dialogs/MessageBox.h"

namespace UI::Dialogs
{
void ShowConfirm(ConfirmRequest request)
{
    mu::ui::window::GenericDialogConfig cfg;
    if (!request.acceptLabel.empty())
        cfg.primaryLabel = std::move(request.acceptLabel);
    cfg.showCancel = request.cancellable;
    cfg.lines.reserve(request.lines.size());
    for (ConfirmRequest::Line& line : request.lines)
        cfg.lines.push_back({ std::move(line.text), line.bold, line.color });
    if (request.duelCaption)
    {
        cfg.portrait2D = mu::ui::window::GenericDialogConfig::Portrait2D{ std::move(*request.duelCaption) };
        // The duel art and its lines don't fit the default panel.
        cfg.tallPanel = true;
    }
    cfg.onPrimary = std::move(request.onAccept);
    cfg.onCancel = std::move(request.onCancel);
    cfg.tag = std::move(request.tag);
    mu::ui::window::g_pGenericConfirmDialog->Show(std::move(cfg));
}

void ShowOk(std::wstring_view text)
{
    mu::ui::window::CreateOkMessageBox(std::wstring(text));
}

void ShowOkWithTitle(std::wstring_view title, std::wstring_view text)
{
    mu::ui::window::CreateOkMessageBoxWithTitle(std::wstring(title), std::wstring(text));
}

bool AnswerConfirm(std::string_view tag, bool accept)
{
    return mu::ui::window::g_pGenericConfirmDialog->Answer(tag, accept);
}

void ShowDevilSquareRanking()
{
    mu::ui::window::CreateMessageBox(MSGBOX_LAYOUT_CLASS(mu::ui::window::CDevilSquareRankMsgBoxLayout));
}

void ShowBloodCastleResult()
{
    mu::ui::window::CreateMessageBox(MSGBOX_LAYOUT_CLASS(mu::ui::window::CBloodCastleResultMsgBoxLayout));
}

void ShowChaosCastleResult()
{
    mu::ui::window::CreateMessageBox(MSGBOX_LAYOUT_CLASS(mu::ui::window::CChaosCastleResultMsgBoxLayout));
}

bool IsConfirmOpen()
{
    return mu::ui::window::g_pGenericConfirmDialog->IsVisible();
}

bool IsMessageBoxOpen()
{
    return !g_MessageBox->IsEmpty();
}

bool IsDuelRequestBlocked()
{
    return g_pNewUISystem->IsImpossibleDuelInterface();
}
}
