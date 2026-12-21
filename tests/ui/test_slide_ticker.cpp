// The notice ticker at the top of the screen: the help lines and the server's notices share one band.

#include "stdafx.h"

#include "doctest.h"

#include "../data/MovementTestScopes.h"
#include "Engine/AI/ZzzAI.h"
#include "Scenes/SceneCore.h"
#include "UI/HUD/SlideTicker.h"
#include "UI/Scaling/UITransform.h"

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
