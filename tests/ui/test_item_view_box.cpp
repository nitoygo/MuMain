// Where an item view is measured (UI::Items::ShownItemViewBox()): through its parent, so a window scaled
// while its view was hidden is read at its new scale; as before wherever that makes no difference.
#include "stdafx.h"

#include <doctest.h>

#include "UI/Inventory/ItemViewBox.h"
#include "UI/RmlBridge/RmlElementBox.h"

#include <RmlUi/Core.h>

#include <string>

namespace
{
struct NullRenderer : Rml::RenderInterface
{
    Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex>, Rml::Span<const int>) override { return 1; }
    void RenderGeometry(Rml::CompiledGeometryHandle, Rml::Vector2f, Rml::TextureHandle) override {}
    void ReleaseGeometry(Rml::CompiledGeometryHandle) override {}
    Rml::TextureHandle LoadTexture(Rml::Vector2i&, const Rml::String&) override { return 0; }
    Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte>, Rml::Vector2i) override { return 1; }
    void ReleaseTexture(Rml::TextureHandle) override {}
    void EnableScissorRegion(bool) override {}
    void SetScissorRegion(Rml::Rectanglei) override {}
};

class Fixture
{
public:
    Fixture()
    {
        Rml::SetRenderInterface(&m_Renderer);
        REQUIRE(Rml::Initialise());
        context = Rml::CreateContext("item-view-box", {1920, 1080});
        REQUIRE(context != nullptr);
    }

    ~Fixture()
    {
        Rml::Shutdown();
        Rml::SetRenderInterface(nullptr);
    }

    // A 300 x 200 panel at (100, 40), its 100 x 50 item view at (10, 20) in it; `panel` and `view` are more
    // RCSS for each.
    Rml::ElementDocument* Show(const std::string& panel = "", const std::string& view = "")
    {
        const std::string markup = "<rml><head><style>\nbody { width: 100%; height: 100%; }\n"
                                   "#panel { position: absolute; left: 100px; top: 40px; width: 300px; height: 200px; "
                                   "transform-origin: left top; " + panel + " }\n"
                                   "#view { position: absolute; left: 10px; top: 20px; width: 100px; height: 50px; " +
                                   view + " }\n</style></head><body><div id=\"panel\"><div id=\"view\"/></div></body></rml>";
        Rml::ElementDocument* document = context->LoadDocumentFromMemory(markup);
        REQUIRE(document != nullptr);
        document->Show();
        context->Update();
        context->Render();
        return document;
    }

    Rml::Context* context = nullptr;

private:
    NullRenderer m_Renderer;
};
} // namespace

TEST_CASE("an item view is measured with its window's new scale before it is drawn again [ui][item-view]")
{
    Fixture fixture;
    Rml::ElementDocument* document = fixture.Show();
    Rml::Element* panel = document->GetElementById("panel");
    Rml::Element* view = document->GetElementById("view");

    // The window gets a scale while its item view, without a frame yet, is hidden: the window is drawn,
    // the view is not.
    panel->SetProperty("transform", "scale(2)");
    view->SetProperty("visibility", "hidden");
    fixture.context->Update();
    fixture.context->Render();

    Rml::Vector2f offset;
    Rml::Vector2f size;
    REQUIRE(UI::Items::ShownItemViewBox(*view, offset, size));
    CHECK(offset.x == doctest::Approx(120.f));
    CHECK(offset.y == doctest::Approx(80.f));
    CHECK(size.x == doctest::Approx(200.f));
    CHECK(size.y == doctest::Approx(100.f));
    // Measured through itself, it is still read at the size it was last drawn at.
    REQUIRE(UI::RmlBridge::DrawnContentBox(*view, offset, size));
    CHECK(size.x == doctest::Approx(100.f));

    // A window not shown yet has drawn nothing at its scale.
    document->Hide();
    CHECK_FALSE(UI::Items::ShownItemViewBox(*view, offset, size));
}

TEST_CASE("an item view drawn with its window is measured as before [ui][item-view]")
{
    for (const char* panel : {"", "transform: scale(1.5);"})
    {
        CAPTURE(panel);
        Fixture fixture;
        Rml::ElementDocument* document = fixture.Show(panel);
        Rml::Element* view = document->GetElementById("view");
        Rml::Vector2f shownOffset;
        Rml::Vector2f shownSize;
        Rml::Vector2f drawnOffset;
        Rml::Vector2f drawnSize;
        REQUIRE(UI::Items::ShownItemViewBox(*view, shownOffset, shownSize));
        REQUIRE(UI::RmlBridge::DrawnContentBox(*view, drawnOffset, drawnSize));
        CHECK(shownOffset.x == doctest::Approx(drawnOffset.x));
        CHECK(shownOffset.y == doctest::Approx(drawnOffset.y));
        CHECK(shownSize.x == doctest::Approx(drawnSize.x));
        CHECK(shownSize.y == doctest::Approx(drawnSize.y));
    }
}

TEST_CASE("an item view in a hidden window without a transform is measured as before [ui][item-view]")
{
    Fixture fixture;
    Rml::ElementDocument* document = fixture.Show();
    Rml::Element* view = document->GetElementById("view");
    document->Hide();
    Rml::Vector2f offset;
    Rml::Vector2f size;
    REQUIRE(UI::Items::ShownItemViewBox(*view, offset, size));
    CHECK(offset.x == doctest::Approx(110.f));
    CHECK(offset.y == doctest::Approx(60.f));
    CHECK(size.x == doctest::Approx(100.f));
}

TEST_CASE("an item view with a transform of its own is measured through itself [ui][item-view]")
{
    Fixture fixture;
    Rml::ElementDocument* document = fixture.Show("", "transform-origin: left top; transform: scale(0.5);");
    Rml::Element* view = document->GetElementById("view");
    Rml::Vector2f offset;
    Rml::Vector2f size;
    REQUIRE(UI::Items::ShownItemViewBox(*view, offset, size));
    CHECK(size.x == doctest::Approx(50.f));
    CHECK(size.y == doctest::Approx(25.f));
}
