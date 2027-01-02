#pragma once

namespace Data::Config
{
// The highest effect level (the option window's five cells, 0 to 4): everything is drawn.
inline constexpr int MaxRenderLevel = 4;

// The option window's switches the game acts on, for the session. Auto attack, whisper sound and slide help come from
// the server with the key configuration and go back with it; the effect level and the all-effects switch start with
// everything drawn. The option window shows and changes them, the game reads them; the benchmark and the developer
// console's effect switch set the all-effects switch too.
struct PlayOptions
{
    bool autoAttack = true;
    bool whisperSound = false;
    bool slideHelp = true;
    int renderLevel = MaxRenderLevel;
    bool renderAllEffects = true;
};

// The session's options.
PlayOptions& CurrentPlayOptions();
} // namespace Data::Config
