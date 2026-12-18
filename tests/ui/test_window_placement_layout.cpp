#include <doctest.h>

#include "UI/Placement/RegionWidthFit.h"
#include "UI/Placement/SlotCovering.h"

#include <RmlUi/Core.h>

#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
struct NullRenderer : Rml::RenderInterface
{
    Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex>, Rml::Span<const int>) override
    {
        return 0;
    }
    void RenderGeometry(Rml::CompiledGeometryHandle, Rml::Vector2f, Rml::TextureHandle) override {}
    void ReleaseGeometry(Rml::CompiledGeometryHandle) override {}
    Rml::TextureHandle LoadTexture(Rml::Vector2i&, const Rml::String&) override
    {
        return 0;
    }
    Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte>, Rml::Vector2i) override
    {
        return 0;
    }
    void ReleaseTexture(Rml::TextureHandle) override {}
    void EnableScissorRegion(bool) override {}
    void SetScissorRegion(Rml::Rectanglei) override {}
};

std::string ReadFile(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

// workspace.rml with the theme's stylesheet inlined, as the theme loader does.
std::string WorkspaceFor(const std::string& theme)
{
    const std::string root = MU_RMLUI_DIR;
    std::string rml = ReadFile(root + "/workspace.rml");
    const std::string link = "<link type=\"text/rcss\" href=\"workspace.rcss\"/>";
    const auto at = rml.find(link);
    REQUIRE(at != std::string::npos);
    rml.replace(at, link.size(), "<style>" + ReadFile(root + "/themes/" + theme + "/workspace.rcss") + "</style>");
    return rml;
}

Rml::Element* Slot(Rml::ElementDocument* document, const std::string& window)
{
    Rml::ElementList slots;
    document->QuerySelectorAll(slots, ".slot");
    for (Rml::Element* slot : slots)
        if (slot->GetAttribute<Rml::String>("data-window", "") == window)
            return slot;
    return nullptr;
}

void Open(Rml::ElementDocument* document, const std::string& window, float scale)
{
    Rml::Element* slot = Slot(document, window);
    REQUIRE(slot != nullptr);
    slot->SetClass("open", true);
    slot->SetProperty(Rml::PropertyId::Width, Rml::Property(190.f * scale, Rml::Unit::PX));
    slot->SetProperty(Rml::PropertyId::Height, Rml::Property(429.f * scale, Rml::Unit::PX));
}
} // namespace

TEST_CASE("Workspace shell reserves regions and collapses hidden slots [ui][window-placement]")
{
    NullRenderer renderer;
    Rml::SetRenderInterface(&renderer);
    REQUIRE(Rml::Initialise());
    auto* context = Rml::CreateContext("workspace-shell", {1920, 1080});
    REQUIRE(context != nullptr);
    for (const char* theme : {"legacy", "modern"})
    {
        CAPTURE(theme);
        auto* document = context->LoadDocumentFromMemory(WorkspaceFor(theme));
        REQUIRE(document != nullptr);
        auto* header = document->GetElementById("shell_header");
        auto* left = document->GetElementById("shell_left");
        auto* content = document->GetElementById("safe_area");
        header->SetProperty("height", "60px");
        left->SetProperty("width", "180px");
        Open(document, "main_hud", 1.f);
        Slot(document, "main_hud")->SetProperty("width", "1280px");
        Slot(document, "main_hud")->SetProperty("height", "102px");
        document->UpdateDocument();
        CHECK(content->GetAbsoluteOffset().x == doctest::Approx(180.f));
        CHECK(content->GetAbsoluteOffset().y == doctest::Approx(60.f));
        CHECK(content->GetBox().GetSize().x == doctest::Approx(1740.f));
        CHECK(content->GetBox().GetSize().y == doctest::Approx(918.f));
        CHECK(Slot(document, "main_hud")->GetAbsoluteOffset().x == doctest::Approx(320.f));
        CHECK(Slot(document, "main_hud")->GetAbsoluteOffset().y == doctest::Approx(978.f));
        // The NPC panel stage centres on the whole screen, not on the area the shell leaves.
        Rml::ElementList stages;
        document->QuerySelectorAll(stages, ".panel-stage");
        REQUIRE(stages.size() == 1);
        CHECK(stages[0]->GetAbsoluteOffset().y == doctest::Approx(300.f));

        // Overlay keeps its placement but gives its space back to content.
        header->SetAttribute("data-participation", "overlay");
        document->UpdateDocument();
        CHECK(content->GetAbsoluteOffset().y == doctest::Approx(0.f));
        CHECK(content->GetBox().GetSize().y == doctest::Approx(978.f));
        Slot(document, "main_hud")->SetClass("open", false);
        document->UpdateDocument();
        CHECK(content->GetBox().GetSize().y == doctest::Approx(1080.f));

        context->UnloadDocument(document);
        context->Update();
    }
    Rml::RemoveContext("workspace-shell");
    Rml::Shutdown();
    Rml::SetRenderInterface(nullptr);
}

