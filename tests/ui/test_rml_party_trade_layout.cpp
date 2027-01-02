#include "stdafx.h"

#include <algorithm>
#include <doctest.h>
#include "RmlLayoutFixture.h"

#include "Data/GameConfig/GameConfig.h"
#include "Core/Utilities/StringUtils.h"
#include "UI/Chat/ChatLineMeasure.h"
#include "UI/Chat/ChatLineSplit.h"
#include "UI/RmlBridge/RmlElementBox.h"
#include "UI/RmlBridge/RmlPanelGeometry.h"
#include "UI/RmlBridge/RmlPointer.h"
#include "UI/RmlBridge/RmlScaleInputs.h"
#include "UI/RmlBridge/ThemeFileInterface.h"
#include "Core/Scaling/UITransform.h"

#include <RmlUi/Core.h>
#include <RmlUi/Core/ComputedValues.h>

#include <filesystem>
#include <cmath>
#include <string>
#include <utility>

namespace
{
using UI::Tests::ReadFile;
using LayoutFixture = UI::Tests::RmlLayoutFixture;

void OpenSlot(Rml::ElementDocument* workspace, const char* name, Rml::Vector2f size)
{
    Rml::ElementList slots;
    workspace->QuerySelectorAll(slots, ".slot");
    for (auto* slot : slots)
    {
        if (slot->GetAttribute<Rml::String>("data-window", "") != name)
            continue;
        slot->SetClass("open", true);
        slot->SetProperty("width", std::to_string(size.x) + "px");
        slot->SetProperty("height", std::to_string(size.y) + "px");
        return;
    }
    FAIL("workspace slot is missing");
}

void Drawn(Rml::Element* element, Rml::Vector2f& offset, Rml::Vector2f& size)
{
    REQUIRE(element != nullptr);
    REQUIRE(UI::RmlBridge::DrawnBox(*element, Rml::BoxArea::Border, offset, size));
}

void CheckParty(LayoutFixture& fixture, Rml::Element* panel, float top, float bottom, float worldRight, float scale)
{
    Rml::Vector2f offset, size;
    Drawn(panel, offset, size);
    CHECK(offset.y >= top);
    CHECK(offset.y + size.y <= bottom);
    // Project() reconstructs the affine transform from floats; allow a screen pixel at large x.
    constexpr float PixelTolerance = 1.f;
    CHECK(std::abs(offset.x + size.x - (worldRight - 2.f * scale)) <= PixelTolerance);
    for (int member = 0; member < MAX_PARTYS; ++member)
    {
        auto* current = panel->GetChild(member);
        Drawn(current, offset, size);
        CHECK(offset.y >= top);
        CHECK(offset.y + size.y <= bottom);
        fixture.context->ProcessMouseMove(static_cast<int>(offset.x + size.x / 2.f),
                                         static_cast<int>(offset.y + size.y / 2.f), 0);
        CHECK(UI::RmlBridge::IsPointerOver(current));
    }
}

void FillTradeHelp(Rml::ElementDocument* trade, const std::string& locale)
{
    const auto path = std::filesystem::path(MU_LOCALIZATION_DIR) / ("Game." + locale + ".resx");
    const std::string resource = ReadFile(path);
    for (const auto& [id, key] : {std::pair{"warning_label", "Warning!"},
                                {"notice_line1", "Notice! Please check out"},
                                {"notice_line2", "the level of the player"},
                                {"notice_line3", "and the items before trading."}})
    {
        const size_t entry = resource.find(std::string("<data name=\"") + key + "\"");
        REQUIRE(entry != std::string::npos);
        const size_t start = resource.find("<value>", entry);
        REQUIRE(start != std::string::npos);
        constexpr size_t ValueTagLength = sizeof("<value>") - 1;
        const size_t end = resource.find("</value>", start);
        REQUIRE(end != std::string::npos);
        trade->GetElementById(id)->SetInnerRML(resource.substr(start + ValueTagLength, end - start - ValueTagLength));
    }
}

void CheckHelpExcludesConfirm(Rml::ElementDocument* trade)
{
    auto* confirm = trade->GetElementById("your_confirm");
    const auto confirmOffset = confirm->GetAbsoluteOffset(Rml::BoxArea::Border);
    const auto confirmSize = confirm->GetBox().GetSize(Rml::BoxArea::Border);
    Rml::ElementList text;
    trade->QuerySelectorAll(text, ".warning-label, .notice-line");
    REQUIRE(text.size() == 4);
    for (auto* span : text)
    for (int index = 0; index < span->GetNumBoxes(); ++index)
    {
        Rml::Vector2f relative;
        auto size = span->GetBox(index, relative).GetSize(Rml::BoxArea::Border);
        auto offset = span->GetAbsoluteOffset(Rml::BoxArea::Border) + relative;
        CAPTURE(offset.y);
        CAPTURE(size.y);
        CAPTURE(span->GetLineHeight());
        CAPTURE(confirmOffset.y + confirmSize.y);
        // The font's box may be taller than its line; the line is what the flow keeps clear of the mark.
        const float overhang = std::max(0.f, size.y - span->GetLineHeight()) / 2.f;
        offset.y += overhang;
        size.y -= 2.f * overhang;
        CHECK((offset.x + size.x <= confirmOffset.x || offset.x >= confirmOffset.x + confirmSize.x ||
               offset.y + size.y <= confirmOffset.y || offset.y >= confirmOffset.y + confirmSize.y));
    }
}

// Where two of the notice's texts meet on one line, a gap parts the words.
void CheckNoticeWordsApart(Rml::ElementDocument* trade)
{
    Rml::ElementList text;
    trade->QuerySelectorAll(text, ".warning-label, .notice-line");
    for (size_t index = 1; index < text.size(); ++index)
    {
        const int last = text[index - 1]->GetNumBoxes() - 1;
        REQUIRE(last >= 0);
        Rml::Vector2f relative;
        const auto size = text[index - 1]->GetBox(last, relative).GetSize(Rml::BoxArea::Border);
        const auto end = text[index - 1]->GetAbsoluteOffset(Rml::BoxArea::Border) + relative;
        const auto next = text[index]->GetAbsoluteOffset(Rml::BoxArea::Border);
        const bool sameLine = std::abs(next.y - end.y) < size.y / 2.f;
        if (sameLine)
            CHECK(next.x > end.x + size.x + 1.f);
    }
}

void CheckTradeAnchors(Rml::ElementDocument* trade, float scale)
{
    Rml::Vector2f offset, size;
    Drawn(trade->GetElementById("your_confirm"), offset, size);
    CHECK(offset.x == doctest::Approx(146.f * scale));
    CHECK(offset.y == doctest::Approx(186.f * scale));
    CHECK(size.x == doctest::Approx(36.f * scale));
    CHECK(size.y == doctest::Approx(29.f * scale));
    Drawn(trade->GetElementById("partner_grid"), offset, size);
    CHECK(offset.x == doctest::Approx(16.f * scale));
    CHECK(offset.y == doctest::Approx(68.f * scale));
    Drawn(trade->GetElementById("item_grid"), offset, size);
    CHECK(offset.x == doctest::Approx(16.f * scale));
    CHECK(offset.y == doctest::Approx(274.f * scale));
}
} // namespace

