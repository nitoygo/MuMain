// The notice ticker at the top of the screen: the help lines and the server's notices share one band.

#include "stdafx.h"

#include "doctest.h"

#include "../data/MovementTestScopes.h"
#include "RmlLayoutFixture.h"
#include "Engine/AI/ZzzAI.h"
#include "Scenes/SceneCore.h"
#include "UI/HUD/SlideTicker.h"
#include "Core/Scaling/UITransform.h"

#include <string>

extern unsigned int WindowWidth;
extern unsigned int WindowHeight;

namespace
{
constexpr int HelpType = 1;   // AddSlide's type of the client's own help lines
constexpr int NoticeType = 4; // AddSlide's type of OpenMU's /slidenotice (packet type 14)
constexpr float ServerDefaultSpeed = 0.f;
constexpr DWORD White = 0xFFFFFFFF;
constexpr int FadeFrames = 10;      // more than the band needs to fade in or out
constexpr int CrossingFrames = 400; // more than a line needs to cross the screen

// A ticker in the main scene with the pointer in the middle of the window, one reference frame per step.
struct TickerScreen
{
    AnimationFactor frame{1.f};
    EGameScene previousScene = SceneFlag;
    unsigned int previousWidth = WindowWidth;
    unsigned int previousHeight = WindowHeight;
    float previousPointerY = g_fWindowMouseY;
    UI::HUD::SlideTicker ticker;

    TickerScreen(int width, int height)
    {
        WindowWidth = width;
        WindowHeight = height;
        g_fWindowMouseY = height / 2.f;
        SceneFlag = LOG_IN_SCENE; // Init() in the main scene would ask the options for a help line
        ticker.Init();
        SceneFlag = MAIN_SCENE;
    }

    ~TickerScreen()
    {
        SceneFlag = previousScene;
        WindowWidth = previousWidth;
        WindowHeight = previousHeight;
        g_fWindowMouseY = previousPointerY;
    }

    void Add(int type, const wchar_t* text)
    {
        ticker.AddSlide(1, 0, text, type, ServerDefaultSpeed, White);
    }

    // One frame, as CSlideWindow::Update() runs it.
    UI::HUD::SlideDisplay Step()
    {
        const UI::Scaling::ScopedScreenStretch screen(static_cast<int>(WindowWidth), static_cast<int>(WindowHeight));
        ticker.ManageSlide();
        return ticker.Display();
    }

    // Whether `text` shows within `frames` frames.
    bool Shows(const std::wstring& text, int frames)
    {
        for (int i = 0; i < frames; ++i)
        {
            const UI::HUD::SlideDisplay line = Step();
            if (line.shown && text == line.text)
                return true;
        }
        return false;
    }

    // How far a notice scrolls per frame at full speed, in reference px.
    float NoticeSpeed()
    {
        Add(NoticeType, L"Server restart");
        REQUIRE(Shows(L"Server restart", FadeFrames));
        for (int i = 0; i < FadeFrames; ++i)
            Step(); // the line starts at rest and speeds up
        const float start = Step().x;
        return start - Step().x;
    }
};
} // namespace

TEST_CASE("A server notice shows in the ticker [ui][slide-ticker]")
{
    TickerScreen screen(1920, 1080);

    screen.Add(NoticeType, L"Server restart");

    CHECK(screen.Shows(L"Server restart", FadeFrames));
}

TEST_CASE("A server notice takes the ticker from a help line [ui][slide-ticker]")
{
    TickerScreen screen(1920, 1080);
    screen.Add(HelpType, L"Help line");
    REQUIRE(screen.Shows(L"Help line", FadeFrames));

    screen.Add(NoticeType, L"Server restart");

    CHECK(screen.Shows(L"Server restart", 2 * FadeFrames));
}

TEST_CASE("Two server notices scroll one after the other [ui][slide-ticker]")
{
    TickerScreen screen(1920, 1080);

    screen.Add(NoticeType, L"First notice");
    screen.Add(NoticeType, L"Second notice");

    REQUIRE(screen.Shows(L"First notice", FadeFrames));
    CHECK(screen.Shows(L"Second notice", CrossingFrames));
}

TEST_CASE("Help lines go on after a server notice [ui][slide-ticker]")
{
    TickerScreen screen(1920, 1080);
    screen.Add(NoticeType, L"Server restart");
    REQUIRE(screen.Shows(L"Server restart", FadeFrames));

    screen.Add(HelpType, L"Help line");

    CHECK(screen.Shows(L"Help line", CrossingFrames));
}

TEST_CASE("A ticker line comes in at the right edge of the window [ui][slide-ticker]")
{
    struct Model
    {
        float rootScale = 1.f;
        float scaleX = 1.f;
        float textPx = 16.f;
        float textX = REFERENCE_WIDTH; // where a line starts
        float zero = 0.f;
        bool shown = true;
        Rml::String color = "white";
        Rml::String text = "Server restart";
    };

    for (const Rml::Vector2i window : {Rml::Vector2i{1024, 768}, Rml::Vector2i{1920, 1080}})
    {
        for (const std::string theme : {"classic", "legacy", "modern"})
        {
            CAPTURE(window.x);
            CAPTURE(theme);
            UI::Tests::RmlLayoutFixture fixture;
            fixture.Configure(window, 100);
            const UI::Scaling::Transform screen = UI::Scaling::ScreenOverlayTransform(window.x, window.y);
            Model model;
            model.rootScale = screen.scaleY;
            model.scaleX = screen.scaleX;
            Rml::DataModelConstructor constructor = fixture.context->CreateDataModel("slide_notice");
            REQUIRE(constructor);
            constructor.Bind("root_scale", &model.rootScale);
            constructor.Bind("scale_x", &model.scaleX);
            constructor.Bind("text_px", &model.textPx);
            constructor.Bind("text_x", &model.textX);
            constructor.Bind("text_top", &model.zero);
            constructor.Bind("band_top", &model.zero);
            constructor.Bind("band_height", &model.zero);
            constructor.Bind("shown", &model.shown);
            constructor.Bind("band_color", &model.color);
            constructor.Bind("text_color", &model.color);
            constructor.Bind("text", &model.text);
            Rml::ElementDocument* document =
                fixture.LoadMarkup(UI::Tests::AssetMarkup(theme, "slide_notice", true));
            Rml::Element* line = document->GetElementById("slide_text");
            REQUIRE(line != nullptr);

            CHECK(line->GetAbsoluteOffset(Rml::BoxArea::Border).x == doctest::Approx(window.x));

            fixture.context->UnloadDocument(document);
            fixture.Refresh();
        }
    }
}

TEST_CASE("The ticker crosses the screen in the same time in every window size [ui][slide-ticker]")
{
    constexpr float DefaultSpeed = 2.5f; // what the speed 0 of a server notice stands for

    CHECK(TickerScreen(640, 480).NoticeSpeed() == doctest::Approx(DefaultSpeed));
    CHECK(TickerScreen(1280, 720).NoticeSpeed() == doctest::Approx(DefaultSpeed));
    CHECK(TickerScreen(1920, 1080).NoticeSpeed() == doctest::Approx(DefaultSpeed));
}
