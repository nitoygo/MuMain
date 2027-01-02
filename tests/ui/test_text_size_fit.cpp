#include "stdafx.h"
#include <doctest.h>
#include "RmlLayoutFixture.h"
#include "Data/GameConfig/GameConfig.h"
#include "Data/GameConfig/GameConfigConstants.h"
#include "UI/RmlBridge/RmlElementBox.h"
#include "UI/RmlBridge/RmlNativeText.h"
#include "UI/RmlBridge/RmlNativeTextFit.h"
#include "UI/RmlBridge/RmlPanelGeometry.h"
#include "UI/RmlBridge/RmlTheme.h"
#include "Core/Scaling/UITransform.h"

#include <RmlUi/Core.h>
#include <RmlUi/Core/ElementText.h>
#include <RmlUi/Core/FontEngineInterface.h>
#include <RmlUi/Core/TextShapingContext.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iterator>
#include <string>
#include <utility>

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
// An in-game window placed as its slot places it in a Full HD window; returns the panel's scale.
float PlaceInGameWindow(Rml::ElementDocument& document)
{
    const float scale = UI::Scaling::DockRightTransform(1920, 1080).scaleX;
    UI::RmlBridge::SlotPlacement placement;
    placement.Set(0.f, 0.f, scale);
    placement.Apply(&document, "panel");
    return scale;
}