TEST_CASE("full party stays below the shell and above the HUD in both themes [ui][party]")
{
    LayoutFixture fixture;
    for (const char* theme : {"legacy", "modern"})
    for (int percent : {75, 100, 125, 150})
    for (Rml::Vector2i viewport : {Rml::Vector2i(800, 600), {1280, 720}, {1920, 1080}, {3440, 1440}})
    {
        CAPTURE(std::string(theme));
        CAPTURE(percent);
        CAPTURE(viewport.x);
        CAPTURE(viewport.y);
        fixture.Configure(viewport, percent);
        const float scale = UI::Scaling::DockRightTransform(viewport.x, viewport.y).scaleX;
        auto* workspace = fixture.Load(theme, "workspace");
        const float hudScale = UI::Scaling::BottomHudScale(viewport.x, viewport.y);
        OpenSlot(workspace, "mu_helper_bar", {207.f * hudScale, 25.f * hudScale});
        OpenSlot(workspace, "top_bar", {256.f * hudScale, 24.f * hudScale});
        OpenSlot(workspace, "main_hud", {640.f * hudScale, 51.f * hudScale});
        fixture.Refresh();
        auto* safe = workspace->GetElementById("safe_area");
        const float top = safe->GetAbsoluteOffset(Rml::BoxArea::Border).y;
        const float bottom = top + safe->GetBox().GetSize(Rml::BoxArea::Border).y;
        auto* root = fixture.context->GetRootElement();
        root->SetProperty("--workspace-top", std::to_string(top) + "px");
        root->SetProperty("--workspace-bottom", std::to_string(bottom) + "px");
        auto* party = fixture.Load(theme, "party_list");
        auto* panel = party->GetElementById("panel");
        auto* card = panel->GetFirstChild();
        REQUIRE(card != nullptr);
        for (int member = 1; member < MAX_PARTYS; ++member)
            panel->AppendChild(card->Clone());
        for (int docks : {0, 1})
        {
            const float worldRight = static_cast<float>(viewport.x) - static_cast<float>(docks) * 190.f * scale;
            root->SetProperty("--world-right", std::to_string(worldRight) + "px");
            fixture.Refresh();
            CheckParty(fixture, panel, top, bottom, worldRight, scale);
        }
        fixture.context->UnloadDocument(party);
        fixture.context->UnloadDocument(workspace);
    }
}

