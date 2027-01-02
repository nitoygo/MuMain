// Tests that GameLogic::HeroState answers from the hero's fields and changes them as the windows' writes did.

#include "stdafx.h"
#include "doctest.h"

#include "GameLogic/Character/HeroState.h"
#include "Guild/GuildTypes.h"
#include "../data/CharacterMachineScope.h"
#include "../data/HeroScope.h"

#include <cwchar>

namespace
{
constexpr short HeroKey = 1234;
constexpr int TileX = 130;
constexpr int TileY = 121;
constexpr BYTE SkillSlot = 7;
constexpr short GuildEntry = 3;
constexpr int OverByteSkill = 0x105;
constexpr float FacingDegrees = 112.5f;
constexpr BYTE RightWeaponLevel = 9;
constexpr BYTE BootsLevel = 11;
} // namespace

TEST_CASE("the hero state reads the hero's fields [gamelogic][hero]")
{
    HeroScope scope;
    CHARACTER& hero = scope.HeroCharacter();
    wcsncpy_s(hero.ID, L"Tester", _TRUNCATE);
    hero.Class = CLASS_SOULMASTER;
    hero.Key = HeroKey;
    hero.PositionX = TileX;
    hero.PositionY = TileY;
    hero.SafeZone = true;
    hero.Dead = 0.f;
    hero.GuildStatus = G_MASTER;
    hero.GuildMarkIndex = GuildEntry;
    hero.CurrentSkill = SkillSlot;
    hero.m_pPet = nullptr;
    hero.Helper.Type = static_cast<short>(MODEL_DARK_HORSE_ITEM);
    hero.byExtensionSkill = 1;

    CHECK(GameLogic::HeroState::Exists());
    CHECK(GameLogic::HeroState::Is(&hero));
    CHECK(std::wcscmp(GameLogic::HeroState::Name(), L"Tester") == 0);
    CHECK(GameLogic::HeroState::Class() == CLASS_SOULMASTER);
    CHECK(GameLogic::HeroState::BaseClass() == CLASS_WIZARD);
    CHECK(GameLogic::HeroState::Key() == HeroKey);
    CHECK(GameLogic::HeroState::PositionX() == TileX);
    CHECK(GameLogic::HeroState::PositionY() == TileY);
    CHECK(GameLogic::HeroState::InSafeZone());
    CHECK_FALSE(GameLogic::HeroState::IsDead());
    CHECK(GameLogic::HeroState::GuildStatus() == G_MASTER);
    CHECK(GameLogic::HeroState::GuildMarkIndex() == GuildEntry);
    CHECK(GameLogic::HeroState::CurrentSkill() == SkillSlot);
    CHECK_FALSE(GameLogic::HeroState::HasPet());
    CHECK(GameLogic::HeroState::Helper().Type == MODEL_DARK_HORSE_ITEM);
    CHECK(GameLogic::HeroState::HasCombo());

    hero.Dead = 1.f;
    CHECK(GameLogic::HeroState::IsDead());

    CHARACTER other;
    CHECK_FALSE(GameLogic::HeroState::Is(&other));
}

TEST_CASE("the hero state sees no hero before one is chosen [gamelogic][hero]")
{
    HeroScope scope;
    ::Hero = nullptr;

    CHECK_FALSE(GameLogic::HeroState::Exists());
}

TEST_CASE("the hero state's changes land in the hero's fields as the windows wrote them [gamelogic][hero]")
{
    HeroScope scope;
    CHARACTER& hero = scope.HeroCharacter();

    GameLogic::HeroState::SetCurrentSkill(SkillSlot);
    CHECK(hero.CurrentSkill == SkillSlot);
    // The field is a byte: a larger number keeps its low byte, as the assignment it replaces did.
    GameLogic::HeroState::SetCurrentSkill(OverByteSkill);
    CHECK(hero.CurrentSkill == static_cast<BYTE>(OverByteSkill));

    GameLogic::HeroState::SetGuildSkill(AT_SKILL_MANA);
    CHECK(hero.GuildSkill == static_cast<BYTE>(AT_SKILL_MANA));
    GameLogic::HeroState::SetGensInfluence(2);
    CHECK(hero.m_byGensInfluence == 2);
    GameLogic::HeroState::SetEtcPart(PARTS_LION);
    CHECK(hero.EtcPart == PARTS_LION);
    GameLogic::HeroState::SetHelperExcellentFlags(0x04);
    CHECK(hero.Helper.ExcellentFlags == 0x04);
    GameLogic::HeroState::SetFacing(FacingDegrees);
    CHECK(hero.Object.Angle[2] == doctest::Approx(FacingDegrees));

    hero.m_CursedTempleCurSkill = AT_SKILL_CURSED_TEMPLE_PRODECTION;
    GameLogic::HeroState::SelectNextCursedTempleSkill();
    CHECK(GameLogic::HeroState::CursedTempleSkill() == AT_SKILL_CURSED_TEMPLE_PRODECTION + 1);
    GameLogic::HeroState::SelectPreviousCursedTempleSkill();
    CHECK(hero.m_CursedTempleCurSkill == AT_SKILL_CURSED_TEMPLE_PRODECTION);

    GameLogic::HeroState::SetCursedTempleSkillPending(true);
    CHECK(GameLogic::HeroState::IsCursedTempleSkillPending());
    GameLogic::HeroState::SetCursedTempleSkillPending(false);
    CHECK_FALSE(hero.m_CursedTempleCurSkillPacket);
}

TEST_CASE("the hero's drawn equipment levels follow its worn items [gamelogic][hero]")
{
    HeroScope scope;
    CharacterMachineScope machine;
    machine.Machine().Equipment[EQUIPMENT_WEAPON_RIGHT].Level = RightWeaponLevel;
    machine.Machine().Equipment[EQUIPMENT_BOOTS].Level = BootsLevel;

    GameLogic::HeroState::SyncEquipmentLevels();

    CHECK(GameLogic::HeroState::Weapon(0).Level == RightWeaponLevel);
    CHECK(GameLogic::HeroState::Weapon(1).Level == 0);
    CHECK(GameLogic::HeroState::BodyPart(BODYPART_BOOTS).Level == BootsLevel);
}
