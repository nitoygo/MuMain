#include "stdafx.h"
#include <doctest.h>
#include "RmlLayoutFixture.h"
#include "Data/GameConfig/GameConfig.h"
#include "Data/GameConfig/GameConfigConstants.h"
#include "UI/RmlBridge/RmlElementBox.h"
#include "UI/RmlBridge/RmlNativeTextFit.h"

#include <RmlUi/Core.h>
#include <RmlUi/Core/ElementText.h>
#include <RmlUi/Core/FontEngineInterface.h>
#include <RmlUi/Core/TextShapingContext.h>

#include <cmath>
#include <string>

// The largest text size the options offer must keep fixed-width labels, the character balloons and the
// chat input readable in every theme: a label fits its box, a balloon holds its lines, a field centres
// its typed line.
namespace
{
constexpr const char* Themes[] = {"legacy", "modern", "classic"};

// Puts the text size setting back when a test ends, also when a REQUIRE stops it.
class TextScaleRestore
{
public:
    TextScaleRestore() : m_Percent(GameConfig::GetInstance().GetTextScalePercent()) {}
    ~TextScaleRestore() { GameConfig::GetInstance().SetTextScalePercent(m_Percent); }
    TextScaleRestore(const TextScaleRestore&) = delete;
    TextScaleRestore& operator=(const TextScaleRestore&) = delete;

private:
    int m_Percent;
};

// A Full HD window at the given text size; the UI scale stays at its default.
void Configure(UI::Tests::RmlLayoutFixture& fixture, int textPercent)
{
    GameConfig::GetInstance().SetTextScalePercent(textPercent);
    fixture.Configure({1920, 1080}, 100);
}

// The drawn width of an element's single text child at its computed font.
float TextWidth(Rml::Element& element)
{
    const auto& values = element.GetComputedValues();
    REQUIRE(values.font_face_handle() != 0);
    const auto* text = rmlui_dynamic_cast<Rml::ElementText*>(element.GetFirstChild());
    REQUIRE(text != nullptr);
    const Rml::TextShapingContext shaping{values.language(), values.direction(), values.font_kerning(),
                                          values.letter_spacing()};
    return static_cast<float>(
        Rml::GetFontEngineInterface()->GetStringWidth(values.font_face_handle(), text->GetText(), shaping));
}

// Gives each element matching `selector` under `root` its English label (the fixture drops the bindings), fits the
// context's text-fit labels, and checks every label's glyphs stay inside its own box.
void CheckLabelsFit(UI::Tests::RmlLayoutFixture& fixture, Rml::Element& root, const char* selector,
                    std::initializer_list<const char*> labels)
{
    Rml::ElementList elements;
    root.QuerySelectorAll(elements, selector);
    REQUIRE(elements.size() == labels.size());
    auto label = labels.begin();
    for (auto* element : elements)
        element->SetInnerRML(*label++);
    fixture.Refresh();
    UI::RmlBridge::FitNativeTextToBoxes(fixture.context);
    fixture.Refresh();
    for (auto* element : elements)
    {
        CAPTURE(element->GetInnerRML());
        // text-fit steps its size; a pixel of rounding in the glyph advances, as test_text_fit.cpp.
        constexpr float RoundingTolerance = 1.f;
        CHECK(TextWidth(*element) <= element->GetBox().GetSize(Rml::BoxArea::Content).x + RoundingTolerance);
    }
}
} // namespace