// The header holds the MU Helper bar (left) and the top bar (right). Modern caps its docks at the
// content area, so the service draws them smaller instead of over the top bar; legacy keeps the
// original's docks, which reach above it.
TEST_CASE("The header's corners and the docks the content area caps [ui][window-placement]")
{
    NullRenderer renderer;
    Rml::SetRenderInterface(&renderer);
    REQUIRE(Rml::Initialise());
    auto* context = Rml::CreateContext("workspace-header", {1024, 768});
    REQUIRE(context != nullptr);
    constexpr float Scale = 1.6f;
    context->SetDensityIndependentPixelRatio(Scale);
    // The HUD's scale, as UI::RmlBridge::ApplyScaleInputs() gives every context.
    context->GetRootElement()->SetProperty("--hud-scale", std::to_string(Scale));
    for (const char* theme : {"legacy", "modern"})
    {
        CAPTURE(theme);
        auto* document = context->LoadDocumentFromMemory(WorkspaceFor(theme));
        REQUIRE(document != nullptr);
        const auto openSized = [&](const char* window, float width, float height)
        {
            Rml::Element* slot = Slot(document, window);
            REQUIRE(slot != nullptr);
            slot->SetClass("open", true);
            slot->SetProperty(Rml::PropertyId::Width, Rml::Property(width * Scale, Rml::Unit::PX));
            slot->SetProperty(Rml::PropertyId::Height, Rml::Property(height * Scale, Rml::Unit::PX));
        };
        openSized("mu_helper_bar", 207.f, 25.f);
        openSized("top_bar", 256.f, 24.f);
        openSized("main_hud", 640.f, 51.f);
        Rml::ElementList docks;
        document->QuerySelectorAll(docks, ".dock-right");
        REQUIRE(docks.size() == 1);
        docks[0]->SetProperty(Rml::PropertyId::Height, Rml::Property(432.f * Scale, Rml::Unit::PX));
        document->UpdateDocument();

        CHECK(Slot(document, "mu_helper_bar")->GetAbsoluteOffset().x == doctest::Approx(0.f));
        CHECK(Slot(document, "mu_helper_bar")->GetAbsoluteOffset().y == doctest::Approx(0.f));
        CHECK(Slot(document, "top_bar")->GetAbsoluteOffset().x == doctest::Approx(1024.f - 256.f * Scale));
        CHECK(Slot(document, "top_bar")->GetAbsoluteOffset().y == doctest::Approx(0.f));
        const float content = 768.f - 25.f * Scale - 51.f * Scale;
        CHECK(document->GetElementById("safe_area")->GetBox().GetSize().y == doctest::Approx(content));
        const float dock = docks[0]->GetBox().GetSize().y;
        CHECK(dock == doctest::Approx(std::string(theme) == "modern" ? content : 432.f * Scale));

        // The chat stands on the HUD: the input box on the content area's bottom, the log on the
        // input, overlapping it by one unit as the original drew them.
        openSized("chat_log", 281.f, 100.f);
        openSized("chat_input", 281.f, 47.f);
        document->UpdateDocument();
        const float hudTop = 768.f - 51.f * Scale;
        CHECK(Slot(document, "chat_input")->GetAbsoluteOffset().x == doctest::Approx(0.f));
        CHECK(Slot(document, "chat_input")->GetAbsoluteOffset().y == doctest::Approx(hudTop - 47.f * Scale));
        CHECK(Slot(document, "chat_log")->GetAbsoluteOffset().y ==
              doctest::Approx(hudTop - 47.f * Scale + Scale - 100.f * Scale));

        // Event HUDs keep the original's places in its 640x480 frame standing on the HUD.
        openSized("doppelganger_frame", 227.f, 87.f);
        document->UpdateDocument();
        CHECK(Slot(document, "doppelganger_frame")->GetAbsoluteOffset().x == doctest::Approx(413.f * Scale));
        CHECK(Slot(document, "doppelganger_frame")->GetAbsoluteOffset().y ==
              doctest::Approx(hudTop - 429.f * Scale + 342.f * Scale));

        context->UnloadDocument(document);
        context->Update();
    }
    Rml::RemoveContext("workspace-header");
    Rml::Shutdown();
    Rml::SetRenderInterface(nullptr);
}

