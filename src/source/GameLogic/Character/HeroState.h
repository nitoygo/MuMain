#pragma once

#include "Engine/Object/w_CharacterInfo.h"

#include <list>

// The hero, the player's own character, as the windows see it: what they read about it, and the few changes they ask
// of it, each a named function instead of a write to its fields. Reads answer as the hero's fields did (no hero: call
// Exists first, as the code that read the fields checked Hero for null).
namespace GameLogic::HeroState
{
// There is a hero (none before a character is chosen).
[[nodiscard]] bool Exists();
// This character is the hero.
[[nodiscard]] bool Is(const CHARACTER* character);

[[nodiscard]] const wchar_t* Name();
[[nodiscard]] CLASS_TYPE Class();
// The class it started as (Class() less its steps), and whether it is a master-level class.
[[nodiscard]] CLASS_TYPE BaseClass();
[[nodiscard]] bool IsMasterLevel();
[[nodiscard]] CLASS_SKIN_INDEX SkinIndex();
// Its key in the server's view, as other players' keys.
[[nodiscard]] short Key();

// Where it stands: its tile, and its world position and scale.
[[nodiscard]] int PositionX();
[[nodiscard]] int PositionY();
[[nodiscard]] const vec3_t& Position();
[[nodiscard]] float Scale();
[[nodiscard]] int CurrentAction();
// Its object, read-only, for the game's queries that take one (GameLogic::Buffs).
[[nodiscard]] const OBJECT& Object();

[[nodiscard]] bool HasBuff(eBuffState buff);
// The first of these buffs it has, eBuffNone if none.
[[nodiscard]] eBuffState FirstBuffOf(const std::list<eBuffState>& buffs);

[[nodiscard]] bool InSafeZone();
[[nodiscard]] bool IsDead();
[[nodiscard]] bool IsMoving();
// Changed into a monster by a transformation ring.
[[nodiscard]] bool IsTransformed();
[[nodiscard]] BYTE PkLevel();
// The part drawn over it: a castle siege team mark or the Wizard's Ring's lion (PARTS_*).
[[nodiscard]] BYTE EtcPart();

[[nodiscard]] BYTE GuildStatus();
// Its guild's entry in GuildMark, -1 without a guild.
[[nodiscard]] short GuildMarkIndex();
// The castle siege skill chosen in the siege window, and the kills that pay for it.
[[nodiscard]] BYTE GuildSkill();
[[nodiscard]] BYTE GuildMasterKillCount();
[[nodiscard]] BYTE GensInfluence();
[[nodiscard]] BYTE GensRanking();

// The skill slot (CharacterAttribute->Skill index) it uses now.
[[nodiscard]] BYTE CurrentSkill();
// It finished the combo quest, which opens the combo.
[[nodiscard]] bool HasCombo();
// The Illusion Temple skill chosen, and whether its request waits for the server's answer.
[[nodiscard]] WORD CursedTempleSkill();
[[nodiscard]] bool IsCursedTempleSkillPending();

// A pet follows it (the Dark Lord's raven).
[[nodiscard]] bool HasPet();
[[nodiscard]] const PET_INFO* EquippedPetInfo(int petType);
// Works out the equipped pet's stats from its level (giPetManager::CalcPetInfo) and returns them.
const PET_INFO* CalculatePetInfo(int petType);
// Its drawn equipment.
[[nodiscard]] const PART_t& Helper();
[[nodiscard]] const PART_t& Wing();
[[nodiscard]] const PART_t& Weapon(int hand);
[[nodiscard]] const PART_t& BodyPart(int part);

// What the windows change about the hero.
void SetCurrentSkill(int skill);
void SetGuildSkill(int skill);
void SetGensInfluence(int influence);
void SetEtcPart(int part);
// The Fenrir's colour, kept in the helper part's excellent flags.
void SetHelperExcellentFlags(int flags);
// Turns it to face this angle, in degrees about the vertical.
void SetFacing(float degrees);
void SelectNextCursedTempleSkill();
void SelectPreviousCursedTempleSkill();
void SetCursedTempleSkillPending(bool pending);
// Its drawn weapon and armour levels follow its equipment, and the full set's glow with them.
void SyncEquipmentLevels();
// Plays this action (PLAYER_*), and asks the server to show an action (AT_*) to the others, facing as it faces.
void PlayAction(int action);
void RequestAction(int action);
// Picks up the dropped item where it stands, without walking to it (the pick-up key's item in reach).
void PickUpInReach(int itemIndex);
} // namespace GameLogic::HeroState
