#include "UI/Placement/RegionWidthFit.h"

#include "UI/Placement/SlotCovering.h"

#include <RmlUi/Core/Element.h>

namespace UI::Placement::WidthFit
{
float Fit(float available, float wanted)
{
    if (available <= 0.f || wanted <= available + 0.5f)
        return 1.f;
    return available / wanted;
}

float OfRegion(Rml::Element& region)
{
    float wanted = 0.f;
    float margins = 0.f;
    for (int i = 0; i < region.GetNumChildren(); ++i)
    {
        Rml::Element* slot = region.GetChild(i);
        // A covered slot is collapsed: its box is the one it had before and takes no room.
        if (slot == nullptr || !slot->IsClassSet("open") || Covering::IsCovered(*slot))
            continue;
        const float border = slot->GetBox().GetSize(Rml::BoxArea::Border).x;
        wanted += border;
        margins += slot->GetBox().GetSize(Rml::BoxArea::Margin).x - border;
    }
    return Fit(region.GetBox().GetSize(Rml::BoxArea::Content).x - margins, wanted);
}

bool Apply(const Rml::ElementList& regions, std::unordered_map<Rml::Element*, float>& fits)
{
    bool changed = false;
    for (Rml::Element* region : regions)
    {
        if (!region->HasAttribute("data-fits-width"))
            continue;
        const float fit = OfRegion(*region);
        if (fit >= 1.f)
            continue;
        const auto [it, added] = fits.try_emplace(region, fit);
        if (!added && fit < it->second)
            it->second = fit;
        changed = true;
    }
    return changed;
}
} // namespace UI::Placement::WidthFit