// A theme can remove the original dock height and let one fill-capable window occupy a fraction
// of the safe area. The service reads this resolved border box and hands it to the window.
TEST_CASE("A theme-sized slot fills the safe area's height [ui][window-placement]")
{
    NullRenderer renderer;
    Rml::SetRenderInterface(&renderer);
    REQUIRE(Rml::Initialise());
    auto* context = Rml::CreateContext("window-fill", {1920, 1080});
    REQUIRE(context != nullptr);

    for (const char* theme : {"legacy", "modern"})
    for (const std::string window : {"character", "pet"})
    {
        CAPTURE(theme);
        CAPTURE(window);
        std::string rml = WorkspaceFor(theme);
        const std::string region = "class=\"region dock-right\" data-ref-height=\"432\"";
        const auto regionAt = rml.find(region);
        REQUIRE(regionAt != std::string::npos);
        rml.replace(regionAt, region.size(), "class=\"region dock-right\"");
        const std::string slot = "class=\"slot\" data-window=\"" + window + "\"";
        const auto slotAt = rml.find(slot);
        REQUIRE(slotAt != std::string::npos);
        rml.replace(slotAt, slot.size(),
                    "class=\"slot fill-window\" data-window=\"" + window + "\" data-fit=\"fill\"");
        const auto headEnd = rml.find("</head>");
        REQUIRE(headEnd != std::string::npos);
        rml.insert(headEnd, "<style>.dock-right { top: 0; } "
                            ".fill-window { width: 35%; height: 100%; }</style>");

        auto* document = context->LoadDocumentFromMemory(rml);
        REQUIRE(document != nullptr);
        Open(document, "main_hud", 1.f);
        Slot(document, "main_hud")->SetProperty(Rml::PropertyId::Height, Rml::Property(102.f, Rml::Unit::PX));
        Rml::Element* fillSlot = Slot(document, window);
        REQUIRE(fillSlot != nullptr);
        fillSlot->SetClass("open", true);
        document->UpdateDocument();

        // A theme's header (modern keeps one) takes its height off the content area's top.
        const float header = document->GetElementById("shell_header")->GetBox().GetSize(Rml::BoxArea::Border).y;
        const Rml::Vector2f size = fillSlot->GetBox().GetSize(Rml::BoxArea::Border);
        const Rml::Vector2f offset = fillSlot->GetAbsoluteOffset(Rml::BoxArea::Border);
        CHECK(size.x == doctest::Approx(672.f));
        CHECK(size.y == doctest::Approx(978.f - header));
        CHECK(offset.x == doctest::Approx(1248.f));
        CHECK(offset.y == doctest::Approx(header));

        // The service gives a fill slot the window's content size as its minimum.
        fillSlot->SetProperty(Rml::PropertyId::MinWidth, Rml::Property(800.f, Rml::Unit::PX));
        document->UpdateDocument();
        CHECK(fillSlot->GetBox().GetSize(Rml::BoxArea::Border).x == doctest::Approx(800.f));
        CHECK(fillSlot->GetAbsoluteOffset(Rml::BoxArea::Border).x == doctest::Approx(1120.f));

        context->UnloadDocument(document);
        context->Update();
    }

    Rml::RemoveContext("window-fill");
    Rml::Shutdown();
    Rml::SetRenderInterface(nullptr);
}

