// Tests that the pet window's open tab doesn't take the clicks meant for the tab buttons (#726).

#include "stdafx.h"
#include <doctest.h>

#include "RmlLayoutFixture.h"
#include "UI/RmlBridge/RmlElementBox.h"

#include <RmlUi/Core.h>

#include <filesystem>
#include <string>

namespace
{
// Classic builds on legacy (its theme.ini's Base): the game gives it legacy's base.rcss.
std::string PetInfoMarkup(const std::string& theme)
{
    std::string markup = UI::Tests::AssetMarkup(theme, "pet_info");
    if (theme == "classic")
    {
        const std::string root = std::filesystem::path(MU_RMLUI_DIR).generic_string();
        const std::string shared = "href=\"" + root + "/base.rcss\"";
        const size_t link = markup.find(shared);
        REQUIRE(link != std::string::npos);
        markup.replace(link, shared.size(), "href=\"" + root + "/themes/legacy/base.rcss\"");
    }
    return markup;
}

bool IsWithin(Rml::Element* hit, Rml::Element* button)
{
    for (; hit != nullptr; hit = hit->GetParentNode())
    {
        if (hit == button)
        {
            return true;
        }
    }
    return false;
}

// The rows of the button's drawn box, at its centre column, that some other box takes.
std::string RowsTakenFromButton(Rml::Context* context, Rml::Element* button)
{
    Rml::Vector2f offset, size;
    REQUIRE(UI::RmlBridge::DrawnBox(*button, Rml::BoxArea::Border, offset, size));
    const float x = offset.x + size.x * 0.5f;
    std::string taken;
    for (float y = offset.y + 0.5f; y < offset.y + size.y; y += 1.f)
    {
        Rml::Element* hit = context->GetElementAtPoint({x, y});
        if (!IsWithin(hit, button))
        {
            taken += " y" + std::to_string(static_cast<int>(y)) + ":" + (hit ? hit->GetAddress(false, false) : "none");
        }
    }
    return taken;
}
} // namespace

TEST_CASE("both pet window tabs take the clicks over their whole box [ui][styling]")
{
    // Each open tab's box fills the panel and comes after the tab row, so it lay over the tab
    // buttons: clicking "Dark Raven" did nothing.
    UI::Tests::RmlLayoutFixture fixture;
    fixture.Configure({1024, 768}, 100);
    for (const std::string theme : {"legacy", "classic", "modern"})
    {
        CAPTURE(theme);
        Rml::ElementDocument* document = fixture.LoadMarkup(PetInfoMarkup(theme));
        // The Dark Horse tab is open, as when the window opens.
        Rml::ElementList tabs;
        document->QuerySelectorAll(tabs, ".pet-tab");
        REQUIRE(tabs.size() == 2);
        tabs[1]->SetClass("hidden", true);
        document->GetElementById("panel")->SetClass("slot-placed", true);
        fixture.Refresh();

        Rml::ElementList buttons;
        document->QuerySelectorAll(buttons, ".tab-btn");
        REQUIRE(buttons.size() == 2);
        for (Rml::Element* button : buttons)
        {
            CAPTURE(button->GetAddress(false, false));
            CHECK(RowsTakenFromButton(fixture.context, button) == "");
        }
        document->Close();
    }
}
