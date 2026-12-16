// The size of the login dialog, which CLoginWin centres and hit-tests.
#pragma once

namespace Rml
{
class ElementDocument;
}

namespace UI::Login
{
// The original's login box, in original pixels. Legacy's #panel is this box; a theme whose
// #panel has no area of its own (classic places its box itself) keeps it.
inline constexpr int OriginalDialogWidth = 329;
inline constexpr int OriginalDialogHeight = 245;

// The login dialog's size in window pixels: the laid-out border box of #panel in `document`,
// or the original's box at `fallbackRatio` while there is no document or #panel has no area.
// Lays the document out first, so a resize or theme reload not yet drawn is already counted.
SIZE DialogSize(Rml::ElementDocument* document, float fallbackRatio);
} // namespace UI::Login