// The game's inputs at 1920x1080: dock scale 2.25, HUD scale 2.0 (51 units tall). Open windows
// must land on the original's columns, 190 units each from the right, on the dock's top edge,
// even though the workspace document is never shown.
TEST_CASE("Both themes' workspaces place docked windows on the original columns [ui][window-placement]")
{
    NullRenderer renderer;
    Rml::SetRenderInterface(&renderer);
    REQUIRE(Rml::Initialise());
    constexpr float Width = 1920.f;
    constexpr float Height = 1080.f;
    constexpr float Scale = 2.25f;
    constexpr float HudTop = Height - 51.f * 2.f;
    auto* context = Rml::CreateContext("window-placement", {1920, 1080});
    REQUIRE(context != nullptr);

    for (const char* theme : {"legacy", "modern"})
    {
        CAPTURE(theme);
        auto* document = context->LoadDocumentFromMemory(WorkspaceFor(theme));
        REQUIRE(document != nullptr);

        Open(document, "main_hud", 1.f);
        Slot(document, "main_hud")->SetProperty(Rml::PropertyId::Height, Rml::Property(Height - HudTop, Rml::Unit::PX));
        Rml::ElementList regions;
        document->QuerySelectorAll(regions, ".region");
        for (Rml::Element* region : regions)
        {
            if (region->HasAttribute("data-ref-height"))
                region->SetProperty(Rml::PropertyId::Height,
                                    Rml::Property(region->GetAttribute<float>("data-ref-height", 0.f) * Scale,
                                                  Rml::Unit::PX));
        }

        // Opened out of document order: placement follows the slots' order, not the opening order.
        Open(document, "storage", Scale);
        Open(document, "inventory", Scale);
        Open(document, "character", Scale);
        document->UpdateDocument();

        // A theme that caps its docks at the content area starts them below its header; the
        // service then draws the windows smaller to fit (not part of this RCSS-only check).
        const float header = document->GetElementById("shell_header")->GetBox().GetSize(Rml::BoxArea::Border).y;
        const float dockTop = std::string(theme) == "modern" ? header : HudTop - 432.f * Scale;
        const auto column = [&](const char* window, int n)
        {
            CAPTURE(window);
            const Rml::Vector2f offset = Slot(document, window)->GetAbsoluteOffset(Rml::BoxArea::Border);
            CHECK(offset.x == doctest::Approx(Width - 190.f * Scale * static_cast<float>(n)));
            CHECK(offset.y == doctest::Approx(dockTop));
        };
        column("character", 1);
        column("inventory", 2);
        column("storage", 3);

        // A closed slot takes no space.
        Slot(document, "character")->SetClass("open", false);
        document->UpdateDocument();
        column("inventory", 1);
        column("storage", 2);

        context->UnloadDocument(document);
        context->Update();
    }

    Rml::RemoveContext("window-placement");
    Rml::Shutdown();
    Rml::SetRenderInterface(nullptr);
}

namespace
{
// A dock's left edge of `window`'s slot after the workspace is laid out again, the way the service
// does it: the slots sized first, then space sharing applied.
float LeftAfterCovering(Rml::ElementDocument* document, const char* window)
{
    Rml::ElementList slots;
    document->QuerySelectorAll(slots, ".slot");
    UI::Placement::Covering::Apply(slots);
    document->UpdateDocument();
    return Slot(document, window)->GetAbsoluteOffset(Rml::BoxArea::Border).x;
}
} // namespace