TEST_CASE("legacy trade notice flows around confirmation without moving item grids [ui][trade]")
{
    LayoutFixture fixture;
    for (const std::string locale : {"en", "de", "es", "pl", "ru"})
    for (int percent : {75, 100, 125, 150})
    {
        CAPTURE(locale);
        CAPTURE(percent);
        const Rml::Vector2i Viewport(1024, 768);
        fixture.Configure(Viewport, percent);
        const float scale = UI::Scaling::DockRightTransform(Viewport.x, Viewport.y).scaleX;
        auto* trade = fixture.Load("legacy", "trade");
        UI::RmlBridge::SlotPlacement placement;
        placement.Set(0.f, 0.f, scale);
        placement.Apply(trade, "panel");
        auto* help = trade->GetElementById("trade_help");
        help->SetProperty("font-size", std::to_string(UI::Scaling::NativeTextPixelSize(
            UI::Scaling::FontRole::Normal, Viewport.x, Viewport.y)) + "px");
        FillTradeHelp(trade, locale);
        fixture.Refresh();
        Rml::Vector2f offset, size;
        Drawn(help, offset, size);
        CHECK(offset.y >= 176.f * scale);
        CHECK(offset.y + size.y <= 241.f * scale);
        CheckTradeAnchors(trade, scale);
        CheckHelpExcludesConfirm(trade);
        CheckNoticeWordsApart(trade);
        fixture.context->UnloadDocument(trade);
    }
}

TEST_CASE("classic trade notice stays between the wallet and my name, beside the accept mark [ui][trade]")
{
    LayoutFixture fixture;
    for (const std::string locale : {"en", "de", "es", "pl", "ru"})
    for (int percent : {75, 100, 125, 150})
    {
        CAPTURE(locale);
        CAPTURE(percent);
        const Rml::Vector2i Viewport(1920, 1080);
        fixture.Configure(Viewport, percent);
        const float scale = UI::Scaling::DockRightTransform(Viewport.x, Viewport.y).scaleX;
        auto* trade = fixture.Load("classic", "trade");
        UI::RmlBridge::SlotPlacement placement;
        placement.Set(0.f, 0.f, scale);
        placement.Apply(trade, "panel");
        auto* help = trade->GetElementById("trade_help");
        help->SetProperty("font-size", std::to_string(UI::Scaling::NativeTextPixelSize(
            UI::Scaling::FontRole::Normal, Viewport.x, Viewport.y)) + "px");
        FillTradeHelp(trade, locale);
        fixture.Refresh();
        Rml::Vector2f offset, size;
        Drawn(help, offset, size);
        CHECK(offset.y == doctest::Approx(185.f * scale));
        CHECK(offset.y + size.y <= 250.f * scale);
        Drawn(trade->GetElementById("your_confirm"), offset, size);
        CHECK(offset.x == doctest::Approx(140.f * scale));
        CHECK(offset.y == doctest::Approx(185.f * scale));
        CHECK(size.x == doctest::Approx(24.f * scale));
        CHECK(size.y == doctest::Approx(24.f * scale));
        CheckHelpExcludesConfirm(trade);
        CheckNoticeWordsApart(trade);
        fixture.context->UnloadDocument(trade);
    }
}

TEST_CASE("trade and expanded vault titles are centred on their window at every scale [ui][trade][vault]")
{
    LayoutFixture fixture;
    for (const auto& [theme, window] : {std::pair{"legacy", "trade"}, {"legacy", "storage_ext"},
                                       {"classic", "trade"}, {"classic", "storage_ext"}})
    for (int percent : {75, 100, 150})
    {
        CAPTURE(std::string(theme));
        CAPTURE(std::string(window));
        CAPTURE(percent);
        const Rml::Vector2i Viewport(1920, 1080);
        fixture.Configure(Viewport, percent);
        const float scale = UI::Scaling::DockRightTransform(Viewport.x, Viewport.y).scaleX;
        auto* document = fixture.Load(theme, window);
        UI::RmlBridge::SlotPlacement placement;
        placement.Set(0.f, 0.f, scale);
        placement.Apply(document, "panel");
        document->GetElementById("title")->SetInnerRML("Expanded Vault");
        fixture.Refresh();
        Rml::Vector2f panelOffset, panelSize, offset, size;
        Drawn(document->GetElementById("panel"), panelOffset, panelSize);
        Drawn(document->GetElementById("title"), offset, size);
        CHECK(offset.x + size.x / 2.f == doctest::Approx(panelOffset.x + panelSize.x / 2.f).epsilon(0.01));
        fixture.context->UnloadDocument(document);
    }
}

