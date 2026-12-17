#pragma once

#include <RmlUi/Core/Types.h>

#include <unordered_map>

// Width fit of workspace regions: a region marked data-fits-width whose open windows, side by side,
// are wider than the region draws them smaller by the share of the width they lack, the way a
// region capped by max-height fits them to its height (window-placement.md, section 6).
namespace UI::Placement::WidthFit
{
// The scale that fits `wanted` pixels of windows into `available` ones: below 1 only when they are
// wider (half a pixel of slack for rounding), 1 otherwise and while the region has no width yet.
[[nodiscard]] float Fit(float available, float wanted);

// Fit() of a laid-out region: its open, uncovered slots' border boxes side by side against its
// content width less those slots' margins, which keep their size.
[[nodiscard]] float OfRegion(Rml::Element& region);

// For every region marked data-fits-width that is too narrow for its windows, keeps the stricter of
// its fit in `fits` (the height fit) and OfRegion(). True when a fit changed.
bool Apply(const Rml::ElementList& regions, std::unordered_map<Rml::Element*, float>& fits);
} // namespace UI::Placement::WidthFit
