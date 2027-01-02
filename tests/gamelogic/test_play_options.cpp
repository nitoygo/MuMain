// Data::Config::PlayOptions: the option window's switches the game reads, kept outside the window so the game reads
// them with any UI, and with none.
#include "stdafx.h"
#include "doctest.h"

#include "Data/GameConfig/PlayOptions.h"
#include "Scenes/MainScene.h"
#include "UI/Options/OptionUpdates.h"

namespace
{
// Puts the session's options back when it goes.
class PlayOptionsScope
{
public:
    PlayOptionsScope() : m_saved(Data::Config::CurrentPlayOptions()) {}
    ~PlayOptionsScope()
    {
        Data::Config::CurrentPlayOptions() = m_saved;
    }
    PlayOptionsScope(const PlayOptionsScope&) = delete;
    PlayOptionsScope& operator=(const PlayOptionsScope&) = delete;

private:
    Data::Config::PlayOptions m_saved;
};
} // namespace

TEST_CASE("the play options start as the option window started them [gamelogic][options]")
{
    const Data::Config::PlayOptions start;
    CHECK(start.autoAttack);
    CHECK_FALSE(start.whisperSound);
    CHECK(start.slideHelp);
    CHECK(start.renderLevel == Data::Config::MaxRenderLevel);
    CHECK(start.renderAllEffects);
}

TEST_CASE("the game draws full effects by the play options' all-effects switch [gamelogic][options]")
{
    PlayOptionsScope scope;
    Data::Config::CurrentPlayOptions().renderAllEffects = false;
    CHECK_FALSE(FullEffectsEnabled());
    Data::Config::CurrentPlayOptions().renderAllEffects = true;
    CHECK(FullEffectsEnabled());
}

TEST_CASE("the options the server saved for the character become the play options [gamelogic][options]")
{
    PlayOptionsScope scope;
    UI::Options::ApplySaved(false, true, false);
    const Data::Config::PlayOptions& options = Data::Config::CurrentPlayOptions();
    CHECK_FALSE(options.autoAttack);
    CHECK(options.whisperSound);
    CHECK_FALSE(options.slideHelp);
    CHECK(UI::Options::IsWhisperSoundOn());
}