TEST_CASE("tab and button labels fit their boxes at the largest text size [ui][text-fit]")
{
    constexpr float PixelTolerance = 0.5f;
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    Configure(fixture, CfgDefaults::CfgMaxTextScalePercent);
    for (const char* theme : Themes)
    {
        CAPTURE(std::string(theme));
        auto* quest = fixture.Load(theme, "my_quest_info");
        CheckLabelsFit(fixture, *quest, ".tab-label", {"Quest", "Change Class", "Castle/Temple"});
        quest->Close();

        auto* friends = fixture.Load(theme, "friend_shell");
        CheckLabelsFit(fixture, *friends, "#tabs .btn-label", {"Friends List", "Letter Box", "Window List"});
        CheckLabelsFit(fixture, *friends, "#reject .reject-label", {"Refuse Chat"});
        // The reject toggle sits right of the last tab, not over it.
        Rml::ElementList tabs;
        friends->QuerySelectorAll(tabs, "#tabs .btn");
        REQUIRE_FALSE(tabs.empty());
        Rml::Vector2f tabOffset, tabSize, rejectOffset, rejectSize;
        REQUIRE(UI::RmlBridge::DrawnBox(*tabs.back(), Rml::BoxArea::Border, tabOffset, tabSize));
        REQUIRE(UI::RmlBridge::DrawnBox(*friends->GetElementById("reject"), Rml::BoxArea::Border, rejectOffset, rejectSize));
        CHECK(rejectOffset.x >= tabOffset.x + tabSize.x);
        Rml::Element* rejectLabel = friends->QuerySelector("#reject .reject-label");
        REQUIRE(rejectLabel != nullptr);
        Rml::Vector2f labelOffset, labelSize;
        REQUIRE(UI::RmlBridge::DrawnBox(*rejectLabel, Rml::BoxArea::Border, labelOffset, labelSize));
        CHECK(labelOffset.x + labelSize.x <= rejectOffset.x + rejectSize.x + PixelTolerance);
        // The friend list's page; the fixture drops the data-if that shows one page at a time.
        Rml::Element* friendPage = friends->QuerySelector(".page");
        REQUIRE(friendPage != nullptr);
        CheckLabelsFit(fixture, *friendPage, ".actions .btn-label",
                       {"Add Friend", "Delete Friend", "Chat", "Write"});
        friends->Close();
        fixture.Refresh();
    }
}

TEST_CASE("a fitted label keeps its box, so it can grow back [ui][text-fit]")
{
    // .text-fit measures a label against its own box. A box that shrinks with its fitted text stays
    // that small, so a label fitted at the largest size would never grow back at a smaller one.
    constexpr float PixelTolerance = 0.5f;
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    Configure(fixture, CfgDefaults::CfgMaxTextScalePercent);
    for (const char* theme : Themes)
    {
        CAPTURE(std::string(theme));
        auto* friends = fixture.Load(theme, "friend_shell");
        Rml::Element* label = friends->QuerySelector("#reject .reject-label");
        REQUIRE(label != nullptr);
        // Wider than the toggle, so the pass shrinks it.
        label->SetInnerRML("Refuse Chat From Everyone");
        fixture.Refresh();
        const float boxBefore = label->GetBox().GetSize(Rml::BoxArea::Content).x;
        UI::RmlBridge::FitNativeTextToBoxes(fixture.context);
        fixture.Refresh();
        REQUIRE(label->GetLocalProperty(Rml::PropertyId::FontSize) != nullptr);
        CHECK(std::abs(label->GetBox().GetSize(Rml::BoxArea::Content).x - boxBefore) <= PixelTolerance);
        friends->Close();
        fixture.Refresh();
    }
}

TEST_CASE("the warp list's first column fits its header inside the window [ui][text-fit]")
{
    // Classic shows no such column.
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    Configure(fixture, CfgDefaults::CfgMaxTextScalePercent);
    for (const char* theme : {"legacy", "modern"})
    {
        CAPTURE(std::string(theme));
        auto* warp = fixture.Load(theme, "move_command");
        CheckLabelsFit(fixture, *warp, "#head .col-strife", {"Battle Zone"});
        Rml::Element* column = warp->QuerySelector("#head .col-strife");
        Rml::Element* panel = warp->GetElementById("panel");
        REQUIRE(column != nullptr);
        REQUIRE(panel != nullptr);
        // As drawn, after the column's transform: a column centred on its point ran out of the window.
        Rml::Vector2f columnOffset, columnSize, panelOffset, panelSize;
        REQUIRE(UI::RmlBridge::DrawnBox(*column, Rml::BoxArea::Border, columnOffset, columnSize));
        REQUIRE(UI::RmlBridge::DrawnBox(*panel, Rml::BoxArea::Border, panelOffset, panelSize));
        CHECK(columnOffset.x >= panelOffset.x);
        warp->Close();
        fixture.Refresh();
    }
}

