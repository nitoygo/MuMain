#include "stdafx.h"

#include "MonsterSetup.h"

#include "Core/Globals/_define.h"
#include "Core/Globals/_enum.h"
#include "Data/GameData/ItemData/ItemType.h"
#include "Data/GameData/MonsterData/MonsterModelSlots.h"

#include <algorithm>
#include <charconv>
#include <string>
#include <utility>

namespace Data::Monsters
{
namespace
{
// A field held in one member: set when it has a value.
#define MONSTER_SETUP_OPTIONAL(name)                                                                                   \
    MonsterSetupField                                                                                                  \
    {                                                                                                                  \
        #name, [](const MonsterSetup& setup) { return setup.name.has_value(); },                                       \
            [](const MonsterSetup& left, const MonsterSetup& right) { return left.name == right.name; },               \
            [](MonsterSetup& to, const MonsterSetup& from) { to.name = from.name; }                                    \
    }

// A list: set when it is not empty.
#define MONSTER_SETUP_LIST(name)                                                                                       \
    MonsterSetupField                                                                                                  \
    {                                                                                                                  \
        #name, [](const MonsterSetup& setup) { return !setup.name.empty(); },                                          \
            [](const MonsterSetup& left, const MonsterSetup& right) { return left.name == right.name; },               \
            [](MonsterSetup& to, const MonsterSetup& from) { to.name = from.name; }                                    \
    }

const MonsterSetupField SetupFields[] = {
    {"scale", [](const MonsterSetup& setup) { return setup.scale.has_value() || setup.scaleByCharacter; },
     [](const MonsterSetup& left, const MonsterSetup& right)
     { return left.scale == right.scale && left.scaleByCharacter == right.scaleByCharacter; },
     [](MonsterSetup& to, const MonsterSetup& from)
     {
         to.scale = from.scale;
         to.scaleByCharacter = from.scaleByCharacter;
     }},
    MONSTER_SETUP_OPTIONAL(outline),
    MONSTER_SETUP_OPTIONAL(subType),
    MONSTER_SETUP_OPTIONAL(lookLevel),
    MONSTER_SETUP_OPTIONAL(renderStyle),
    MONSTER_SETUP_OPTIONAL(effect),
    MONSTER_SETUP_OPTIONAL(glowMesh),
    MONSTER_SETUP_OPTIONAL(glowLight),
    MONSTER_SETUP_OPTIONAL(hiddenMesh),
    MONSTER_SETUP_OPTIONAL(shadow),
    MONSTER_SETUP_OPTIONAL(hideShadow),
    MONSTER_SETUP_OPTIONAL(alphaTarget),
    MONSTER_SETUP_OPTIONAL(light),
    MONSTER_SETUP_OPTIONAL(pkColor),
    MONSTER_SETUP_OPTIONAL(helperPlate),
    MONSTER_SETUP_OPTIONAL(selectable),
    {"class", [](const MonsterSetup& setup) { return setup.playerClass.has_value(); },
     [](const MonsterSetup& left, const MonsterSetup& right) { return left.playerClass == right.playerClass; },
     [](MonsterSetup& to, const MonsterSetup& from) { to.playerClass = from.playerClass; }},
    MONSTER_SETUP_OPTIONAL(classStep),
    {"equipment", [](const MonsterSetup& setup) { return !setup.equipment.IsEmpty(); },
     [](const MonsterSetup& left, const MonsterSetup& right) { return left.equipment == right.equipment; },
     [](MonsterSetup& to, const MonsterSetup& from) { to.equipment = from.equipment; }},
    MONSTER_SETUP_LIST(spawnEffects),
    MONSTER_SETUP_LIST(spawnBuffs),
    MONSTER_SETUP_OPTIONAL(spawnSound),
    MONSTER_SETUP_LIST(randomLook),
    {"randomStart", [](const MonsterSetup& setup) { return setup.randomStart; },
     [](const MonsterSetup& left, const MonsterSetup& right) { return left.randomStart == right.randomStart; },
     [](MonsterSetup& to, const MonsterSetup& from) { to.randomStart = from.randomStart; }},
    MONSTER_SETUP_OPTIONAL(positionOffset),
    MONSTER_SETUP_OPTIONAL(keepGroundHeight),
    MONSTER_SETUP_OPTIONAL(heightOffset),
    MONSTER_SETUP_OPTIONAL(height),
    MONSTER_SETUP_OPTIONAL(tileOffset),
    {"boundingBox", [](const MonsterSetup& setup) { return setup.boxMin.has_value() || setup.boxMax.has_value(); },
     [](const MonsterSetup& left, const MonsterSetup& right)
     { return left.boxMin == right.boxMin && left.boxMax == right.boxMax; },
     [](MonsterSetup& to, const MonsterSetup& from)
     {
         to.boxMin = from.boxMin;
         to.boxMax = from.boxMax;
     }},
    MONSTER_SETUP_OPTIONAL(startAction),
    MONSTER_SETUP_OPTIONAL(startFrame),
    MONSTER_SETUP_OPTIONAL(deathEffect),
    MONSTER_SETUP_OPTIONAL(live),
    MONSTER_SETUP_OPTIONAL(noTurnOnHit),
    MONSTER_SETUP_OPTIONAL(moveSpeed),
    MONSTER_SETUP_OPTIONAL(noBloodPool),
    MONSTER_SETUP_OPTIONAL(facing),
    MONSTER_SETUP_OPTIONAL(facingStep),
    MONSTER_SETUP_LIST(facingByTile),
    MONSTER_SETUP_OPTIONAL(appear),
    MONSTER_SETUP_OPTIONAL(teleport),
    MONSTER_SETUP_OPTIONAL(gate),
    MONSTER_SETUP_LIST(stateVariants),
    MONSTER_SETUP_LIST(hooks),
    MONSTER_SETUP_OPTIONAL(talks),
    MONSTER_SETUP_OPTIONAL(talkLevel),
    MONSTER_SETUP_OPTIONAL(repairShop),
    MONSTER_SETUP_LIST(onTalk),
    MONSTER_SETUP_OPTIONAL(crywolfContract),
};

#undef MONSTER_SETUP_OPTIONAL
#undef MONSTER_SETUP_LIST

struct NamedValue
{
    std::string_view name;
    int value;
};

const NamedValue Buffs[] = {
    {"poison", eDeBuff_Poison},
};

const NamedValue PkColors[] = {
    {"hero2", PVP_HERO2},     {"hero1", PVP_HERO1},         {"neutral", PVP_NEUTRAL},
    {"caution", PVP_CAUTION}, {"murderer1", PVP_MURDERER1}, {"murderer2", PVP_MURDERER2},
};

std::optional<int> FindValue(std::span<const NamedValue> values, std::string_view name)
{
    const auto found = std::ranges::find(values, name, &NamedValue::name);
    return found != values.end() ? std::optional<int>(found->value) : std::nullopt;
}

std::string_view FindName(std::span<const NamedValue> values, int value)
{
    const auto found = std::ranges::find(values, value, &NamedValue::value);
    return found != values.end() ? found->name : std::string_view();
}
} // namespace

constexpr std::string_view RageBosses[] = {"Raymond", "Ercanne", "Daesuler", "Gallia",
                                           "Bermont", "Kato",    "Gaion",    "Jerint"};
constexpr std::string_view Storages[] = {"allied", "illusion"};

// The hooks left after Q-MN36 and Q-MN46 that act at spawn.
constexpr MonsterHookKind HookKinds[] = {
    // Lets Selupan drop down from where he waits.
    {"RaklionBossDrop", "", {}},
    // Kanturu's entrance window takes the Gateway Machine, which its
    // animations and the way in follow.
    {"Kanturu2ndEntrance", "", {}},
    // A new Empire Guardian boss starts without its predecessor's rage.
    {"EmpireGuardianRageReset", "boss", RageBosses},
    // A new storage of the Illusion Temple shows no point effect it had.
    {"IllusionTempleStorageReset", "storage", Storages},
};

// playerTransformed: the monster is made for a player transformed into it
// (0x45, Q-MN38d); crywolfReady: Crywolf's battle is about to start, its
// monsters come in at once (Q-MN38c); crywolfElfTime: on Crywolf only elves
// may make the altar contracts (the NPCs' talk, MN5).
constexpr std::string_view States[] = {"castleSiegeRunning", "castleSiegeNotRunning", "raklionBossWaiting",
                                       "playerTransformed",  "crywolfReady",          "crywolfElfTime"};

// In the order of the game's requests and quest indexes (QUEST_CHANGE_UP_1
// ...) and states (QUEST_NONE ...).
constexpr std::string_view TalkRequests[] = {"enterRefuge", "enterBarracks"};
constexpr std::string_view TalkQuests[] = {"changeUp1",      "changeUp2",      "changeUp3",     "combo",
                                           "thirdChangeUp1", "thirdChangeUp2", "thirdChangeUp3"};
constexpr std::string_view TalkQuestStates[] = {"none", "ongoing", "done", "no", "ready", "error"};

std::span<const std::string_view> GetTalkRequests()
{
    return TalkRequests;
}

std::span<const std::string_view> GetTalkQuests()
{
    return TalkQuests;
}

std::span<const std::string_view> GetTalkQuestStates()
{
    return TalkQuestStates;
}

std::span<const char* const> GetAltarContractTextKeys()
{
    static constexpr std::array<const char*, 6> Keys{"canContract",  "proceed",   "onMount",
                                                     "needGuardian", "destroyed", "ongoing"};
    return Keys;
}

std::array<Data::LocalizedString*, 6> AltarContractTexts(MonsterAltarContract& contract)
{
    return {&contract.canContract,  &contract.proceed,   &contract.onMount,
            &contract.needGuardian, &contract.destroyed, &contract.ongoing};
}

std::array<const Data::LocalizedString*, 6> AltarContractTexts(const MonsterAltarContract& contract)
{
    return {&contract.canContract,  &contract.proceed,   &contract.onMount,
            &contract.needGuardian, &contract.destroyed, &contract.ongoing};
}

std::optional<int> FindTalkName(std::span<const std::string_view> names, std::string_view name)
{
    const auto found = std::ranges::find(names, name);
    return found != names.end() ? std::optional<int>(static_cast<int>(found - names.begin())) : std::nullopt;
}

std::span<const std::string_view> GetMonsterStates()
{
    return States;
}

bool IsMonsterState(std::string_view name)
{
    return std::ranges::find(States, name) != std::end(States);
}

// The player bodies by the code's names: MODEL_BODY_HELM + n and so on.
struct BodyRange
{
    std::string_view symbol;
    int first;
};
constexpr BodyRange BodyRanges[] = {
    {"MODEL_BODY_HELM", MODEL_BODY_HELM},   {"MODEL_BODY_ARMOR", MODEL_BODY_ARMOR},
    {"MODEL_BODY_PANTS", MODEL_BODY_PANTS}, {"MODEL_BODY_GLOVES", MODEL_BODY_GLOVES},
    {"MODEL_BODY_BOOTS", MODEL_BODY_BOOTS},
};

namespace
{
// The class forms of the player bodies by the code's names: MODEL_BODY_HELM+SKIN_CLASS_DUELMASTER. A body slot is
// stage * MAX_CLASS + class, so a number written for fewer classes points at another class form; a name doesn't.
struct SkinName
{
    std::string_view symbol;
    int offset;
};
constexpr SkinName SkinNames[] = {
    {"SKIN_CLASS_WIZARD", SKIN_CLASS_WIZARD},
    {"SKIN_CLASS_KNIGHT", SKIN_CLASS_KNIGHT},
    {"SKIN_CLASS_ELF", SKIN_CLASS_ELF},
    {"SKIN_CLASS_DARK", SKIN_CLASS_DARK},
    {"SKIN_CLASS_DARK_LORD", SKIN_CLASS_DARK_LORD},
    {"SKIN_CLASS_SUMMONER", SKIN_CLASS_SUMMONER},
    {"SKIN_CLASS_RAGEFIGHTER", SKIN_CLASS_RAGEFIGHTER},
    {"SKIN_CLASS_SOULMASTER", SKIN_CLASS_SOULMASTER},
    {"SKIN_CLASS_BLADEKNIGHT", SKIN_CLASS_BLADEKNIGHT},
    {"SKIN_CLASS_MUSEELF", SKIN_CLASS_MUSEELF},
    {"SKIN_CLASS_BLOODYSUMMONER", SKIN_CLASS_BLOODYSUMMONER},
    {"SKIN_CLASS_GRANDMASTER", SKIN_CLASS_GRANDMASTER},
    {"SKIN_CLASS_BLADEMASTER", SKIN_CLASS_BLADEMASTER},
    {"SKIN_CLASS_HIGHELF", SKIN_CLASS_HIGHELF},
    {"SKIN_CLASS_DUELMASTER", SKIN_CLASS_DUELMASTER},
    {"SKIN_CLASS_LORDEMPEROR", SKIN_CLASS_LORDEMPEROR},
    {"SKIN_CLASS_DIMENSIONMASTER", SKIN_CLASS_DIMENSIONMASTER},
    {"SKIN_CLASS_TEMPLENIGHT", SKIN_CLASS_TEMPLENIGHT},
};

std::optional<int> FindBodyOffset(std::string_view text)
{
    for (const SkinName& skin : SkinNames)
    {
        if (skin.symbol == text)
            return skin.offset;
    }
    int offset = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), offset);
    if (error == std::errc() && end == text.data() + text.size())
        return offset;
    return std::nullopt;
}

