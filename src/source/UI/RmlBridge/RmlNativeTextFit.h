#pragma once

#include <string>

namespace Rml
{
class Context;
class Element;
} // namespace Rml

// Shrink-to-fit text for the legacy theme. The original client's RenderText() with a box width
// (a CNewUIButton's label, a menu box's centred line, the NPC shop's caption) draws a text wider
// than its box smaller, until the smallest font size (UI::Scaling::FitTextPixelSizeToWidth()'s
// rule, FontScaleForBounds() in the native renderer); RmlUi has no such property.
//
// An element opts in with `class="text-fit"` or `class="grow-fit"` (any theme) or `class="native-fit"`
// (only themes declaring NativeTextSize). Its content box is the text box, its text is one line, and its
// font-size is inherited from its parent; this pass owns its own font-size and sets it in `em`.
// The opt-ins fit by font size, so glyphs are never geometrically stretched. `text-fit` can shrink
// to 1px; `native-fit` keeps the original minimum font size; `grow-fit` keeps the text's size at
// 100 % text size ([UI] TextScalePercent), so it changes nothing at 100 % and below and above it
// lets a label grow only while it fits its box.
namespace UI::RmlBridge
{
// Fits every opted-in element of the context's visible documents to its box. Call after the
// context's Update() (layout done); an element is measured again only when its text, box width,
// inherited font size changes (also typography for text-fit). A changed document is laid out again before drawing.
// text-fit and grow-fit elements are followed from their creation, so the pass does not walk every
// document: the class must be set in markup or before the element's first frame. native-fit walks the documents
// of themes declaring NativeTextSize.
void FitNativeTextToBoxes(Rml::Context* context);

// The font-size factor (em of `line`) that keeps a wrapping line of text on the rows it takes at 100 %
// text size ([UI] TextScalePercent) at a larger one, so what is laid out below it at fixed places stays
// clear: a text that fits `boxWidth` at 100 % shrinks to fit it again, no smaller than its 100 % size,
// and a longer one, which wraps there too, returns to its 100 % size (UI::Scaling::FitTextPixelSizeToWidth()).
// `line` is the element whose font the text is drawn in; `boxWidth` is in the window's layout units,
// and `probeUnitsPerLayoutUnit` converts `line`'s measurement to them (a counter-scaled text layer
// measures in physical pixels). `unenlargedRatio` is UI::Scaling::UnenlargedTextPixelSize() against
// UI::Scaling::NativeTextPixelSize(), 1 at or below 100 %. Returns 1 to leave the text as it is.
float RowKeepingFontScale(Rml::Element* line, const std::string& text, float boxWidth, float probeUnitsPerLayoutUnit,
                          float unenlargedRatio);
} // namespace UI::RmlBridge