TEST_CASE("character balloons grow with their text and keep their anchor [ui][scaling]")
{
    // C++ places the original 118x54 box by its top-left corner; the balloon's bottom centre is the
    // point over the character's head. A balloon that keeps its size while its text grows lets the
    // class line ("Blade Master 400") run off its backing.
    constexpr float AnchorX = 59.f;
    constexpr float AnchorY = 54.f;
    constexpr float PixelTolerance = 0.5f;
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    for (const char* theme : Themes)
    {
        CAPTURE(std::string(theme));
        float widthPerText[2] = {};
        const int percents[2] = {CfgDefaults::CfgDefaultTextScalePercent, CfgDefaults::CfgMaxTextScalePercent};
        for (int i = 0; i < 2; ++i)
        {
            CAPTURE(percents[i]);
            Configure(fixture, percents[i]);
            auto* document = fixture.Load(theme, "char_info_balloon");
            Rml::Element* balloon = document->QuerySelector(".balloon");
            REQUIRE(balloon != nullptr);
            balloon->SetProperty("left", "0px");
            balloon->SetProperty("top", "0px");
            fixture.Refresh();
            Rml::Element* klass = balloon->QuerySelector(".balloon-class");
            REQUIRE(klass != nullptr);

            const Rml::Vector2f origin = document->GetAbsoluteOffset(Rml::BoxArea::Content);
            const Rml::Vector2f offset = balloon->GetAbsoluteOffset(Rml::BoxArea::Border) - origin;
            const Rml::Vector2f size = balloon->GetBox().GetSize(Rml::BoxArea::Border);
            CHECK(std::abs(offset.x + size.x / 2.f - AnchorX) <= PixelTolerance);
            CHECK(std::abs(offset.y + size.y - AnchorY) <= PixelTolerance);
            widthPerText[i] = size.x / klass->GetComputedValues().font_size();
            document->Close();
            fixture.Refresh();
        }
        CHECK(widthPerText[1] == doctest::Approx(widthPerText[0]).epsilon(0.01));
    }
}

TEST_CASE("the chat input centres its typed line at every text size [ui][chat]")
{
    // A line as tall as the field puts the text's half-leading above and below it; a shorter line under
    // a top padding sat at the field's top and ran out of its bottom at a larger text size.
    constexpr float PixelTolerance = 0.5f;
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    for (const char* theme : Themes)
    for (int percent : {CfgDefaults::CfgDefaultTextScalePercent, CfgDefaults::CfgMaxTextScalePercent})
    {
        CAPTURE(std::string(theme));
        CAPTURE(percent);
        Configure(fixture, percent);
        auto* document = fixture.Load(theme, "chat_input");
        for (const char* id : {"chat_field", "whisper_field"})
        {
            CAPTURE(std::string(id));
            Rml::Element* field = document->GetElementById(id);
            REQUIRE(field != nullptr);
            const Rml::Box& box = field->GetBox();
            CHECK(box.GetEdge(Rml::BoxArea::Padding, Rml::BoxEdge::Top) ==
                  doctest::Approx(box.GetEdge(Rml::BoxArea::Padding, Rml::BoxEdge::Bottom)));
            CHECK(std::abs(field->GetLineHeight() - box.GetSize(Rml::BoxArea::Content).y) <= PixelTolerance);
        }
        document->Close();
        fixture.Refresh();
    }
}