std::string GetBodyOffsetSymbol(int offset)
{
    for (const SkinName& skin : SkinNames)
    {
        if (skin.offset == offset)
            return std::string(skin.symbol);
    }
    return std::to_string(offset);
}
} // namespace

std::optional<int> FindMonsterBodyPartSlot(std::string_view symbol)
{
    if (const std::optional<int> slot = FindMonsterModelSlot(symbol))
        return slot;
    for (const BodyRange& range : BodyRanges)
    {
        if (!symbol.starts_with(range.symbol))
            continue;
        const std::string_view rest = symbol.substr(range.symbol.size());
        if (rest.empty())
            return range.first;
        if (rest.front() != '+')
            continue;
        const std::optional<int> offset = FindBodyOffset(rest.substr(1));
        if (offset && *offset >= 0 && *offset < MODEL_BODY_NUM)
            return range.first + *offset;
    }
    return std::nullopt;
}

std::string GetMonsterBodyPartSymbol(int slot)
{
    if (const std::string_view symbol = GetMonsterModelSymbol(slot); !symbol.empty())
        return std::string(symbol);
    for (const BodyRange& range : BodyRanges)
    {
        if (slot >= range.first && slot < range.first + MODEL_BODY_NUM)
            return std::string(range.symbol) +
                   (slot == range.first ? "" : "+" + GetBodyOffsetSymbol(slot - range.first));
    }
    return {};
}

