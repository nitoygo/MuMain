// GameLogic::Interaction: the one button that acts on whatever is nearest the hero, talking to an NPC
// or picking up an item.
#include "doctest.h"

#include "GameLogic/Interaction/Interaction.h"

#include <optional>
#include <string>
#include <vector>

using GameLogic::Interaction::Interactions;
using GameLogic::Interaction::Kind;
using GameLogic::Interaction::Thing;

namespace
{
struct FakeWorld final : Interactions::World
{
    std::optional<Thing> npc;
    std::optional<Thing> item;
    bool canAct = true;
    mutable std::vector<float> reaches;
    std::vector<std::string> calls;

    std::optional<Thing> NearestNpc(float reach) const override
    {
        reaches.push_back(reach);
        return npc && npc->distance <= reach ? npc : std::nullopt;
    }
    std::optional<Thing> NearestItem(float reach) const override
    {
        reaches.push_back(reach);
        return item && item->distance <= reach ? item : std::nullopt;
    }
    bool CanAct() const override
    {
        return canAct;
    }
    void Talk(int npcIndex) override
    {
        calls.push_back("talk " + std::to_string(npcIndex));
    }
    void PickUp(int itemIndex) override
    {
        calls.push_back("pick up " + std::to_string(itemIndex));
    }
};
} // namespace

TEST_CASE("Interact acts on the nearer of the nearest NPC and the nearest item")
{
    FakeWorld world;
    Interactions interactions(world);
    CHECK_FALSE(interactions.Nearest());
    CHECK_FALSE(interactions.Act());
    CHECK(world.calls.empty());

    world.npc = Thing{Kind::Talk, 4, 250.f};
    CHECK(interactions.Nearest() == world.npc);
    world.item = Thing{Kind::PickUp, 9, 120.f};
    CHECK(interactions.Nearest() == world.item);
    CHECK(interactions.Act());
    world.item->distance = 280.f;
    CHECK(interactions.Act());
    CHECK(world.calls == std::vector<std::string>{"pick up 9", "talk 4"});

    // A tie goes to the item at the hero's feet.
    world.item->distance = 250.f;
    CHECK(interactions.Nearest() == world.item);
}

TEST_CASE("Interact reaches farther for an NPC than for an item, and waits while the hero cannot act")
{
    FakeWorld world;
    Interactions interactions(world);
    world.npc = Thing{Kind::Talk, 4, 450.f};
    world.item = Thing{Kind::PickUp, 9, 350.f};
    CHECK(interactions.Nearest() == world.npc);
    CHECK(Interactions::NpcReach > Interactions::ItemReach);

    world.canAct = false;
    world.reaches.clear();
    CHECK_FALSE(interactions.Nearest());
    CHECK_FALSE(interactions.Act());
    CHECK(world.reaches.empty());
}
