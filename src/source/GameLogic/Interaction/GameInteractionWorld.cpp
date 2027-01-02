#include "stdafx.h"
#include "GameLogic/Interaction/Interaction.h"

#include "Engine/Object/ZzzCharacter.h"
#include "Engine/Object/ZzzInterface.h"
#include "Engine/Object/ZzzObject.h"

namespace GameLogic::Interaction
{
namespace
{
BusyQuery g_busyQuery = nullptr;

float GroundDistance(const OBJECT& from, const OBJECT& to)
{
    vec3_t direction;
    VectorSubtract(to.Position, from.Position, direction);
    direction[2] = 0.f;
    return VectorLength(direction);
}

class GameInteractionWorld final : public Interactions::World
{
public:
    std::optional<Thing> NearestNpc(float reach) const override
    {
        std::optional<Thing> nearest;
        for (int i = 0; i < MAX_CHARACTERS_CLIENT; ++i)
        {
            OBJECT& o = CharactersClient[i].Object;
            // An NPC hidden by an event (Crywolf's) is no one to talk to.
            if (!o.Live || o.Kind != KIND_NPC || o.m_BuffMap.isBuff(eBuff_CrywolfNPCHide))
                continue;
            const float distance = GroundDistance(Hero->Object, o);
            if (distance <= reach && (!nearest || distance < nearest->distance))
                nearest = Thing{Kind::Talk, i, distance};
        }
        return nearest;
    }

    std::optional<Thing> NearestItem(float reach) const override
    {
        std::optional<Thing> nearest;
        for (int i = 0; i < MAX_ITEMS; ++i)
        {
            const OBJECT& o = ::Items[i].Object;
            if (!o.Live || !o.Visible)
                continue;
            const float distance = GroundDistance(Hero->Object, o);
            if (distance <= reach && (!nearest || distance < nearest->distance))
                nearest = Thing{Kind::PickUp, i, distance};
        }
        return nearest;
    }

    bool CanAct() const override
    {
        // As a click on an NPC or an item: not while the windows hold the hero's hands.
        return Hero != nullptr && Hero->Object.Live && (g_busyQuery == nullptr || !g_busyQuery());
    }

    void Talk(int npcIndex) override
    {
        HeroTalkTo(npcIndex);
    }

    void PickUp(int itemIndex) override
    {
        HeroPickUp(itemIndex);
    }
};
} // namespace

void SetBusyQuery(BusyQuery query)
{
    g_busyQuery = query;
}

Interactions& Interact()
{
    static GameInteractionWorld world;
    static Interactions interactions(world);
    return interactions;
}
} // namespace GameLogic::Interaction
