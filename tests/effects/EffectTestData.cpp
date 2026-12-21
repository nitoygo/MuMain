#include "stdafx.h"

#include "EffectTestData.h"

#include "doctest.h"

#include "Data/GameData/EffectData/EffectKind.h"
#include "Data/GameData/EffectData/EffectTypeCatalogue.h"
#include "Render/Effects/EffectRegistry.h"
#include "Render/Models/Gltf/GlbLoader.h"
#include "Render/Models/ZzzBMD.h"

#include <algorithm>
#include <memory>
#include <vector>

namespace EffectTestData
{
namespace
{
bool Contains(std::span<const int> types, int type)
{
    return std::find(types.begin(), types.end(), type) != types.end();
}

bool HasRowOf(std::span<const Data::Effects::EffectTypeCreateParams> rows, int type)
{
    return std::any_of(rows.begin(), rows.end(),
                       [&](const Data::Effects::EffectTypeCreateParams& row) { return row.type == type; });
}

struct EffectModelFile
{
    int type;
    const char* file; // below Data/
};

// shortcut: the files OpenSkills (ZzzOpenData.cpp) opens into these slots, copied by hand; a slot whose file
// changes there needs its line here.
constexpr EffectModelFile NamedEffectModelFiles[] = {
    {MODEL_BALGAS_SKILL, "Skill/WaveForce.glb"},
    {MODEL_CIRCLE_LIGHT, "Skill/Circle02.glb"},
    {MODEL_MAGIC1, "Skill/Magic01.glb"},
    {MODEL_MAGIC_CAPSULE2, "Skill/Protect02.glb"},
    {MODEL_MAGIC_CIRCLE1, "Skill/MagicCircle01.glb"},
    {MODEL_MANA_RUNE, "Skill/ManaRune.glb"},
    {MODEL_POISON, "Skill/Poison01.glb"},
    {MODEL_PROTECT, "Skill/Protect01.glb"},
    {MODEL_SUMMONER_CASTING_EFFECT1, "Effect/Suhwanzin1.glb"},
    {MODEL_SUMMONER_CASTING_EFFECT11, "Effect/Suhwanzin11.glb"},
    {MODEL_SUMMONER_CASTING_EFFECT111, "Effect/Suhwanzin111.glb"},
    {MODEL_SUMMONER_CASTING_EFFECT2, "Effect/Suhwanzin2.glb"},
    {MODEL_SUMMONER_CASTING_EFFECT22, "Effect/Suhwanzin22.glb"},
    {MODEL_SUMMONER_CASTING_EFFECT222, "Effect/Suhwanzin222.glb"},
    {MODEL_SUMMONER_CASTING_EFFECT4, "Effect/Suhwanzin4.glb"},
    {MODEL_SWORD_FORCE, "Skill/SwordForce.glb"},
    {MODEL_WAVE, "Skill/flashing.glb"},
};

bool NamesAPart(const Data::Effects::EffectCreateParams& params)
{
    return (params.hiddenMesh && params.hiddenMesh->IsPart()) || (params.blendMesh && params.blendMesh->IsPart());
}

// The types whose creation values, or those of one of their variants, name a mesh by its part.
std::vector<int> TypesNamingParts()
{
    Data::Effects::EffectTypeCatalogue catalogue;
    catalogue.Build(Data::Effects::EffectKind::Effect,
                    ShippedTypes().types[Data::Effects::ToIndex(Data::Effects::EffectKind::Effect)]);
    std::vector<int> types;
    for (const Data::Effects::EffectTypeCreateParams& row : catalogue.GetCreateParams())
    {
        const bool named =
            NamesAPart(row.params) || std::any_of(row.params.variants.begin(), row.params.variants.end(),
                                                  [](const auto& variant) { return NamesAPart(variant.params); });
        if (named)
        {
            types.push_back(row.type);
        }
    }
    return types;
}
} // namespace

std::filesystem::path ShippedEffectDirectory()
{
    return std::filesystem::path(MU_TEST_DATA_DIR) / "Effects";
}

const Data::Effects::EffectTypesLoadResult& ShippedTypes()
{
    static const Data::Effects::EffectTypesLoadResult result =
        Data::Effects::LoadEffectTypeFiles(ShippedEffectDirectory());
    return result;
}

void BuildShippedRegistry(std::span<const int> withoutCreationValuesOf,
                          std::span<const Data::Effects::EffectTypeCreateParams> extraRows)
{
    Data::Effects::EffectTypeCatalogue catalogue;
    catalogue.Build(Data::Effects::EffectKind::Effect,
                    ShippedTypes().types[Data::Effects::ToIndex(Data::Effects::EffectKind::Effect)]);
    const auto shippedRows = catalogue.GetCreateParams();
    for (const int type : withoutCreationValuesOf)
    {
        REQUIRE_MESSAGE(HasRowOf(shippedRows, type), "type " << type << " has no creation values in the catalogue");
    }

    std::vector<Data::Effects::EffectTypeCreateParams> rows;
    for (const Data::Effects::EffectTypeCreateParams& row : shippedRows)
    {
        if (!Contains(withoutCreationValuesOf, row.type) && !HasRowOf(extraRows, row.type))
        {
            rows.push_back(row);
        }
    }
    rows.insert(rows.end(), extraRows.begin(), extraRows.end());
    Render::Effects::BuildRegistry(rows);
}
const std::vector<EffectModelParts>& ShippedEffectModelParts()
{
    static const std::vector<EffectModelParts> parts = []
    {
        std::vector<EffectModelParts> loaded;
        for (const EffectModelFile& entry : NamedEffectModelFiles)
        {
            const auto model = std::make_unique<BMD>();
            std::string reason;
            const std::filesystem::path file = std::filesystem::path(MU_TEST_DATA_DIR) / entry.file;
            REQUIRE_MESSAGE(Render::Models::Gltf::LoadGlbAsModel(*model, file, reason), entry.file << ": " << reason);
            loaded.push_back({entry.type, model->NumMeshs, model->PartNames});
        }
        for (const int type : TypesNamingParts())
        {
            const bool listed = std::any_of(loaded.begin(), loaded.end(),
                                            [&](const EffectModelParts& model) { return model.type == type; });
            REQUIRE_MESSAGE(listed,
                            "effect type " << type << " names a part; add its model file to NamedEffectModelFiles");
        }
        return loaded;
    }();
    return parts;
}
} // namespace EffectTestData