TEST_CASE("every theme's chat log is wide enough for the lines messages are split into [ui][chat]")
{
    constexpr int LineCount = 60;
    LayoutFixture fixture;
    for (const char* theme : {"legacy", "classic", "modern"})
    for (bool framed : {false, true})
    {
        CAPTURE(std::string(theme));
        CAPTURE(framed);
        fixture.Configure({1920, 1080}, 100);
        auto* log = fixture.Load(theme, "chat_log");
        log->GetElementById("panel")->SetClass("framed", framed);
        auto* lines = log->GetElementById("lines");
        // More lines than the log shows, so its scrollbar takes its width.
        Rml::String content;
        for (int line = 0; line < LineCount; ++line)
            content += "<div class=\"chat-line chat-line--chat\" style=\"height: 15dp;\">W</div>";
        lines->SetProperty("height", "100dp");
        lines->SetInnerRML(content);
        fixture.Refresh();
        const Rml::Box& box = lines->GetFirstChild()->GetBox();
        const float edges = box.GetSize(Rml::BoxArea::Border).x - box.GetSize(Rml::BoxArea::Content).x;
        const float dp = fixture.context->GetDensityIndependentPixelRatio();
        CHECK(lines->GetClientWidth() - edges >= UI::Chat::ChatLineWidth * dp);
        fixture.context->UnloadDocument(log);
    }
}

TEST_CASE("a split chat message is drawn inside the framed log in every theme [ui][chat]")
{
    const std::wstring Message = L"testing Bloody Summoner gjpqy selling full ancient set and wings in Noria";
    LayoutFixture fixture;
    for (const char* theme : {"legacy", "classic", "modern"})
    for (Rml::Vector2i viewport : {Rml::Vector2i(1024, 768), {1920, 1080}, {3440, 1440}})
    for (bool bold : {false, true})
    {
        CAPTURE(std::string(theme));
        CAPTURE(viewport.x);
        CAPTURE(bold);
        fixture.Configure(viewport, 100);
        auto* log = fixture.Load(theme, "chat_log");
        log->GetElementById("panel")->SetClass("framed", true);
        auto* lines = log->GetElementById("lines");
        lines->SetProperty("height", "15dp");
        fixture.Refresh();
        const float dp = fixture.context->GetDensityIndependentPixelRatio();
        // What chat_log.rml binds the lines' font-size to.
        const float fontPx =
            UI::Scaling::NativeTextPixelSize(UI::Scaling::FontRole::Normal, viewport.x, viewport.y);
        const auto split = UI::Chat::SplitChatLines(
            L"test300Elf", Message, static_cast<int>(UI::Chat::ChatLineWidth * dp), [&](const wchar_t* line, size_t length)
            { return UI::Chat::DrawnLineWidth(*lines, std::wstring(line, length), fontPx, bold); });
        REQUIRE(split.size() > 1);
        Rml::String content;
        for (size_t index = 0; index < split.size(); ++index)
        {
            const std::wstring text = index == 0 ? L"test300Elf" + std::wstring(UI::Chat::SenderSeparator) + split[index]
                                                 : split[index];
            content += std::string("<div class=\"chat-line chat-line--") + (bold ? "gm" : "chat") +
                       "\" style=\"height: 15dp; font-size: " + std::to_string(fontPx) + "px;\"><span>" + StringUtils::WideToNarrow(text.c_str()) + "</span></div>";
        }
        lines->SetInnerRML(content);
        fixture.Refresh();
        const float right = lines->GetAbsoluteOffset(Rml::BoxArea::Padding).x + lines->GetClientWidth();
        for (int index = 0; index < lines->GetNumChildren(); ++index)
        {
            auto* span = lines->GetChild(index)->GetFirstChild();
            CHECK(span->GetComputedValues().font_size() == doctest::Approx(fontPx));
            CHECK(span->GetAbsoluteOffset(Rml::BoxArea::Border).x + span->GetBox().GetSize(Rml::BoxArea::Border).x <=
                  right);
        }
        fixture.context->UnloadDocument(log);
    }
}
