#include "stdafx.h"

#include "EffectTestData.h"

#include "doctest.h"

#include "Data/DataHandler/LoadData.h"
#include "Data/GameData/EffectData/EffectKind.h"
#include "Data/GameData/EffectData/EffectTypeCatalogue.h"
#include "Data/GameData/EffectData/Systems/SystemJson.h"
#include "Render/Effects/EffectRegistry.h"
#include "Render/Effects/Systems/GameSystems.h"
#include "Render/Models/Gltf/GlbLoader.h"
#include "Render/Models/ZzzBMD.h"

#include <algorithm>
#include <fstream>
#include <memory>
#include <optional>
#include <sstream>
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

// shortcut: the files ZzzOpenData.cpp opens into the slots the shipped systems draw, copied by hand; a system that
// draws another model needs its line here (LoadShippedSystems fails without it).
struct SystemModelFile
{
    int slot;
    const char* model;       // as a system names it: below Data/, without the extension
    const wchar_t* loadedAs; // as the loader remembers it
};

constexpr SystemModelFile SystemModelFiles[] = {
    {MODEL_GATE, "Object12/Gate01", L"Data\\Object12\\Gate01.glb"},
    {MODEL_GATE + 1, "Object12/Gate02", L"Data\\Object12\\Gate02.glb"},
};

std::string ReadText(const std::filesystem::path& file)
{
    std::ifstream stream(file, std::ios::binary);
    std::ostringstream text;
    text << stream.rdbuf();
    return text.str();
}

// The system files below the folder, in path order, named after their files as the game names them.
std::vector<Data::Effects::Systems::SystemSource> ReadSystemSources(const std::filesystem::path& folder)
{
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(folder))
    {
        if (entry.is_regular_file() && entry.path().extension() == ".json")
            files.push_back(entry.path());
    }
    std::ranges::sort(files);
    std::vector<Data::Effects::Systems::SystemSource> sources;
    for (const std::filesystem::path& file : files)
        sources.push_back({file.stem().string(), file.generic_string(), ReadText(file)});
    return sources;
}

// The models the systems' mesh renderers draw.
std::vector<std::string> MeshModels(std::span<const Data::Effects::Systems::SystemSource> sources)
{
    Render::Effects::Systems::ModuleRegistry modules;
    Render::Effects::Systems::AddBuiltInModules(modules);
    const Data::Effects::Systems::SystemLibrary library =
        Data::Effects::Systems::LoadSystems(sources, modules.Lookup());
    std::vector<std::string> models;
    for (const Data::Effects::Systems::SystemAsset& system : library.systems)
    {
        for (const Data::Effects::Systems::EmitterAsset& emitter : system.emitters)
        {
            for (const Data::Effects::Systems::ModuleUse& use : emitter.renderers)
            {
                if (use.module == "mesh" && !use.args.empty())
                {
                    if (const auto* model = std::get_if<std::string>(&use.args[0]))
                        models.push_back(*model);
                }
            }
        }
    }
    return models;
}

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

void LoadShippedSystems()
{
    static const bool loaded = []
    {
        for (const Data::Effects::EffectKind kind : Data::Effects::EffectKinds)
            g_EffectTypeCatalogue.Build(kind, ShippedTypes().types[Data::Effects::ToIndex(kind)]);
        std::vector<Data::Effects::Systems::SystemSource> sources =
            ReadSystemSources(ShippedEffectDirectory() / "Systems");
        for (const std::string& model : MeshModels(sources))
        {
            const bool known = std::ranges::any_of(SystemModelFiles, [&model](const SystemModelFile& file)
                                                   { return model == file.model; });
            INFO("a shipped system draws " << model << ", which SystemModelFiles (EffectTestData.cpp) has no slot for");
            REQUIRE(known);
        }
        for (const SystemModelFile& file : SystemModelFiles)
            gLoadData.RememberModelFile(file.slot, file.loadedAs);
        const std::filesystem::path cueFile = ShippedEffectDirectory() / "Cues.json";
        const std::optional<std::string> cues =
            std::filesystem::exists(cueFile) ? std::optional<std::string>(ReadText(cueFile)) : std::nullopt;
        std::string error;
        const bool ok = Render::Effects::Systems::LoadGameSystems(std::move(sources), cues, {}, error);
        INFO(error);
        REQUIRE(ok);
        return ok;
    }();
    (void)loaded;
}

void BuildShippedRegistry(std::span<const int> withoutCreationValuesOf,
                          std::span<const Data::Effects::EffectTypeCreateParams> extraRows)
{
    LoadShippedSystems();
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
