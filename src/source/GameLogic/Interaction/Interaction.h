#pragma once

#include <optional>

namespace GameLogic::Interaction
{
// What the Interact button would do.
enum class Kind
{
    Talk,   // walk to the NPC and talk to it
    PickUp, // walk to the dropped item and pick it up
};

// A thing near the hero the Interact button can act on.
struct Thing
{
    Kind kind = Kind::Talk;
    int index = -1;       // CharactersClient for an NPC, Items for an item
    float distance = 0.f; // from the hero, in world units
    bool operator==(const Thing&) const = default;
};

// One button that acts on whatever is nearest the hero, for controls without a pointer (a key, a gamepad
// or an on-screen button): talk to an NPC, pick up a dropped item. It does what a click on the NPC or the
// item does (HeroTalkTo, HeroPickUp). Gates need nothing: walking onto one uses it.
class Interactions
{
public:
    // The game as the interactions see it; GameInteractionWorld.cpp is the real one.
    class World
    {
    public:
        virtual ~World() = default;
        // The nearest live NPC or visible dropped item within `reach` world units of the hero.
        [[nodiscard]] virtual std::optional<Thing> NearestNpc(float reach) const = 0;
        [[nodiscard]] virtual std::optional<Thing> NearestItem(float reach) const = 0;
        // Whether the hero can act now: in the world, alive, holding no item, no shop or vault open.
        [[nodiscard]] virtual bool CanAct() const = 0;
        virtual void Talk(int npcIndex) = 0;
        virtual void PickUp(int itemIndex) = 0;
    };

    // How far the button looks, in world units (a tile is 100): an item as far as the item pick-up
    // key reaches, an NPC a little farther, as one across a counter or a fountain.
    static constexpr float ItemReach = 300.f;
    static constexpr float NpcReach = 500.f;

    explicit Interactions(World& world) : m_world(world) {}

    // What the button would act on now: the nearer of the nearest NPC and the nearest item; none
    // while the hero cannot act.
    [[nodiscard]] std::optional<Thing> Nearest() const;
    // Acts on it; false with nothing to act on.
    bool Act();

private:
    World& m_world;
};

// The hero's, on the game's world.
Interactions& Interact();

// Whether the windows hold the hero's hands now (an item on the cursor, a shop or vault open), so the game refuses
// what a click on an NPC or an item would do. The UI answers it, registered by the app; without one nothing does.
using BusyQuery = bool (*)();
void SetBusyQuery(BusyQuery query);
} // namespace GameLogic::Interaction