namespace
{
struct LookModel
{
    std::string_view symbol;
    int slot;
};
constexpr LookModel LookModels[] = {
    {"MODEL_SKELETON1", MODEL_SKELETON1},
    {"MODEL_SKELETON2", MODEL_SKELETON2},
    {"MODEL_SKELETON3", MODEL_SKELETON3},
    {"MODEL_SKELETON_PCBANG", MODEL_SKELETON_PCBANG},
    {"MODEL_HALLOWEEN", MODEL_HALLOWEEN},
    {"MODEL_SKELETON_CHANGED", MODEL_SKELETON_CHANGED},
    {"MODEL_PANDA", MODEL_PANDA},
    {"MODEL_GM_CHARACTER", MODEL_GM_CHARACTER},
    {"MODEL_XMAS_EVENT_CHANGE_GIRL", MODEL_XMAS_EVENT_CHANGE_GIRL},
    {"MODEL_XMAS_EVENT_CHA_SSANTA", MODEL_XMAS_EVENT_CHA_SSANTA},
    {"MODEL_XMAS_EVENT_CHA_SNOWMAN", MODEL_XMAS_EVENT_CHA_SNOWMAN},
    {"MODEL_XMAS_EVENT_CHA_DEER", MODEL_XMAS_EVENT_CHA_DEER},
    {"MODEL_CURSEDTEMPLE_ALLIED_PLAYER", MODEL_CURSEDTEMPLE_ALLIED_PLAYER},
    {"MODEL_CURSEDTEMPLE_ILLUSION_PLAYER", MODEL_CURSEDTEMPLE_ILLUSION_PLAYER},
};
} // namespace

