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
#include "UI/Scaling/UITransform.h"

#include <RmlUi/Core.h>
#include <RmlUi/Core/ElementText.h>
#include <RmlUi/Core/FontEngineInterface.h>
#include <RmlUi/Core/TextShapingContext.h>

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