// The drawn border box of the element with `id`, which must exist.
void DrawnById(Rml::ElementDocument& document, const char* id, Rml::Vector2f& offset, Rml::Vector2f& size)
{
    Rml::Element* element = document.GetElementById(id);
    REQUIRE(element != nullptr);
    REQUIRE(UI::RmlBridge::DrawnBox(*element, Rml::BoxArea::Border, offset, size));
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

TEST_CASE("a modern menu button keeps its label on one line inside it at the largest text size [ui][text-fit]")
{
    // The seed researcher's menu: "Seed sphere application" wrapped onto a second line over the next button.
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    Configure(fixture, CfgDefaults::CfgMaxTextScalePercent);
    auto* menu = fixture.Load("modern", "generic_menu_dialog");
    REQUIRE(menu != nullptr);
    CheckLabelsFit(fixture, *menu, ".gmd-btn-fit", {"Seed sphere application"});
    Rml::Element* label = menu->QuerySelector(".gmd-btn-fit");
    REQUIRE(label != nullptr);
    Rml::Element* button = label->GetParentNode()->GetParentNode();
    REQUIRE(button != nullptr);
    REQUIRE(button->IsClassSet("gmd-btn"));
    // One line: the label's box ends inside the button's.
    constexpr float PixelTolerance = 0.5f;
    Rml::Vector2f labelOffset, labelSize, buttonOffset, buttonSize;
    REQUIRE(UI::RmlBridge::DrawnBox(*label, Rml::BoxArea::Border, labelOffset, labelSize));
    REQUIRE(UI::RmlBridge::DrawnBox(*button, Rml::BoxArea::Border, buttonOffset, buttonSize));
    CHECK(labelOffset.y >= buttonOffset.y - PixelTolerance);
    CHECK(labelOffset.y + labelSize.y <= buttonOffset.y + buttonSize.y + PixelTolerance);
    CHECK(labelOffset.x >= buttonOffset.x - PixelTolerance);
    CHECK(labelOffset.x + labelSize.x <= buttonOffset.x + buttonSize.x + PixelTolerance);
    menu->Close();
    fixture.Refresh();
}

TEST_CASE("the modern quest window's tab labels are drawn in one size [ui][text-fit]")
{
    // A tab too narrow for its label has it drawn smaller than the others.
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    for (const int textPercent : {100, CfgDefaults::CfgMaxTextScalePercent})
    {
        CAPTURE(textPercent);
        Configure(fixture, textPercent);
        auto* window = fixture.Load("modern", "my_quest_info");
        REQUIRE(window != nullptr);
        CheckLabelsFit(fixture, *window, ".tab-label", {"Quest", "Change Class", "Castle/Temple"});
        Rml::ElementList labels;
        window->QuerySelectorAll(labels, ".tab-label");
        for (Rml::Element* label : labels)
        {
            CAPTURE(label->GetInnerRML());
            CHECK(label->GetComputedValues().font_size() ==
                  doctest::Approx(label->GetParentNode()->GetComputedValues().font_size()));
        }
        window->Close();
        fixture.Refresh();
    }
}

TEST_CASE("the modern party window's hint keeps each line on one row, all in one size [ui][text-fit]")
{
    // A line wider than the box wraps in the middle of its sentence, or is drawn smaller than the others.
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    Configure(fixture, CfgDefaults::CfgMaxTextScalePercent);
    auto* window = fixture.Load("modern", "party_info");
    REQUIRE(window != nullptr);
    Rml::Element* hint = window->QuerySelector(".party-empty-msg");
    REQUIRE(hint != nullptr);
    Rml::Element* line = hint->GetFirstChild();
    REQUIRE(line != nullptr);
    REQUIRE(line->IsClassSet("text-fit"));
    hint->AppendChild(hint->GetOwnerDocument()->CreateElement("span"))->SetClass("text-fit", true);
    // The longest and the shortest English line.
    CheckLabelsFit(fixture, *hint, "span", {"Type /party with the mouse cursor on", "a party with them."});
    for (int i = 0; i < hint->GetNumChildren(); ++i)
    {
        Rml::Element& row = *hint->GetChild(i);
        CHECK(row.GetBox().GetSize(Rml::BoxArea::Content).y == doctest::Approx(row.GetLineHeight()));
        CHECK(row.GetComputedValues().font_size() == doctest::Approx(hint->GetComputedValues().font_size()));
    }
    window->Close();
    fixture.Refresh();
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

TEST_CASE("a modern window title stays one line on its rail at the largest text size [ui][text-fit]")
{
    // The chaos mix's method menu: a title as wide as its text wrapped onto the menu's first lines.
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    Configure(fixture, CfgDefaults::CfgMaxTextScalePercent);
    auto* menu = fixture.Load("modern", "generic_menu_dialog");
    REQUIRE(menu != nullptr);
    CheckLabelsFit(fixture, *menu, ".window-shell-title", {"Select method of combination"});
    menu->Close();
    fixture.Refresh();
}

TEST_CASE("legacy trade, shop and inventory header lines stay inside their frames [ui][text-fit]")
{
    // At the largest text size the partner's level ran past the trade frame's right border, the shop's
    // tax line onto its side borders and the inventory's set/socket labels past its right edge.
    constexpr float PixelTolerance = 1.f;
    constexpr float FrameBorder = 8.f;
    constexpr float PanelWidth = 190.f;
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    Configure(fixture, CfgDefaults::CfgMaxTextScalePercent);
    const std::string textPx =
        std::to_string(UI::Scaling::NativeTextPixelSize(UI::Scaling::FontRole::Normal, 1920, 1080)) + "px";
    Rml::Vector2f panelOffset, panelSize, offset, size;

    auto* trade = fixture.Load("legacy", "trade");
    REQUIRE(trade != nullptr);
    const float scale = PlaceInGameWindow(*trade);
    trade->GetElementById("your_level_text")->SetProperty("font-size", textPx);
    CheckLabelsFit(fixture, *trade, "#your_level_text .text-fit", {"Lv.About 300"});
    DrawnById(*trade, "panel", panelOffset, panelSize);
    Rml::Element* level = trade->QuerySelector("#your_level_text .text-fit");
    REQUIRE(level != nullptr);
    REQUIRE(UI::RmlBridge::DrawnBox(*level, Rml::BoxArea::Border, offset, size));
    CHECK(offset.x + size.x <= panelOffset.x + (PanelWidth - FrameBorder) * scale + PixelTolerance);
    trade->Close();
    fixture.Refresh();

    auto* shop = fixture.Load("legacy", "npc_shop");
    REQUIRE(shop != nullptr);
    const float shopScale = PlaceInGameWindow(*shop);
    shop->GetElementById("tax_rate")->SetProperty("font-size", textPx);
    CheckLabelsFit(fixture, *shop, "#tax_rate .text-fit", {"Tax rate: 0% (changed in real-time)"});
    DrawnById(*shop, "panel", panelOffset, panelSize);
    DrawnById(*shop, "tax_rate", offset, size);
    // The shop frame's side art is wider than the trade frame's border.
    constexpr float ShopFrameArt = 12.f;
    CHECK(offset.x >= panelOffset.x + ShopFrameArt * shopScale - PixelTolerance);
    CHECK(offset.x + size.x <= panelOffset.x + (PanelWidth - ShopFrameArt) * shopScale + PixelTolerance);
    shop->Close();
    fixture.Refresh();

    auto* inventory = fixture.Load("legacy", "my_inventory");
    REQUIRE(inventory != nullptr);
    const float inventoryScale = PlaceInGameWindow(*inventory);
    Rml::Element* labels = inventory->QuerySelector(".option-labels");
    REQUIRE(labels != nullptr);
    labels->SetProperty("font-size", textPx);
    Rml::ElementList spans;
    labels->QuerySelectorAll(spans, ".option-label");
    REQUIRE(spans.size() == 2);
    spans[0]->SetInnerRML("[Set option]");
    spans[1]->SetInnerRML("[Socket option]");
    fixture.Refresh();
    DrawnById(*inventory, "panel", panelOffset, panelSize);
    // The pair is centred on the window: a line wider than a narrower box started at that box's left
    // and ran right, toward and past the window's edge.
    REQUIRE(UI::RmlBridge::DrawnBox(*spans.front(), Rml::BoxArea::Border, offset, size));
    const float pairLeft = offset.x;
    REQUIRE(UI::RmlBridge::DrawnBox(*spans.back(), Rml::BoxArea::Border, offset, size));
    const float pairRight = offset.x + size.x;
    CHECK(pairLeft >= panelOffset.x - PixelTolerance);
    CHECK(pairRight <= panelOffset.x + panelSize.x + PixelTolerance);
    CHECK(std::abs((pairLeft + pairRight) / 2.f - (panelOffset.x + panelSize.x / 2.f)) <= FrameBorder * inventoryScale);
    inventory->Close();
    fixture.Refresh();
}

TEST_CASE("the modern trade notice keeps its lines apart and the partner line fits [ui][text-fit]")
{
    // The lines sat at fixed tops 7 units apart; a larger text size ran them over each other.
    constexpr float PixelTolerance = 1.f;
    constexpr float BandTop = 172.f;    // the partner's wallet ends here
    constexpr float BandBottom = 220.f; // the divider between the two halves
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    for (int percent : {CfgDefaults::CfgDefaultTextScalePercent, CfgDefaults::CfgMaxTextScalePercent})
    {
        CAPTURE(percent);
        Configure(fixture, percent);
        auto* trade = fixture.Load("modern", "trade");
        REQUIRE(trade != nullptr);
        const float scale = PlaceInGameWindow(*trade);
        const std::pair<const char*, const char*> texts[] = {{"warning_label", "Warning"},
                                                              {"notice_line1", "Notice! Please check out"},
                                                              {"notice_line2", "the level of the player"},
                                                              {"notice_line3", "and the items before trading."}};
        for (const auto& [id, text] : texts)
            trade->GetElementById(id)->SetInnerRML(text);
        fixture.Refresh();
        // The partner's level ran past the frame's right edge; a ten-letter name can reach the level.
        CheckLabelsFit(fixture, *trade, "#your_level_text .text-fit", {"Lv.About 300"});
        CheckLabelsFit(fixture, *trade, "#your_id_text .text-fit", {"MMMMMMMMMM"});

        Rml::Vector2f panelOffset, panelSize, confirmOffset, confirmSize, offset, size;
        DrawnById(*trade, "panel", panelOffset, panelSize);
        DrawnById(*trade, "your_confirm", confirmOffset, confirmSize);
        float previousBottom = panelOffset.y + BandTop * scale;
        for (const char* id : {"notice_line1", "notice_line2", "notice_line3"})
        {
            CAPTURE(std::string(id));
            DrawnById(*trade, id, offset, size);
            CHECK(offset.y >= previousBottom - PixelTolerance);
            // The text's own end: lines 2 and 3 are blocks as wide as the band, whatever their text.
            Rml::Element* line = trade->GetElementById(id);
            CHECK(offset.x + TextWidth(*line) * scale <= confirmOffset.x + PixelTolerance);
            previousBottom = offset.y + size.y;
        }
        CHECK(previousBottom <= panelOffset.y + BandBottom * scale + PixelTolerance);
        trade->Close();
        fixture.Refresh();
    }
}

TEST_CASE("classic's trade level stays inside its frame at the largest text size [ui][text-fit]")
{
    // Classic's level sat at x 140 with no box, so a larger text size ran it past the frame's right edge.
    constexpr float PixelTolerance = 1.f;
    constexpr float FrameRight = 184.f;
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    Configure(fixture, CfgDefaults::CfgMaxTextScalePercent);
    auto* trade = fixture.Load("classic", "trade");
    REQUIRE(trade != nullptr);
    const float scale = PlaceInGameWindow(*trade);
    trade->GetElementById("your_level_text")
        ->SetProperty("font-size",
                      std::to_string(UI::Scaling::NativeTextPixelSize(UI::Scaling::FontRole::Normal, 1920, 1080)) +
                          "px");
    CheckLabelsFit(fixture, *trade, "#your_level_text .text-fit", {"Lv.About 300"});
    Rml::Vector2f panelOffset, panelSize, offset, size;
    DrawnById(*trade, "panel", panelOffset, panelSize);
    Rml::Element* level = trade->QuerySelector("#your_level_text .text-fit");
    REQUIRE(level != nullptr);
    REQUIRE(UI::RmlBridge::DrawnBox(*level, Rml::BoxArea::Border, offset, size));
    CHECK(offset.x + size.x <= panelOffset.x + FrameRight * scale + PixelTolerance);
    trade->Close();
    fixture.Refresh();
}

TEST_CASE("classic's two coordinates stay apart at the largest text size [ui][text-fit]")
{
    // Two three-digit numbers in boxes centred 23 units apart ran together into one ("169119").
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    Configure(fixture, CfgDefaults::CfgMaxTextScalePercent);
    auto* frame = fixture.Load("classic", "main_frame");
    REQUIRE(frame != nullptr);
    Rml::Element* coords = frame->GetElementById("coords");
    REQUIRE(coords != nullptr);
    CheckLabelsFit(fixture, *coords, ".coord", {"169", "119"});
    Rml::Element* x = frame->GetElementById("coord_x");
    Rml::Element* y = frame->GetElementById("coord_y");
    REQUIRE(x != nullptr);
    REQUIRE(y != nullptr);
    // The glyphs, centred in their boxes, keep a visible gap: boxes that only do not overlap still let
    // two numbers that fill them touch.
    const float boxWidth = x->GetBox().GetSize(Rml::BoxArea::Content).x;
    const float xTextRight = x->GetAbsoluteOffset(Rml::BoxArea::Content).x + (boxWidth + TextWidth(*x)) / 2.f;
    const float yTextLeft = y->GetAbsoluteOffset(Rml::BoxArea::Content).x + (boxWidth - TextWidth(*y)) / 2.f;
    CHECK(yTextLeft - xTextRight >= boxWidth / 10.f);
    frame->Close();
    fixture.Refresh();
}

namespace
{
// The personal shops' notice rows in English, in markup order. A test fixture drops the bindings.
constexpr const char* ShopNotice[] = {"Warning!",
                                      "Selling price when opening the store",
                                      "Please verify.",
                                      "Already in the personal store",
                                      "Cancel purchased item",
                                      "Can't be returned.",
                                      "All item trading",
                                      "can only be done using zen."};

// A shop title as long as the owner's field takes.
constexpr const char* LongShopTitle = "Jewel of Bless and Soul - cheap here";

void FillShopNotice(Rml::Element& notice)
{
    Rml::ElementList lines;
    notice.QuerySelectorAll(lines, ".notice-line");
    REQUIRE(lines.size() == std::size(ShopNotice));
    for (size_t i = 0; i < lines.size(); ++i)
        lines[i]->SetInnerRML(ShopNotice[i]);
}
} // namespace

TEST_CASE("the modern personal shops show their whole notice at every text size [ui][text-fit]")
{
    // The notice sat in a fixed 170-unit pane: from 115 % its rows scrolled and the last one was cut.
    // The default text size keeps the notice where it was.
    constexpr float PixelTolerance = 1.f;
    constexpr float GridBottom = 172.f; // the item grid's frame ends here (modern/item_grid.rcss)
    constexpr float NoticeTop = 214.f;  // the notice's top at the default text size
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    for (const char* window : {"my_shop", "purchase_shop"})
    for (int percent : {75, 85, CfgDefaults::CfgDefaultTextScalePercent, 115, CfgDefaults::CfgMaxTextScalePercent})
    {
        CAPTURE(std::string(window));
        CAPTURE(percent);
        Configure(fixture, percent);
        auto* shop = fixture.Load("modern", window);
        REQUIRE(shop != nullptr);
        const float scale = PlaceInGameWindow(*shop);
        Rml::Element* notice = shop->GetElementById("shop_notice");
        REQUIRE(notice != nullptr);
        FillShopNotice(*notice);
        // The owner's window shows "Still opening" above the notice while the shop is open. Wider than any
        // shipped translation (Ukrainian's is the widest), it must stay one line in its row.
        Rml::Element* opening = shop->QuerySelector("#still_opening_line .notice-line");
        if (opening != nullptr)
            opening->SetInnerRML("Still opening, still opening, still opening");
        fixture.Refresh();
        if (opening != nullptr)
        {
            UI::RmlBridge::FitNativeTextToBoxes(fixture.context);
            fixture.Refresh();
            constexpr float RoundingTolerance = 1.f;
            CHECK(TextWidth(*opening) <= opening->GetBox().GetSize(Rml::BoxArea::Content).x + RoundingTolerance);
            CHECK(opening->GetBox().GetSize(Rml::BoxArea::Content).y <= opening->GetLineHeight() + PixelTolerance);
        }

        CHECK(notice->GetScrollHeight() <= notice->GetClientHeight() + PixelTolerance);
        Rml::Vector2f panelOffset, panelSize, noticeOffset, noticeSize, exitOffset, exitSize;
        DrawnById(*shop, "panel", panelOffset, panelSize);
        DrawnById(*shop, "shop_notice", noticeOffset, noticeSize);
        DrawnById(*shop, "btn_exit", exitOffset, exitSize);
        CHECK(noticeOffset.y + noticeSize.y <= exitOffset.y + PixelTolerance);
        float topLimit = panelOffset.y + GridBottom * scale;
        if (shop->GetElementById("still_opening_line") != nullptr)
        {
            Rml::Vector2f openingOffset, openingSize;
            DrawnById(*shop, "still_opening_line", openingOffset, openingSize);
            CHECK(openingOffset.y >= topLimit - PixelTolerance);
            topLimit = openingOffset.y + openingSize.y;
        }
        CHECK(noticeOffset.y >= topLimit - PixelTolerance);
        if (percent == CfgDefaults::CfgDefaultTextScalePercent)
            CHECK(std::abs(noticeOffset.y - (panelOffset.y + NoticeTop * scale)) <= PixelTolerance);
        shop->Close();
        fixture.Refresh();
    }
}

TEST_CASE("the modern mix window keeps its text off the item grid and whole at every text size [ui][text-fit]")
{
    // The recipe lines were 12px in a window scaled as a whole, twice the game's text at 1080p, and ran
    // from the tax rate down over the item grid: the chaos goblin's tax rate ran onto the recipe, and from
    // 130 % the cherry blossom recipe outgrew its box, whose unsized scrollbar then took the box's width
    // and left one word per line. The text now goes in the game's text size under the grid, in the
    // window's height down to the Mix button (to the socket list in the socket mixes). Where the game's
    // text is too large for that height (a small window at a high display scale, the larger text sizes),
    // the block scrolls: its last line can be scrolled into view, and the lines wrap beside the bar.
    struct Screen
    {
        int width;
        int height;
        int uiPercent;
        float contentScale;
    };
    constexpr float PixelTolerance = 1.f;
    constexpr float FlowWidth = 160.f; // the text's reference width (--flow-w)
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    // Full HD, its UI scale at 150 %, 4K, laptops at 125 % and 150 % display scale, and 1024x768 at
    // 200 % display scale (where the size is capped by the panel's own scale).
    for (const Screen screen : {Screen{1920, 1080, 100, 1.f}, Screen{1920, 1080, 150, 1.f},
                                Screen{3840, 2160, 100, 1.f}, Screen{1280, 720, 100, 1.f},
                                Screen{1366, 768, 100, 1.25f}, Screen{1920, 1080, 100, 1.5f},
                                Screen{2560, 1440, 100, 1.5f}, Screen{1024, 768, 100, 2.f}})
    for (bool socketList : {false, true})
    for (int percent : {75, 85, CfgDefaults::CfgDefaultTextScalePercent, 115, CfgDefaults::CfgMaxTextScalePercent})
    {
        CAPTURE(screen.width);
        CAPTURE(screen.uiPercent);
        CAPTURE(screen.contentScale);
        CAPTURE(socketList);
        CAPTURE(percent);
        GameConfig::GetInstance().SetTextScalePercent(percent);
        fixture.Configure({screen.width, screen.height}, screen.uiPercent, screen.contentScale);
        auto* mix = fixture.Load("modern", "mix_inventory");
        REQUIRE(mix != nullptr);
        const float scale = UI::Scaling::DockRightTransform(screen.width, screen.height).scaleX;
        UI::RmlBridge::SlotPlacement placement;
        placement.Set(0.f, 0.f, scale);
        placement.Apply(mix, "panel");
        const float textPx =
            UI::Scaling::NativeTextPixelSize(UI::Scaling::FontRole::Normal, screen.width, screen.height);
        Rml::Element* panel = mix->GetElementById("panel");
        REQUIRE(panel != nullptr);
        panel->SetProperty("--text-px", std::to_string(textPx) + "px");
        // The tax rate's fitted line, or the whole row where the theme does not fit it.
        Rml::Element* tax = mix->QuerySelector(".mix-tax-rate .text-fit");
        if (tax == nullptr)
            tax = mix->QuerySelector(".mix-tax-rate");
        Rml::Element* content = mix->QuerySelector(".mix-content");
        REQUIRE(tax != nullptr);
        REQUIRE(content != nullptr);
        // Longer than any shipped language's tax line.
        tax->SetInnerRML("Stawka podatku: 15% (zmiana w czasie rzeczywistym, poza zamkiem)");
        if (socketList)
        {
            // The seed sphere application: its prediction wraps to the most rows of any mix, then the
            // sources and the prompt above the socket list.
            content->SetClass("socket-list", true);
            content->SetInnerRML("<div class='mix-line'>Seed Sphere application</div>"
                                 "<div class='mix-line'>Combining Success rate: 100%</div>"
                                 "<div class='mix-line'>Required zen: 1,000,000(1,000,000)</div>"
                                 "<div class='mix-line'>Combination prediction: Seed Sphere (Fire) "
                                 "applied to an item with an empty socket: Attack/Wizardry increase "
                                 "per level</div>"
                                 "<div class='mix-line'>Item with an empty socket</div>"
                                 "<div class='mix-line'>Seed Sphere x1</div>"
                                 "<div class='mix-line'>Select the socket to apply it to.</div>");
        }
        else
        {
            // The chaos goblin's recipe with both name rows, and the cherry blossom's lists and
            // description: the most lines of the plain mixes.
            content->SetInnerRML("<div class='mix-line'>Improper items for combination</div>"
                                 "<div class='mix-line'>Chaos Weapon, Chaos Dragon Axe</div>"
                                 "<div class='mix-line'>Combining Success rate: 0%</div>"
                                 "<div class='mix-line'>Required zen: 0(0)</div>"
                                 "<div class='mix-line'>Assembly prediction: Cherry Blossoms branches "
                                 "assembly</div>"
                                 "<div class='mix-line'>Golden Cherry Blossom Branch x255</div>"
                                 "<div class='mix-line'>!! Warning !!</div>"
                                 "<div class='mix-line'>255 Golden Cherry Blossom Branches</div>"
                                 "<div class='mix-line'>Only the same type of Cherry Blossoms branches can be "
                                 "uploaded.</div>"
                                 "<div class='mix-line'>More than 2 X 4 space in inventory is needed.</div>");
        }
        fixture.Refresh();
        UI::RmlBridge::FitNativeTextToBoxes(fixture.context);
        fixture.Refresh();

        Rml::Element* frame = mix->QuerySelector("#item_grid .item-grid-frame");
        REQUIRE(frame != nullptr);
        Rml::Vector2f frameOffset, frameSize, taxOffset, taxSize, contentOffset, contentSize;
        REQUIRE(UI::RmlBridge::DrawnBox(*frame, Rml::BoxArea::Border, frameOffset, frameSize));
        REQUIRE(UI::RmlBridge::DrawnBox(*tax, Rml::BoxArea::Border, taxOffset, taxSize));
        REQUIRE(UI::RmlBridge::DrawnBox(*content, Rml::BoxArea::Border, contentOffset, contentSize));
        // The tax rate above the grid's frame, the text below it and above the Mix button or the socket list.
        CHECK(taxOffset.y + taxSize.y <= frameOffset.y + PixelTolerance);
        CHECK(contentOffset.y >= frameOffset.y + frameSize.y - PixelTolerance);
        Rml::Vector2f belowOffset, belowSize;
        if (socketList)
        {
            Rml::Element* box = mix->QuerySelector(".socket-list-box");
            REQUIRE(box != nullptr);
            REQUIRE(UI::RmlBridge::DrawnBox(*box, Rml::BoxArea::Border, belowOffset, belowSize));
        }
        else
            DrawnById(*mix, "btn_mix", belowOffset, belowSize);
        CHECK(contentOffset.y + contentSize.y <= belowOffset.y + PixelTolerance);
        // The tax rate is fitted to its one line.
        constexpr float RoundingTolerance = 1.f;
        CHECK(TextWidth(*tax) <= tax->GetBox().GetSize(Rml::BoxArea::Content).x + RoundingTolerance);
        // The block either holds every line, each on the block's whole width, or scrolls: then the
        // lines wrap beside the bar (not one word per row), and the last one scrolls fully into view.
        const bool scrolls = content->GetScrollHeight() > content->GetClientHeight() + PixelTolerance;
        CAPTURE(scrolls);
        const float blockWidth = FlowWidth * scale;
        const float lineWidth = content->GetClientWidth();
        CHECK(lineWidth >= (scrolls ? blockWidth * 0.9f : blockWidth) - PixelTolerance);
        if (scrolls)
        {
            CHECK(content->GetComputedValues().pointer_events() != Rml::Style::PointerEvents::None);
            content->SetScrollTop(content->GetScrollHeight());
            fixture.Refresh();
            Rml::Element* last = content->GetLastChild();
            REQUIRE(last != nullptr);
            Rml::Vector2f lastOffset, lastSize;
            REQUIRE(UI::RmlBridge::DrawnBox(*last, Rml::BoxArea::Border, lastOffset, lastSize));
            CHECK(lastOffset.y + lastSize.y <= contentOffset.y + contentSize.y + PixelTolerance);
            CHECK(lastOffset.y >= contentOffset.y - PixelTolerance);
        }
        for (int i = 0; i < content->GetNumChildren(); ++i)
        {
            Rml::Element* line = content->GetChild(i);
            CAPTURE(line->GetInnerRML());
            // Each line takes the space beside any bar and is drawn unscaled, no larger than the game's
            // text size at the design's 12/11 of the body text.
            CHECK(line->GetBox().GetSize(Rml::BoxArea::Content).x >= lineWidth - PixelTolerance);
            CHECK(line->GetComputedValues().font_size() <= textPx * 12.f / 11.f + PixelTolerance);
        }
        mix->Close();
        fixture.Refresh();
    }
}

TEST_CASE("a personal shop's title stays one line on its strip at the largest text size [ui][text-fit]")
{
    // Modern wrapped a long title onto the item grid; legacy centred it over the whole window, across
    // the label at the strip's left end.
    constexpr float PixelTolerance = 1.f;
    struct StripArea
    {
        const char* theme;
        const char* strip; // the strip the title sits on
        float left;        // the strip's part the title may not cover at its left end, in window units
        float right;       // the same at its right end
    };
    // Modern's title stays inside the strip's 1px border; legacy's starts right of the label baked into the
    // sprite's left end (38 units, as my_shop's field) and ends 6 units short of its right end; classic's
    // stays on its strip.
    constexpr StripArea Strips[] = {{"modern", ".pshop-title-strip", 1.f, 1.f},
                                    {"legacy", ".shop-title-strip", 38.f, 6.f},
                                    {"classic", ".shop-title-strip", 0.f, 0.f}};
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    Configure(fixture, CfgDefaults::CfgMaxTextScalePercent);
    const std::string textPx =
        std::to_string(UI::Scaling::NativeTextPixelSize(UI::Scaling::FontRole::Normal, 1920, 1080)) + "px";
    for (const StripArea& strip : Strips)
    {
        CAPTURE(std::string(strip.theme));
        auto* shop = fixture.Load(strip.theme, "purchase_shop");
        REQUIRE(shop != nullptr);
        const float scale = PlaceInGameWindow(*shop);
        Rml::Element* owner = shop->GetElementById("shop_owner_text");
        REQUIRE(owner != nullptr);
        // Legacy and classic take the native text size from a binding the fixture drops.
        if (std::string(strip.theme) != "modern")
            owner->SetProperty("font-size", textPx);
        CheckLabelsFit(fixture, *shop, "#shop_owner_text .text-fit", {LongShopTitle});
        Rml::Element* title = shop->QuerySelector("#shop_owner_text .text-fit");
        REQUIRE(title != nullptr);
        Rml::Element* stripElement = shop->QuerySelector(strip.strip);
        REQUIRE(stripElement != nullptr);
        Rml::Vector2f stripOffset, stripSize, offset, size;
        REQUIRE(UI::RmlBridge::DrawnBox(*stripElement, Rml::BoxArea::Border, stripOffset, stripSize));
        REQUIRE(UI::RmlBridge::DrawnBox(*title, Rml::BoxArea::Border, offset, size));
        CHECK(offset.x >= stripOffset.x + strip.left * scale - PixelTolerance);
        CHECK(offset.x + size.x <= stripOffset.x + stripSize.x - strip.right * scale + PixelTolerance);
        // One line, in the title's own units (legacy and classic draw it counter-scaled).
        CHECK(title->GetBox().GetSize(Rml::BoxArea::Content).y <= title->GetLineHeight() + PixelTolerance);
        shop->Close();
        fixture.Refresh();
    }
}

TEST_CASE("classic's window menu centres its labels on their plates at every text size [ui][text-fit]")
{
    // A label at its plate's top sat high on the plate at a smaller text size and low at a larger one; a
    // label as tall as the plate, its line too, keeps the text on the plate's middle.
    constexpr float PixelTolerance = 0.5f;
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    for (int percent : {75, CfgDefaults::CfgDefaultTextScalePercent, CfgDefaults::CfgMaxTextScalePercent})
    {
        CAPTURE(percent);
        Configure(fixture, percent);
        auto* menu = fixture.Load("classic", "window_menu");
        REQUIRE(menu != nullptr);
        PlaceInGameWindow(*menu);
        Rml::Element* row = menu->QuerySelector(".menu-row");
        Rml::Element* label = menu->QuerySelector(".menu-label");
        REQUIRE(row != nullptr);
        REQUIRE(label != nullptr);
        label->SetInnerRML("Gens Info (B)");
        label->SetProperty("font-size",
                           std::to_string(UI::Scaling::NativeTextPixelSize(UI::Scaling::FontRole::Normal, 1920, 1080)) +
                               "px");
        fixture.Refresh();
        Rml::Vector2f rowOffset, rowSize, labelOffset, labelSize;
        REQUIRE(UI::RmlBridge::DrawnBox(*row, Rml::BoxArea::Border, rowOffset, rowSize));
        REQUIRE(UI::RmlBridge::DrawnBox(*label, Rml::BoxArea::Content, labelOffset, labelSize));
        CHECK(std::abs(labelOffset.y - rowOffset.y) <= PixelTolerance);
        CHECK(std::abs(labelSize.y - rowSize.y) <= PixelTolerance);
        CHECK(std::abs(label->GetLineHeight() - label->GetBox().GetSize(Rml::BoxArea::Content).y) <= PixelTolerance);
        menu->Close();
        fixture.Refresh();
    }
}

namespace
{
// Runs a test from the client's folder with `theme` active, as the game does, so the theme's settings
// (theme.ini, e.g. NativeTextSize) are found; puts the folder and the theme back afterwards.
class ClientFolderTheme
{
public:
    explicit ClientFolderTheme(const char* theme)
        : m_WorkingDirectory(std::filesystem::current_path()), m_Theme(UI::RmlBridge::GetActiveThemeName())
    {
        std::filesystem::current_path(MU_BIN_DIR);
        UI::RmlBridge::SetActiveThemeName(theme);
    }
    ~ClientFolderTheme()
    {
        UI::RmlBridge::SetActiveThemeName(m_Theme);
        std::filesystem::current_path(m_WorkingDirectory);
    }
    ClientFolderTheme(const ClientFolderTheme&) = delete;
    ClientFolderTheme& operator=(const ClientFolderTheme&) = delete;

private:
    std::filesystem::path m_WorkingDirectory;
    std::string m_Theme;
};
} // namespace

TEST_CASE("legacy's login labels stay inside the dialog's art at the largest text size [ui][text-fit]")
{
    // At the largest text size the server name ran past the dialog frame's right border, the checkbox
    // labels up to it, and the field labels ran into the input frames.
    constexpr float PixelTolerance = 1.f;
    constexpr float DialogWidth = 329.f;
    constexpr float FrameRight = 315.f;
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    // Declared after the fixture, so the theme is put back while RmlUi is still running.
    const ClientFolderTheme legacy("legacy");
    // Without the theme's NativeTextSize the dialog's units and text keep RmlUi's defaults, and nothing is tested.
    REQUIRE(UI::RmlBridge::ThemeUsesNativeTextSize());
    Configure(fixture, CfgDefaults::CfgMaxTextScalePercent);
    auto* login = fixture.Load("legacy", "login");
    REQUIRE(login != nullptr);
    UI::RmlBridge::ApplyNativeTextSize(login);
    fixture.Refresh();
    CheckLabelsFit(fixture, *login, ".label", {"[Valhalla-1 (Gold Non-PvP)]", "Account", "Password"});
    CheckLabelsFit(fixture, *login, ".checkbox-label", {"Remember Username", "Remember Password"});

    Rml::Vector2f panelOffset, panelSize, offset, size, fieldOffset, fieldSize;
    DrawnById(*login, "panel", panelOffset, panelSize);
    // The dialog's art is 329 units wide at any content scale.
    const float frameRight = panelOffset.x + FrameRight * panelSize.x / DialogWidth;
    Rml::ElementList rightLabels;
    login->QuerySelectorAll(rightLabels, ".label-server, .checkbox-label");
    REQUIRE(rightLabels.size() == 3);
    for (auto* label : rightLabels)
    {
        CAPTURE(label->GetInnerRML());
        REQUIRE(UI::RmlBridge::DrawnBox(*label, Rml::BoxArea::Border, offset, size));
        CHECK(offset.x + size.x <= frameRight + PixelTolerance);
    }
    Rml::Element* field = login->QuerySelector(".input-account");
    REQUIRE(field != nullptr);
    REQUIRE(UI::RmlBridge::DrawnBox(*field, Rml::BoxArea::Border, fieldOffset, fieldSize));
    for (const char* selector : {".label-account", ".label-password"})
    {
        CAPTURE(std::string(selector));
        Rml::Element* label = login->QuerySelector(selector);
        REQUIRE(label != nullptr);
        REQUIRE(UI::RmlBridge::DrawnBox(*label, Rml::BoxArea::Border, offset, size));
        CHECK(offset.x + size.x <= fieldOffset.x + PixelTolerance);
    }
    login->Close();
    fixture.Refresh();
}

TEST_CASE("the legacy and classic mix lists keep their 100 % rows at every text size [ui][text-fit]")
{
    // The recipe list (prediction, sources, status, advice) wraps in a fixed box above descriptions the
    // window draws at fixed rows. From a larger text size a source line that fits one row at 100 %
    // ("Golden Cherry Blossom Branch x255") wrapped onto a second row and ran into the first
    // description. A list line now keeps the rows it takes at 100 % (RowKeepingFontScale()): it shrinks
    // to its row, never below its 100 % size, and a line that wraps at 100 % wraps there alike.
    struct Screen
    {
        int width;
        int height;
        float contentScale;
    };
    struct Line
    {
        const char* text;
        bool unwrapped; // a status or advice line: one row cut at the frame's inner edge
    };
    constexpr float PixelTolerance = 1.f;
    constexpr float ListWidth = 156.f;          // the wrapped lines' box (mix_inventory.rcss .mix-list)
    constexpr float UnwrappedListWidth = 167.f; // the status and advice lines' box
    // A prediction that wraps at 100 %, a source line just under its row at 100 %, a short one, one
    // longer than any recipe's source line, and a status line.
    constexpr Line Lines[] = {
        {"Assembly prediction: Cherry Blossoms branches assembly", false},
        {"Golden Cherry Blossom Branch x255", false},
        {"Jewel of Chaos x1", false},
        {"Excellent Wings of Spirits +9 ~ +15 Option +4 x1 (Rate increase)", false},
        {"Please upload the assembly items", true},
    };
    constexpr int LineCount = static_cast<int>(std::size(Lines));
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    for (const char* theme : {"legacy", "classic"})
    for (const Screen screen : {Screen{1920, 1080, 1.f}, Screen{1280, 720, 1.f}, Screen{1366, 768, 1.25f},
                                Screen{1920, 1080, 1.5f}, Screen{3840, 2160, 1.f}})
    {
        CAPTURE(std::string(theme));
        CAPTURE(screen.width);
        CAPTURE(screen.contentScale);
        // Each line's height and drawn text width at 100 %, the list's height, and the 100 % text size.
        float heightsAtFull[LineCount] = {};
        float widthsAtFull[LineCount] = {};
        float listAtFull = 0.f;
        float textPxAtFull = 0.f;
        for (int percent : {CfgDefaults::CfgDefaultTextScalePercent, 75, 85, 115, CfgDefaults::CfgMaxTextScalePercent})
        {
            CAPTURE(percent);
            GameConfig::GetInstance().SetTextScalePercent(percent);
            fixture.Configure({screen.width, screen.height}, 100, screen.contentScale);
            auto* mix = fixture.Load(theme, "mix_inventory");
            REQUIRE(mix != nullptr);
            const float scale = UI::Scaling::DockRightTransform(screen.width, screen.height).scaleX;
            UI::RmlBridge::SlotPlacement placement;
            placement.Set(0.f, 0.f, scale);
            placement.Apply(mix, "panel");
            Rml::Element* panel = mix->GetElementById("panel");
            Rml::Element* list = mix->QuerySelector(".mix-list");
            REQUIRE(panel != nullptr);
            REQUIRE(list != nullptr);
            // The bindings are dropped: the list takes the game's text size as the window binds it.
            const float textPx =
                UI::Scaling::NativeTextPixelSize(UI::Scaling::FontRole::Normal, screen.width, screen.height);
            const float unenlargedPx =
                UI::Scaling::UnenlargedTextPixelSize(UI::Scaling::FontRole::Normal, screen.width, screen.height);
            if (percent == CfgDefaults::CfgDefaultTextScalePercent)
                textPxAtFull = textPx;
            CHECK(unenlargedPx == doctest::Approx(std::min(textPx, textPxAtFull)));
            list->SetClass("hidden", false);
            list->SetProperty("font-size", std::to_string(textPx) + "px");
            std::string rml;
            for (const Line& line : Lines)
                rml += std::string("<div class='mix-list-line") + (line.unwrapped ? " mix-unwrapped" : "") +
                       "'><span class='mix-text'>" + line.text + "</span></div>";
            list->SetInnerRML(rml);
            fixture.Refresh();
            // What SyncMixContentModel() binds to each line's text.
            const float unitsPerLayoutUnit =
                list->GetComputedValues().has_local_transform() ? UI::RmlBridge::DrawnScale(*panel) : 1.f;
            for (int i = 0; i < LineCount; ++i)
            {
                Rml::Element* row = list->GetChild(i);
                const float fit = UI::RmlBridge::RowKeepingFontScale(
                    row, Lines[i].text, Lines[i].unwrapped ? UnwrappedListWidth : ListWidth, unitsPerLayoutUnit,
                    unenlargedPx / textPx);
                row->GetFirstChild()->SetProperty("font-size", std::to_string(fit) + "em");
            }
            fixture.Refresh();

            for (int i = 0; i < LineCount; ++i)
            {
                CAPTURE(std::string(Lines[i].text));
                Rml::Element* row = list->GetChild(i);
                Rml::Element* text = row->GetFirstChild();
                const float height = row->GetBox().GetSize(Rml::BoxArea::Border).y;
                const float width = TextWidth(*text);
                const float lineFontPx = row->GetComputedValues().font_size();
                const float textFontPx = text->GetComputedValues().font_size();
                if (percent == CfgDefaults::CfgDefaultTextScalePercent)
                {
                    heightsAtFull[i] = height;
                    widthsAtFull[i] = width;
                    CHECK(textFontPx == doctest::Approx(lineFontPx));
                    continue;
                }
                // No more rows than at 100 %, and no text smaller than at 100 %.
                CHECK(height <= heightsAtFull[i] + PixelTolerance);
                CHECK(textFontPx >= lineFontPx * std::min(unenlargedPx / textPx, 1.f) - PixelTolerance);
                if (Lines[i].unwrapped)
                    CHECK(width <= std::max(widthsAtFull[i], UnwrappedListWidth * unitsPerLayoutUnit) +
                                       PixelTolerance);
                // At or below 100 % a line is the list's own size; above it, one that fits stays at it.
                if (percent <= CfgDefaults::CfgDefaultTextScalePercent || i == 2)
                    CHECK(textFontPx == doctest::Approx(lineFontPx));
            }
            const float listHeight = list->GetBox().GetSize(Rml::BoxArea::Border).y;
            if (percent == CfgDefaults::CfgDefaultTextScalePercent)
                listAtFull = listHeight;
            else
                CHECK(listHeight <= listAtFull + PixelTolerance);
            mix->Close();
            fixture.Refresh();
        }
    }
}

namespace
{
// A menu label after the fit pass: its drawn width, its box's width and whether the pass gave it a font size.
struct FittedLabel
{
    float width = 0.f;
    float box = 0.f;
    bool sized = false;
};

// Loads `theme`'s generic menu at `percent` text size from the client folder (the game reads its theme
// settings there), gives the element matching `selector` the text, fits it and measures it.
FittedLabel MeasureMenuLabel(const char* theme, int percent, const char* selector, const char* text)
{
    UI::Tests::RmlLayoutFixture fixture;
    // Declared after the fixture, so the theme is put back while RmlUi is still running.
    const ClientFolderTheme folder(theme);
    Configure(fixture, percent);
    auto* menu = fixture.Load(theme, "generic_menu_dialog");
    REQUIRE(menu != nullptr);
    UI::RmlBridge::ApplyNativeTextSize(menu);
    fixture.Refresh();
    Rml::Element* label = menu->QuerySelector(selector);
    REQUIRE(label != nullptr);
    label->SetInnerRML(text);
    fixture.Refresh();
    UI::RmlBridge::FitNativeTextToBoxes(fixture.context);
    fixture.Refresh();
    const FittedLabel fitted{TextWidth(*label), label->GetBox().GetSize(Rml::BoxArea::Content).x,
                             label->GetLocalProperty(Rml::PropertyId::FontSize) != nullptr};
    menu->Close();
    fixture.Refresh();
    return fitted;
}
} // namespace

TEST_CASE("legacy and classic menu labels grow only as far as their buttons allow [ui][text-fit]")
{
    // At the largest text size the NPC menus' button labels ran past the buttons' art. At 100 % they must
    // stay as drawn before: a label the original drew past its button stays so.
    constexpr float PixelTolerance = 1.f;
    const TextScaleRestore restore;
    struct Label
    {
        const char* theme;
        const char* selector;
        const char* text;
        bool fitsAtDefault; // short enough for its box at 100 %, so it grows at the largest size
    };
    const Label labels[] = {
        {"legacy", ".gmd-btn-fit", "Golden Cherry Blossoms branches", false},
        {"legacy", ".gmd-btn-fit", "Seed Extraction", true},
        {"classic", ".gmd-btn-fit", "Golden Cherry Blossoms branches", false},
        {"classic", ".gmd-btn-fit", "Seed Extraction", true},
    };
    for (const Label& label : labels)
    {
        CAPTURE(std::string(label.theme));
        CAPTURE(std::string(label.text));
        const FittedLabel atDefault = MeasureMenuLabel(label.theme, 100, label.selector, label.text);
        const FittedLabel atLargest =
            MeasureMenuLabel(label.theme, CfgDefaults::CfgMaxTextScalePercent, label.selector, label.text);
        // At 100 % the pass leaves the text at its size.
        CHECK_FALSE(atDefault.sized);
        if (label.fitsAtDefault)
        {
            CHECK(atDefault.width <= atDefault.box + PixelTolerance);
            CHECK(atLargest.width > atDefault.width + PixelTolerance);
        }
        // Larger: inside its box, or as wide as at 100 % when it was wider there, and never smaller than at 100 %.
        CHECK(atLargest.width <= std::max(atLargest.box, atDefault.width) + PixelTolerance);
        CHECK(atLargest.width >= atDefault.width - PixelTolerance);
    }
}

TEST_CASE("classic's Season 2 menu lines stay inside the frame at the largest text size [ui][text-fit]")
{
    // At the largest text size the stat reset helper's line ran past both sides of classic's 213-wide frame:
    // its fit box was legacy's 210 box, which reaches past that frame.
    constexpr float PixelTolerance = 1.f;
    constexpr float BorderWidth = 5.f;
    constexpr float PanelWidth = 213.f;
    const TextScaleRestore restore;
    UI::Tests::RmlLayoutFixture fixture;
    // Declared after the fixture, so the theme is put back while RmlUi is still running.
    const ClientFolderTheme classic("classic");
    REQUIRE(UI::RmlBridge::ThemeUsesNativeTextSize());
    Configure(fixture, CfgDefaults::CfgMaxTextScalePercent);
    auto* menu = fixture.Load("classic", "generic_menu_dialog");
    REQUIRE(menu != nullptr);
    // The fixture drops data bindings: set what the model binds for the stat reset helper.
    menu->SetClass("native-frame", true);
    menu->SetAttribute("data-kind", Rml::String("reset-points"));
    Rml::Element* line = menu->QuerySelector(".gmd-line span");
    REQUIRE(line != nullptr);
    line->SetClass("native-fit", true);
    line->SetInnerRML("Click on the button to reinitialize all stat points.");
    UI::RmlBridge::ApplyNativeTextSize(menu);
    fixture.Refresh();
    UI::RmlBridge::FitNativeTextToBoxes(fixture.context);
    fixture.Refresh();

    Rml::Vector2f panelOffset, panelSize;
    DrawnById(*menu, "panel", panelOffset, panelSize);
    const float border = BorderWidth * panelSize.x / PanelWidth;
    const float width = TextWidth(*line);
    Rml::Vector2f offset, size;
    REQUIRE(UI::RmlBridge::DrawnBox(*line, Rml::BoxArea::Content, offset, size));
    // The text is centred in its box.
    const float textLeft = offset.x + (size.x - width) * 0.5f;
    CHECK(textLeft >= panelOffset.x + border - PixelTolerance);
    CHECK(textLeft + width <= panelOffset.x + panelSize.x - border + PixelTolerance);
    menu->Close();
    fixture.Refresh();
}
