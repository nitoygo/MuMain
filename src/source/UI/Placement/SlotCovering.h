#pragma once

#include <RmlUi/Core/Types.h>

#include <string_view>

// Space sharing between workspace slots: a slot's data-over names a window its window opens in place
// of, like a second page of it. While both are open the window under it stays open (no closing
// process runs), but its slot collapses like a closed one, so the window over it stands where it
// stood, and its document waits out of sight. A slot's data-over-when lists windows of which one
// must be open too; without it the rule always applies (window-placement.md, section 7).
namespace UI::Placement::Covering
{
// After the open slots are sized: collapses every open slot an open slot's data-over names and marks
// it with the class "covered"; clears the mark on all others. A covered slot covers nothing: in a
// chain the slot nothing is over decides, and of two slots over each other the first one covers.
void Apply(const Rml::ElementList& slots);

// Whether the last Apply() covered `slot`: it covers no world and its window goes out of sight.
[[nodiscard]] bool IsCovered(const Rml::Element& slot);

// Whether the slot of `window` (its data-window name) in `workspace` is covered (IsCovered()); false
// when the workspace has no such slot.
[[nodiscard]] bool IsWindowCovered(Rml::Element& workspace, std::string_view window);

// Where a covered window's document goes on a screen `screenWidth` pixels wide: far past its left
// edge, where nothing draws or hits it.
[[nodiscard]] Rml::Vector2f OutOfSight(float screenWidth);
} // namespace UI::Placement::Covering
