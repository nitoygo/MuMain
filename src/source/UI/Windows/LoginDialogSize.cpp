#include "stdafx.h"

#include "UI/Windows/LoginDialogSize.h"

#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>

#include <cmath>

namespace UI::Login
{
SIZE DialogSize(Rml::ElementDocument* document, float fallbackRatio)
{
    SIZE size{};
    size.cx = static_cast<decltype(size.cx)>(std::lround(OriginalDialogWidth * fallbackRatio));
    size.cy = static_cast<decltype(size.cy)>(std::lround(OriginalDialogHeight * fallbackRatio));

    Rml::Element* panel = document != nullptr ? document->GetElementById("panel") : nullptr;
    if (panel == nullptr)
        return size;

    // Called when the login windows are placed (scene entry, resize, theme reload), before the
    // frame's own layout pass has seen the change.
    document->UpdateDocument();
    const Rml::Vector2f laidOut = panel->GetBox().GetSize(Rml::BoxArea::Border);
    if (laidOut.x <= 0.f || laidOut.y <= 0.f)
        return size;

    size.cx = static_cast<decltype(size.cx)>(std::lround(laidOut.x));
    size.cy = static_cast<decltype(size.cy)>(std::lround(laidOut.y));
    return size;
}
} // namespace UI::Login
