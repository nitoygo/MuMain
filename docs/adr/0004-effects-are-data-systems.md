# ADR 0004: Effects Are Data Systems

**Status:** Accepted

**Date:** 2026-12-23

## Context

Every visual effect of the client is C++. A skill's look is spread over the skill, monster, map and network code,
which calls `CreateEffect`, `CreateParticle`, `CreateJoint` and `CreateSprite`; each of those runs a `case` in the
create, move and draw switches of its own kind. The effect catalogue already names every type and holds the
creation values of some effects, and the effect registry runs a few behaviours by name, but behaviour, timing and
what a skill shows stay code: thousands of places, with numbers whose meaning (frames, bones, SubTypes) lives only
in the code around them.

A new effect, a ported one or a change to an old one therefore needs C++ in several files and a rebuild, and the
four kinds (effect, particle, joint, sprite) force each idea into one kind's switch.

## Decision

- An effect is a **system** asset in `Data/Effects/Systems/`: emitters made of stage modules (spawn, initialize,
  update, events) and renderers (mesh, billboard, ribbon, decal, light, sound), with typed parameters, as in
  Niagara or VFX Graph. The four kinds become renderers.
- **Cues** (`Data/Effects/Cues.json`) say which systems a game event plays: a skill's cast, travel and hit, a
  monster's attack. Skill and monster data stay about rules.
- Data has no unitless numbers (durations in reference frames or seconds, rates per frame or second) and no legacy
  codes: names, asset paths, bone names or attach points, named variants and parameters. The `MODEL_*`/`BITMAP_*`
  numbers survive only as catalogue aliases for code not yet moved.
- Modules and renderers are C++ units with a typed schema, listed in one place; the schema drives validation,
  the editor and the reference docs. Behaviour no module expresses stays C++ as a named **hook**; game state is
  only ever changed by hooks.
- Systems simulate in the update and only describe draws, through the existing effect and model draw
  descriptions ([ADR 0003](0003-draw-does-not-change-game-state.md)); timing follows
  [ADR 0001](0001-preserve-25-fps-reference-timing.md).
- Randomness goes through a stream the system owns. It is the shared game stream while code moves over, and a
  per-instance seeded stream afterwards.
- The **effect ledger** (`tests/effects/ledger/EffectLedger.tsv`) lists every effect place of the C++ with its
  status; a static test fails when a place leaves the code without naming its replacement.
- Moving a type or cue keeps what the player sees ([ADR 0002](0002-preserve-upstream-behavior-and-ancestry.md)):
  lifetime and draw recordings stay unchanged, or the difference is accepted in its own commit that names what
  changed and why.

## Consequences

- A new or ported effect is files: a system and a cue row, previewed and reloaded without a build. Forks add or
  replace effects through the override folder.
- The ledger shows at all times how much is still C++, and no place is lost in the move.
- The runtime is new code: a module interpreter over arrays of element fields. It must cost no more than the
  switches it replaces, measured per change.
- Until a type moves, its C++ keeps running untouched; both paths live side by side.
- Some old behaviour depends on the order of random rolls or float evaluation; moved effects may differ there,
  and only in a reviewed commit that says so.

The full design is in [effect system](../effect-system.md).
