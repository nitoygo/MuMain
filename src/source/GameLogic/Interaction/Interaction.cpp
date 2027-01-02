#include "GameLogic/Interaction/Interaction.h"

namespace GameLogic::Interaction
{
std::optional<Thing> Interactions::Nearest() const
{
    if (!m_world.CanAct())
        return std::nullopt;
    const std::optional<Thing> npc = m_world.NearestNpc(NpcReach);
    const std::optional<Thing> item = m_world.NearestItem(ItemReach);
    if (!npc)
        return item;
    if (!item)
        return npc;
    // A tie goes to the item: it is what lies at the hero's feet.
    return item->distance <= npc->distance ? item : npc;
}

bool Interactions::Act()
{
    const std::optional<Thing> thing = Nearest();
    if (!thing)
        return false;
    if (thing->kind == Kind::Talk)
        m_world.Talk(thing->index);
    else
        m_world.PickUp(thing->index);
    return true;
}
} // namespace GameLogic::Interaction