// The bundled themes declare no space sharing: with every docked window open, covering moves none
// of them and marks none.
TEST_CASE("Space sharing leaves the bundled themes' workspaces as they were [ui][window-placement]")
{
    NullRenderer renderer;
    Rml::SetRenderInterface(&renderer);
    REQUIRE(Rml::Initialise());
    auto* context = Rml::CreateContext("covering-bundled", {1920, 1080});
    REQUIRE(context != nullptr);
    for (const char* theme : {"legacy", "modern", "classic"})
    {
        CAPTURE(theme);
        auto* document = context->LoadDocumentFromMemory(WorkspaceFor(theme));
        REQUIRE(document != nullptr);
        Rml::ElementList slots;
        document->QuerySelectorAll(slots, ".slot");
        for (Rml::Element* slot : slots)
        {
            CHECK_FALSE(slot->HasAttribute("data-over"));
            CHECK_FALSE(slot->HasAttribute("data-over-when"));
        }
        for (const char* window : {"character", "inventory", "inventory_extension", "storage", "storage_extension"})
            Open(document, window, 1.f);
        document->UpdateDocument();
        std::vector<Rml::Vector2f> before;
        for (Rml::Element* slot : slots)
            before.push_back(slot->GetAbsoluteOffset(Rml::BoxArea::Border));

        UI::Placement::Covering::Apply(slots);
        document->UpdateDocument();
        for (std::size_t i = 0; i < slots.size(); ++i)
        {
            CAPTURE(slots[i]->GetAttribute<Rml::String>("data-window", ""));
            CHECK_FALSE(UI::Placement::Covering::IsCovered(*slots[i]));
            CHECK(slots[i]->GetAbsoluteOffset(Rml::BoxArea::Border).x == doctest::Approx(before[i].x));
            CHECK(slots[i]->GetAbsoluteOffset(Rml::BoxArea::Border).y == doctest::Approx(before[i].y));
        }

        context->UnloadDocument(document);
        context->Update();
    }
    Rml::RemoveContext("covering-bundled");
    Rml::Shutdown();
    Rml::SetRenderInterface(nullptr);
}

// A theme pages the bag's extension over the bag: while both are open the extension stands where the
// bag stood and the bag's slot collapses; when the extension closes the bag comes back.
TEST_CASE("A window opens in place of the one its slot's data-over names [ui][window-placement]")
{
    NullRenderer renderer;
    Rml::SetRenderInterface(&renderer);
    REQUIRE(Rml::Initialise());
    auto* context = Rml::CreateContext("covering-over", {1920, 1080});
    REQUIRE(context != nullptr);
    for (const char* theme : {"legacy", "modern"})
    {
        CAPTURE(theme);
        auto* document = context->LoadDocumentFromMemory(WorkspaceFor(theme));
        REQUIRE(document != nullptr);
        Slot(document, "inventory_extension")->SetAttribute("data-over", "inventory");
        Open(document, "inventory", 1.f);
        const float bagLeft = LeftAfterCovering(document, "inventory");
        CHECK(bagLeft == doctest::Approx(1920.f - 190.f));

        Open(document, "inventory_extension", 1.f);
        CHECK(LeftAfterCovering(document, "inventory_extension") == doctest::Approx(bagLeft));
        CHECK(UI::Placement::Covering::IsCovered(*Slot(document, "inventory")));
        CHECK_FALSE(UI::Placement::Covering::IsCovered(*Slot(document, "inventory_extension")));
        // Asked by the window's name, as the extension asks whether to show tabs back to the bag.
        CHECK(UI::Placement::Covering::IsWindowCovered(*document, "inventory"));
        CHECK_FALSE(UI::Placement::Covering::IsWindowCovered(*document, "inventory_extension"));
        CHECK_FALSE(UI::Placement::Covering::IsWindowCovered(*document, "no_such_window"));
        // The bag stays open: only the workspace hides its slot.
        CHECK(Slot(document, "inventory")->IsClassSet("open"));

        // A window opened beside them stands next to the extension, not past the bag's old place.
        Open(document, "storage", 1.f);
        CHECK(LeftAfterCovering(document, "storage") == doctest::Approx(bagLeft - 190.f));

        Slot(document, "inventory_extension")->SetClass("open", false);
        CHECK(LeftAfterCovering(document, "inventory") == doctest::Approx(bagLeft));
        CHECK_FALSE(UI::Placement::Covering::IsCovered(*Slot(document, "inventory")));
        CHECK_FALSE(UI::Placement::Covering::IsWindowCovered(*document, "inventory"));
        CHECK(Slot(document, "inventory")->GetBox().GetSize(Rml::BoxArea::Border).x == doctest::Approx(190.f));

        context->UnloadDocument(document);
        context->Update();
    }
    Rml::RemoveContext("covering-over");
    Rml::Shutdown();
    Rml::SetRenderInterface(nullptr);
}

