#pragma once

#ifdef _EDITOR

#include "Core/Utilities/FileStamp.h"

#include <chrono>

// The editor reloads the effect systems and cues when their files change on disk (docs/effect-system.md, "Running":
// reload), so an edit in a text editor shows in the game without a restart.
class EffectSystemsWatch
{
public:
    // How often the files are looked at: often enough to feel immediate, rarely enough to cost nothing.
    static constexpr std::chrono::milliseconds Interval{500};

    // Looks at the files once Interval has passed since the last look, and reloads when they changed. The first look
    // only notes them: the game loaded them already.
    void Update();

private:
    std::chrono::steady_clock::time_point m_lastLook{};
    Core::Files::FileStamp m_stamp;
    bool m_looked = false;
};

#endif // _EDITOR
