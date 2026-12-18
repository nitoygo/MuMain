#pragma once

// A button that shows the other five skill hotkeys. The hotkey row shows hotkeys 1-5 or 6-0, whichever set holds the
// current skill (CSkillList::Update()), and a keyboard has the keys of both; a HUD with room for one row and a
// pointer alone needs the button: it shows the other set until the current skill changes. A slot clicked there makes
// its skill current, whose set the row then shows by itself, so the flip ends with it.
// The button held down opens the skill list instead: the row's slots open it only from the current skill or an empty
// slot, which the shown five may not have. Only the timing and the state live here; CSkillList asks it every frame.
#include <cstdint>
#include <optional>
#include <string_view>

namespace UI::Skills
{
// How long the button is held down before it opens the skill list.
inline constexpr std::uint64_t HotkeySetFlipHoldMs = 500;

class HotkeySetFlip
{
public:
    // The button's click: shows the set other than `upperShown` (true = 6-0) while `currentSkill` stays current.
    void Toggle(int currentSkill, bool upperShown);
    // The set to show instead of the row's own (true = 6-0), or none: not flipped, or the current skill changed since
    // (which ends the flip).
    [[nodiscard]] std::optional<bool> ShownSet(int currentSkill);

    // The left button went down on the button.
    void Press(std::uint64_t nowMs);
    // The pointer left the button: its press no longer opens the list.
    void Leave();
    // Every frame: true once, when the press has been held for HotkeySetFlipHoldMs.
    [[nodiscard]] bool HeldToOpenList(std::uint64_t nowMs);
    // For the click that ends a press: false when that press opened the list, so the click must not also flip the
    // set.
    [[nodiscard]] bool TakeClick();

    // The button's event from the document (skill_set_flip): "press" and "leave" time the press (Press(), Leave());
    // "click" flips the set the row shows for `currentSkill` (`upperShown`: 6-0 shown) unless the press opened the
    // list. Without a current skill (no hero) a click only ends the press. Any other phase does nothing.
    void OnEvent(std::string_view phase, std::uint64_t nowMs, std::optional<int> currentSkill, bool upperShown);

private:
    // The current skill when the button was clicked, and the set it asked for.
    std::optional<int> m_flippedFor;
    bool m_upper = false;
    // The press on the button, and whether it has opened the list.
    std::optional<std::uint64_t> m_pressedAtMs;
    bool m_pressOpenedList = false;
};
} // namespace UI::Skills