// data-over-when: the extension covers the bag only while a shop or the vault is open too; alone the
// two stand side by side. A covered window covers nothing: of two slots over each other the first in
// the document covers, and in a chain the window nothing is over decides, whatever the order.
TEST_CASE("data-over-when and slots over each other [ui][window-placement]")
{
    NullRenderer renderer;
    Rml::SetRenderInterface(&renderer);
    REQUIRE(Rml::Initialise());
    auto* context = Rml::CreateContext("covering-when", {1920, 1080});
    REQUIRE(context != nullptr);
    auto* document = context->LoadDocumentFromMemory(WorkspaceFor("legacy"));
    REQUIRE(document != nullptr);
    Slot(document, "inventory_extension")->SetAttribute("data-over", "inventory");
    Slot(document, "inventory_extension")->SetAttribute("data-over-when", "npc_shop storage");
    Open(document, "inventory", 1.f);
    Open(document, "inventory_extension", 1.f);
    CHECK(LeftAfterCovering(document, "inventory_extension") == doctest::Approx(1920.f - 2.f * 190.f));
    CHECK_FALSE(UI::Placement::Covering::IsCovered(*Slot(document, "inventory")));

    Open(document, "storage", 1.f);
    CHECK(LeftAfterCovering(document, "inventory_extension") == doctest::Approx(1920.f - 190.f));
    CHECK(UI::Placement::Covering::IsCovered(*Slot(document, "inventory")));

    // The bag names the extension too: the bag comes first in the document, so the extension is the
    // one covered.
    Slot(document, "inventory")->SetAttribute("data-over", "inventory_extension");
    CHECK(LeftAfterCovering(document, "inventory") == doctest::Approx(1920.f - 190.f));
    CHECK_FALSE(UI::Placement::Covering::IsCovered(*Slot(document, "inventory")));
    CHECK(UI::Placement::Covering::IsCovered(*Slot(document, "inventory_extension")));

    // A chain: the storage over the extension, the extension over the bag, the storage later in the
    // document. The storage, over everything, decides: the extension is covered, so the bag is not.
    Slot(document, "inventory")->RemoveAttribute("data-over");
    Slot(document, "inventory_extension")->RemoveAttribute("data-over-when");
    Slot(document, "storage")->SetAttribute("data-over", "inventory_extension");
    LeftAfterCovering(document, "storage");
    CHECK(UI::Placement::Covering::IsCovered(*Slot(document, "inventory_extension")));
    CHECK_FALSE(UI::Placement::Covering::IsCovered(*Slot(document, "inventory")));
    CHECK_FALSE(UI::Placement::Covering::IsCovered(*Slot(document, "storage")));
    CHECK(LeftAfterCovering(document, "storage") == doctest::Approx(1920.f - 2.f * 190.f));

    // A covered window goes past the screen's left edge, clear of a window drawn at the docks' largest scale.
    CHECK(UI::Placement::Covering::OutOfSight(1920.f).x + 190.f * 2.25f < 0.f);

    context->UnloadDocument(document);
    context->Update();
    Rml::RemoveContext("covering-when");
    Rml::Shutdown();
    Rml::SetRenderInterface(nullptr);
}

