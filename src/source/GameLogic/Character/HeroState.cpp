#include "stdafx.h"

#include "GameLogic/Character/HeroState.h"

#include "Character/CharacterManager.h"
#include "Engine/AI/ZzzAI.h"
#include "Engine/Object/ZzzCharacter.h"
#include "Engine/Object/ZzzInfomation.h"
#include "Engine/Object/ZzzInterface.h"
#include "Engine/Object/ZzzObject.h"
#include "GameLogic/Pets/GIPetManager.h"

namespace GameLogic::HeroState
{
namespace
{
const CHARACTER& TheHero()
{
    return *::Hero;
}
} // namespace

bool Exists()
{
    return ::Hero != nullptr;
}

bool Is(const CHARACTER* character)
{
    return character == ::Hero;
}

const wchar_t* Name()
{
    return TheHero().ID;
}

CLASS_TYPE Class()
{
    return TheHero().Class;
}

CLASS_TYPE BaseClass()
{
    return gCharacterManager.GetBaseClass(TheHero().Class);
}

bool IsMasterLevel()
{
    return gCharacterManager.IsMasterLevel(TheHero().Class);
}

CLASS_SKIN_INDEX SkinIndex()
{
    return TheHero().SkinIndex;
}

short Key()
{
    return TheHero().Key;
}

int PositionX()
{
    return TheHero().PositionX;
}

int PositionY()
{
    return TheHero().PositionY;
}

const vec3_t& Position()
{
    return TheHero().Object.Position;
}

float Scale()
{
    return TheHero().Object.Scale;
}

int CurrentAction()
{
    return TheHero().Object.CurrentAction;
}

const OBJECT& Object()
{
    return TheHero().Object;
}

bool HasBuff(eBuffState buff)
{
    return TheHero().Object.m_BuffMap.isBuff(buff);
}

eBuffState FirstBuffOf(const std::list<eBuffState>& buffs)
{
    return TheHero().Object.m_BuffMap.isBuff(buffs);
}

bool InSafeZone()
{
    return TheHero().SafeZone;
}

bool IsDead()
{
    return TheHero().Dead != 0;
}

bool IsMoving()
{
    return TheHero().Movement != 0;
}

bool IsTransformed()
{
    return TheHero().Change;
}

BYTE PkLevel()
{
    return TheHero().PK;
}

BYTE EtcPart()
{
    return TheHero().EtcPart;
}

BYTE GuildStatus()
{
    return TheHero().GuildStatus;
}

short GuildMarkIndex()
{
    return TheHero().GuildMarkIndex;
}

BYTE GuildSkill()
{
    return TheHero().GuildSkill;
}

BYTE GuildMasterKillCount()
{
    return TheHero().GuildMasterKillCount;
}

BYTE GensInfluence()
{
    return TheHero().m_byGensInfluence;
}

BYTE GensRanking()
{
    return TheHero().GensRanking;
}

BYTE CurrentSkill()
{
    return TheHero().CurrentSkill;
}

bool HasCombo()
{
    return TheHero().byExtensionSkill == 1;
}

WORD CursedTempleSkill()
{
    return TheHero().m_CursedTempleCurSkill;
}

bool IsCursedTempleSkillPending()
{
    return TheHero().m_CursedTempleCurSkillPacket;
}

bool HasPet()
{
    return TheHero().m_pPet != nullptr;
}

const PET_INFO* EquippedPetInfo(int petType)
{
    // The lookup is not const, though it only reads.
    return ::Hero->GetEquipedPetInfo(petType);
}

const PET_INFO* CalculatePetInfo(int petType)
{
    PET_INFO* info = ::Hero->GetEquipedPetInfo(petType);
    giPetManager::CalcPetInfo(info);
    return info;
}

const PART_t& Helper()
{
    return TheHero().Helper;
}

const PART_t& Wing()
{
    return TheHero().Wing;
}

const PART_t& Weapon(int hand)
{
    return TheHero().Weapon[hand];
}

const PART_t& BodyPart(int part)
{
    return TheHero().BodyPart[part];
}

void SetCurrentSkill(int skill)
{
    ::Hero->CurrentSkill = static_cast<BYTE>(skill);
}

void SetGuildSkill(int skill)
{
    ::Hero->GuildSkill = static_cast<BYTE>(skill);
}

void SetGensInfluence(int influence)
{
    ::Hero->m_byGensInfluence = static_cast<BYTE>(influence);
}

void SetEtcPart(int part)
{
    ::Hero->EtcPart = static_cast<BYTE>(part);
}

void SetHelperExcellentFlags(int flags)
{
    ::Hero->Helper.ExcellentFlags = static_cast<BYTE>(flags);
}

void SetFacing(float degrees)
{
    ::Hero->Object.Angle[2] = degrees;
}

void SelectNextCursedTempleSkill()
{
    ::Hero->m_CursedTempleCurSkill += 1;
}

void SelectPreviousCursedTempleSkill()
{
    ::Hero->m_CursedTempleCurSkill -= 1;
}

void SetCursedTempleSkillPending(bool pending)
{
    ::Hero->m_CursedTempleCurSkillPacket = pending;
}

void SyncEquipmentLevels()
{
    const ITEM* equipment = CharacterMachine->Equipment;
    ::Hero->Weapon[0].Level = equipment[EQUIPMENT_WEAPON_RIGHT].Level;
    ::Hero->Weapon[1].Level = equipment[EQUIPMENT_WEAPON_LEFT].Level;
    ::Hero->BodyPart[BODYPART_HELM].Level = equipment[EQUIPMENT_HELM].Level;
    ::Hero->BodyPart[BODYPART_ARMOR].Level = equipment[EQUIPMENT_ARMOR].Level;
    ::Hero->BodyPart[BODYPART_PANTS].Level = equipment[EQUIPMENT_PANTS].Level;
    ::Hero->BodyPart[BODYPART_GLOVES].Level = equipment[EQUIPMENT_GLOVES].Level;
    ::Hero->BodyPart[BODYPART_BOOTS].Level = equipment[EQUIPMENT_BOOTS].Level;

    CheckFullSet(::Hero);
}

void PlayAction(int action)
{
    SetAction(&::Hero->Object, action);
}

void RequestAction(int action)
{
    SendRequestAction(::Hero->Object, static_cast<BYTE>(action));
}

void PickUpInReach(int itemIndex)
{
    // Action takes ItemKey's item while MovementType is MOVEMENT_GET; g_bAutoGetItem skips the tile check a click
    // needs, as the key's item is already in reach.
    ::Hero->MovementType = MOVEMENT_GET;
    ItemKey = itemIndex;
    g_bAutoGetItem = true;
    Action(::Hero, &Items[itemIndex].Object, true);
    ::Hero->MovementType = MOVEMENT_MOVE;
    g_bAutoGetItem = false;
}
} // namespace GameLogic::HeroState