std::optional<int> FindMonsterLookModel(std::string_view symbol)
{
    const auto found = std::ranges::find(LookModels, symbol, &LookModel::symbol);
    return found != std::end(LookModels) ? std::optional<int>(found->slot) : std::nullopt;
}

std::string_view GetMonsterLookModelSymbol(int slot)
{
    const auto found = std::ranges::find(LookModels, slot, &LookModel::slot);
    return found != std::end(LookModels) ? found->symbol : std::string_view();
}

std::optional<int> FindMountLook(std::string_view name)
{
    if (name.empty())
        return 0;
    if (name == "doppelganger")
        return 1;
    return std::nullopt;
}

bool IsDarkHorse(const MonsterItem& item)
{
    return item.part.empty() && Items::MakeItemType(item.group, item.number) == ITEM_DARK_HORSE_ITEM;
}

std::string_view MonsterHook::Value(std::string_view key) const
{
    const auto found = std::ranges::find(values, key, &std::pair<std::string, std::string>::first);
    return found != values.end() ? std::string_view(found->second) : std::string_view();
}

std::span<const MonsterHookKind> GetMonsterHookKinds()
{
    return HookKinds;
}

const MonsterHookKind* FindMonsterHookKind(std::string_view name)
{
    const auto found = std::ranges::find(HookKinds, name, &MonsterHookKind::name);
    return found != std::end(HookKinds) ? &*found : nullptr;
}

bool MonsterEquipment::IsEmpty() const
{
    return *this == MonsterEquipment{};
}

std::span<const MonsterSetupField> GetMonsterSetupFields()
{
    return SetupFields;
}

std::optional<int> FindMonsterBuff(std::string_view name)
{
    return FindValue(Buffs, name);
}

std::string_view GetMonsterBuffName(int buff)
{
    return FindName(Buffs, buff);
}

std::vector<std::string_view> GetMonsterBuffNames()
{
    std::vector<std::string_view> names;
    for (const NamedValue& buff : Buffs)
        names.push_back(buff.name);
    return names;
}

std::optional<int> FindPkColor(std::string_view name)
{
    return FindValue(PkColors, name);
}

std::string_view GetPkColorName(int pk)
{
    return FindName(PkColors, pk);
}
} // namespace Data::Monsters
