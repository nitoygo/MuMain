#pragma once

#include <string>

namespace Rml
{
class Element;
}

namespace UI::Chat
{
// The width in pixels `text` takes as a line of `lines`, the chat log's list, at `fontPx`: every theme draws the lines
// at the native text size (text_px), whatever font-size the list itself has. RmlUi's face size is whole pixels and
// its advances are hinted, so a long line comes out a few pixels wider than the native text measurement says.
// 0 when the list has no font yet.
int DrawnLineWidth(Rml::Element& lines, const std::wstring& text, float fontPx, bool bold);
} // namespace UI::Chat