TEST_CASE("Width fit: the scale that fits windows into a region's width [ui][window-placement]")
{
    using UI::Placement::WidthFit::Fit;
    CHECK(Fit(1024.f, 1216.f) == doctest::Approx(1024.f / 1216.f));
    CHECK(Fit(1024.f, 1024.f) == doctest::Approx(1.f));
    CHECK(Fit(1024.f, 1024.4f) == doctest::Approx(1.f));
    CHECK(Fit(1024.f, 600.f) == doctest::Approx(1.f));
    // A region not laid out yet has no width to fit to.
    CHECK(Fit(0.f, 600.f) == doctest::Approx(1.f));
}

// A row of four docked windows at a small window size runs past the screen's edge; a dock marked
// data-fits-width draws them by the share of the width they lack, and the stricter of that and its
// height fit wins. Unmarked regions and the bundled themes keep their scale.
TEST_CASE("A region marked data-fits-width fits its windows to its width [ui][window-placement]")
{
    NullRenderer renderer;
    Rml::SetRenderInterface(&renderer);
    REQUIRE(Rml::Initialise());
    constexpr float Scale = 1.6f;
    constexpr float Width = 1024.f;
    auto* context = Rml::CreateContext("width-fit", {1024, 768});
    REQUIRE(context != nullptr);
    for (const char* theme : {"legacy", "modern", "classic"})
    {
        CAPTURE(theme);
        auto* document = context->LoadDocumentFromMemory(WorkspaceFor(theme));
        REQUIRE(document != nullptr);
        Rml::ElementList regions;
        document->QuerySelectorAll(regions, ".region");
        for (Rml::Element* region : regions)
            CHECK_FALSE(region->HasAttribute("data-fits-width"));
        for (const char* window : {"character", "inventory", "storage", "npc_shop"})
            Open(document, window, Scale);
        document->UpdateDocument();
        std::unordered_map<Rml::Element*, float> fits;
        CHECK_FALSE(UI::Placement::WidthFit::Apply(regions, fits));
        CHECK(fits.empty());

        Rml::ElementList docks;
        document->QuerySelectorAll(docks, ".dock-right");
        REQUIRE(docks.size() == 1);
        Rml::Element* dock = docks[0];
        dock->SetAttribute("data-fits-width", "");
        const float wanted = 4.f * 190.f * Scale;
        CHECK(UI::Placement::WidthFit::OfRegion(*dock) == doctest::Approx(Width / wanted));
        REQUIRE(UI::Placement::WidthFit::Apply(regions, fits));
        CHECK(fits.at(dock) == doctest::Approx(Width / wanted));

        // Both fits: a stricter height fit stays, a looser one gives way.
        fits[dock] = 0.5f;
        UI::Placement::WidthFit::Apply(regions, fits);
        CHECK(fits.at(dock) == doctest::Approx(0.5f));
        fits[dock] = 0.95f;
        UI::Placement::WidthFit::Apply(regions, fits);
        CHECK(fits.at(dock) == doctest::Approx(Width / wanted));

        // Margins keep their size: the windows share what is left beside them.
        Slot(document, "storage")->SetProperty(Rml::PropertyId::MarginLeft, Rml::Property(24.f, Rml::Unit::PX));
        document->UpdateDocument();
        CHECK(UI::Placement::WidthFit::OfRegion(*dock) == doctest::Approx((Width - 24.f) / wanted));

        // A covered window takes no room in the row.
        Slot(document, "inventory_extension")->SetAttribute("data-over", "storage");
        Open(document, "inventory_extension", Scale);
        Rml::ElementList slots;
        document->QuerySelectorAll(slots, ".slot");
        UI::Placement::Covering::Apply(slots);
        document->UpdateDocument();
        CHECK(UI::Placement::WidthFit::OfRegion(*dock) == doctest::Approx(Width / wanted));

        // Three windows fit: no fit.
        Slot(document, "npc_shop")->SetClass("open", false);
        document->UpdateDocument();
        CHECK(UI::Placement::WidthFit::OfRegion(*dock) == doctest::Approx(1.f));

        context->UnloadDocument(document);
        context->Update();
    }
    Rml::RemoveContext("width-fit");
    Rml::Shutdown();
    Rml::SetRenderInterface(nullptr);
}
