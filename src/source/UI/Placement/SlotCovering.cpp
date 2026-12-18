#include "UI/Placement/SlotCovering.h"

#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/Property.h>

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

namespace UI::Placement::Covering
{
namespace
{
constexpr const char* CoveredClass = "covered";

// The slot of `window` if it is open, or null.
Rml::Element* OpenSlot(const Rml::ElementList& slots, const std::string& window)
{
    const auto it = std::find_if(slots.begin(), slots.end(), [&window](Rml::Element* slot)
                                 { return slot->GetAttribute<Rml::String>("data-window", "") == window; });
    return it != slots.end() && (*it)->IsClassSet("open") ? *it : nullptr;
}

// Whether one of the windows a slot's data-over-when lists is open; true without the attribute.
bool ConditionHolds(const Rml::Element* slot, const Rml::ElementList& slots)
{
    const Rml::String when = slot->GetAttribute<Rml::String>("data-over-when", "");
    if (when.empty())
        return true;
    std::istringstream names(when);
    for (std::string name; names >> name;)
        if (OpenSlot(slots, name) != nullptr)
            return true;
    return false;
}

// The open slot an open slot's data-over names, or null.
Rml::Element* SlotUnder(const Rml::Element* slot, const Rml::ElementList& slots)
{
    const Rml::String over = slot->GetAttribute<Rml::String>("data-over", "");
    if (over.empty() || !slot->IsClassSet("open") || !ConditionHolds(slot, slots))
        return nullptr;
    Rml::Element* under = OpenSlot(slots, over);
    return under != slot ? under : nullptr;
}
} // namespace

void Apply(const Rml::ElementList& slots)
{
    for (Rml::Element* slot : slots)
    {
        slot->SetClass(CoveredClass, false);
        slot->RemoveProperty(Rml::PropertyId::Display);
    }
    struct Pair
    {
        Rml::Element* over;
        Rml::Element* under;
    };
    std::vector<Pair> pairs;
    for (Rml::Element* slot : slots)
        if (Rml::Element* under = SlotUnder(slot, slots))
            pairs.push_back({slot, under});
    const auto cover = [](Rml::Element* under)
    {
        // Collapsed like a closed slot, so its margins leave no gap in the row either.
        under->SetClass(CoveredClass, true);
        under->SetProperty(Rml::PropertyId::Display, Rml::Property(Rml::Style::Display::None));
    };
    const auto named = [&pairs](const Rml::Element* slot)
    { return std::any_of(pairs.begin(), pairs.end(), [slot](const Pair& pair) { return pair.under == slot; }); };
    // A covered window covers nothing. Windows nothing is over cover first, so in a chain the top
    // one decides; slots over each other in a loop then go in document order.
    for (const Pair& pair : pairs)
        if (!named(pair.over))
            cover(pair.under);
    for (const Pair& pair : pairs)
        if (!IsCovered(*pair.over) && !IsCovered(*pair.under))
            cover(pair.under);
}

bool IsCovered(const Rml::Element& slot)
{
    return slot.IsClassSet(CoveredClass);
}

bool IsWindowCovered(Rml::Element& workspace, std::string_view window)
{
    // Asked every frame: a walk of the tree, no element list or attribute copies.
    for (int i = 0; i < workspace.GetNumChildren(); ++i)
    {
        Rml::Element* child = workspace.GetChild(i);
        if (child->IsClassSet("slot"))
        {
            const Rml::Variant* name = child->GetAttribute("data-window");
            if (name != nullptr && name->GetType() == Rml::Variant::STRING &&
                std::string_view(name->GetReference<Rml::String>()) == window)
                return IsCovered(*child);
        }
        else if (IsWindowCovered(*child, window))
        {
            return true;
        }
    }
    return false;
}

Rml::Vector2f OutOfSight(float screenWidth)
{
    // A docked window is drawn at up to a few times its 190-unit width; four screens clear any of them.
    return {-4.f * screenWidth, 0.f};
}
} // namespace UI::Placement::Covering
