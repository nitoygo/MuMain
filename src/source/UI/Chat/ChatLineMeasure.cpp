#include "stdafx.h"
#include "UI/Chat/ChatLineMeasure.h"

#include "Core/Utilities/StringUtils.h"

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/FontEngineInterface.h>

namespace UI::Chat
{
int DrawnLineWidth(Rml::Element& lines, const std::wstring& text, float fontPx, bool bold)
{
    const Rml::ComputedValues& values = lines.GetComputedValues();
    Rml::FontEngineInterface* fonts = Rml::GetFontEngineInterface();
    const Rml::FontFaceHandle face = fonts->GetFontFaceHandle(
        values.font_family(), values.font_style(), bold ? Rml::Style::FontWeight::Bold : Rml::Style::FontWeight::Normal,
        static_cast<int>(fontPx));
    if (face == 0)
        return 0;
    const Rml::TextShapingContext shaping{values.language(), values.direction(), values.font_kerning(),
                                          values.letter_spacing()};
    return fonts->GetStringWidth(face, StringUtils::WideToNarrow(text.c_str()), shaping);
}
} // namespace UI::Chat
