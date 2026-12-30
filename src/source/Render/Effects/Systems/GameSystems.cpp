#include "stdafx.h"

#include "Render/Effects/Systems/GameSystems.h"

#include "Audio/DSPlaySound.h"
#include "Audio/SoundIds.h"
#include "Audio/SoundSource.h"
#include "Core/Content/ContentStore.h"
#include "Core/Utilities/Log/MuLogger.h"
#include "Data/DataHandler/DataIssueReport.h"
#include "Data/DataHandler/EffectData/EffectSystemStorage.h"
#include "Data/DataHandler/LoadData.h"
#include "Data/GameData/EffectData/EffectTypeCatalogue.h"
#include "Data/GameData/Common/DataPaths.h"
#include "Engine/Object/ZzzCharacter.h"
#include "Engine/Object/ZzzObject.h"
#include "Engine/Object/w_ObjectInfo.h"
#include "Render/Effects/EffectDraw.h"
#include "Render/Effects/ZzzEffect.h"
#include "Render/Effects/Systems/CuePlayer.h"
#include "Render/Models/ZzzBMD.h"
#include "Render/Sprites/GlobalBitmap.h"
#include "Render/Terrain/ZzzLodTerrain.h"
#include "Render/Textures/ZzzOpenglUtil.h"

#include <algorithm>
#include <chrono>
#include <cwctype>
#include <optional>
#include <unordered_map>
#include <unordered_set>

namespace Render::Effects::Systems
{
namespace
{
constexpr std::string_view SystemDataLabel = "Effect system data";
constexpr std::string_view SystemDataName = "effect system data";

// The game's objects as the systems see them. A point is a bone of the object's model by name.
class ObjectView final : public GameView
{
public:
    bool IsAlive(const OBJECT* object) const override
    {
        return object != nullptr && object->Live;
    }

    Vec3 PositionOf(const OBJECT* object) const override
    {
        return {object->Position[0], object->Position[1], object->Position[2]};
    }

    float FacingOf(const OBJECT* object) const override
    {
        return object->Angle[2];
    }

    bool AttachPointOf(const OBJECT* object, std::string_view point, Vec3& position) const override
    {
        if (object == nullptr || object->Type < 0 || object->Type >= MAX_MODELS)
        {
            return false;
        }
        BMD& model = Models[object->Type];
        const int bone = model.FindBone(point);
        if (bone < 0)
        {
            return false;
        }
        vec3_t at;
        // TransformByObjectBone only reads the object; its signature predates const.
        model.TransformByObjectBone(at, const_cast<OBJECT*>(object), bone);
        position = {at[0], at[1], at[2]};
        return true;
    }

    float TerrainHeightAt(float x, float y) const override
    {
        return RequestTerrainHeight(x, y);
    }
};

// A model file's path as the slots are matched: lower case, '\\' between folders, without its extension (the loader
// opens a .glb or a .bmd).
std::wstring ModelKey(std::wstring path)
{
    std::ranges::transform(path, path.begin(), [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    std::ranges::replace(path, L'/', L'\\');
    const size_t dot = path.find_last_of(L'.');
    const size_t folder = path.find_last_of(L'\\');
    if (dot != std::wstring::npos && (folder == std::wstring::npos || dot > folder))
    {
        path.erase(dot);
    }
    return path;
}

// Assets by their data paths below Data/ ("Effect/flare01.jpg", "Skill/spear01.bmd"), and sounds by their ids in
// Data/Audio/SoundFiles.json.
class GameAssets final : public AssetResolver
{
public:
    int Texture(std::string_view path) override
    {
        const std::wstring file = Data::Paths::ToLoaderPath("Data/" + std::string(path));
        if (const BITMAP_t* loaded = Bitmaps.FindTexture(file))
        {
            return static_cast<int>(loaded->BitmapIndex);
        }
        const GLuint index = Bitmaps.LoadImage(file, GL_LINEAR, GL_REPEAT);
        if (index == BITMAP_UNKNOWN)
        {
            MU_LOG_ERROR(mu::log::Get("data"), "{}: texture \"{}\" is not found", SystemDataLabel, path);
            return -1;
        }
        return static_cast<int>(index);
    }

    // The slot the game loaded the model's file into ("Skill/spear01": Data/Skill/spear01.glb or .bmd). Maps load
    // their models as they open, so the slots are read again when a model is not found.
    int Model(std::string_view path) override
    {
        const std::wstring key = ModelKey(Data::Paths::ToLoaderPath("Data/" + std::string(path)));
        auto found = m_slots.find(key);
        if (found == m_slots.end())
        {
            ReadSlots();
            found = m_slots.find(key);
        }
        if (found == m_slots.end())
        {
            if (m_missing.insert(key).second)
            {
                MU_LOG_ERROR(mu::log::Get("data"), "{}: model \"{}\" is not loaded", SystemDataLabel, path);
            }
            return -1;
        }
        return found->second;
    }

    int Sound(std::string_view id) override
    {
        const std::optional<ESound> sound = Audio::SoundIds::Find(id);
        if (!sound)
        {
            MU_LOG_ERROR(mu::log::Get("data"), "{}: sound \"{}\" is not in SoundFiles.json", SystemDataLabel, id);
            return -1;
        }
        return static_cast<int>(*sound);
    }

    // "particle.smoke2": the kind as the catalogue files write it, then the type's name in that kind's catalogue.
    EffectTypeRef EffectType(std::string_view kindAndName) override
    {
        const size_t dot = kindAndName.find('.');
        const std::string_view kindName = kindAndName.substr(0, dot);
        const std::string_view name = dot == std::string_view::npos ? std::string_view{} : kindAndName.substr(dot + 1);
        for (const Data::Effects::EffectKind kind : Data::Effects::EffectKinds)
        {
            if (Data::Effects::GetEffectKindName(kind) != kindName)
            {
                continue;
            }
            if (const std::optional<int> type = g_EffectTypeCatalogue.FindType(kind, name))
            {
                return {kind, *type};
            }
        }
        MU_LOG_ERROR(mu::log::Get("data"), "{}: no effect type is named \"{}\"", SystemDataLabel, kindAndName);
        return {};
    }

private:
    void ReadSlots()
    {
        m_slots.clear();
        for (int slot = 0; slot < MAX_MODELS; ++slot)
        {
            const std::wstring loaded = gLoadData.GetModelFile(slot);
            if (!loaded.empty())
            {
                m_slots.emplace(ModelKey(loaded), slot);
            }
        }
    }

    std::unordered_map<std::wstring, int> m_slots;
    std::unordered_set<std::wstring> m_missing;
};

// Models drawn the way the effects draw theirs: an object of the model's type, through RenderObject, so the model's
// own drawing (its looks, variants and the code's cases for its type) applies.
class GameModels final : public ModelSink
{
public:
    void DrawModel(const ModelInstance& model) override
    {
        if (model.model < 0 || model.model >= MAX_MODELS || Models[model.model].NumMeshs <= 0)
        {
            return;
        }
        OBJECT o;
        o.Live = true;
        o.Visible = true;
        o.Type = model.model;
        for (int axis = 0; axis < 3; ++axis)
        {
            o.Position[axis] = model.position[static_cast<size_t>(axis)];
            o.Angle[axis] = model.angle[static_cast<size_t>(axis)];
            o.Light[axis] = model.light[static_cast<size_t>(axis)];
        }
        o.Scale = model.scale;
        o.Alpha = model.alpha;
        o.BlendMesh = model.blendMesh;
        o.BlendMeshLight = model.blendMeshLight;
        o.CurrentAction = static_cast<unsigned short>(model.action);
        o.PriorAction = o.CurrentAction;
        o.AnimationFrame = model.animationFrame;
        o.PriorAnimationFrame = model.animationFrame;
        o.HiddenMesh = -1;
        RenderObject(&o);
    }
};

class GameEvents final : public EventSink
{
public:
    void PlaySound(int sound, const Vec3& at) override
    {
        const float position[3] = {at[0], at[1], at[2]};
        const Audio::ScopedSoundPlace place(Audio::SoundKind::Effect, -1, position);
        PlayBuffer(static_cast<ESound>(sound));
    }

    void CallHook(std::string_view hook, const OBJECT* owner, const Vec3& at) override
    {
        const auto found = m_hooks.find(std::string(hook));
        if (found == m_hooks.end())
        {
            if (m_unknown.insert(std::string(hook)).second)
            {
                MU_LOG_ERROR(mu::log::Get("data"), "{}: no hook is named \"{}\"", SystemDataLabel, hook);
            }
            return;
        }
        found->second(owner, at);
    }

    void CreateType(const EffectTypeRef& type, const Vec3& at, const Vec3& angle, const Vec3& light) override
    {
        vec3_t position{at[0], at[1], at[2]};
        vec3_t turn{angle[0], angle[1], angle[2]};
        vec3_t color{light[0], light[1], light[2]};
        switch (type.kind)
        {
        case Data::Effects::EffectKind::Effect:
            CreateEffect(type.type, position, turn, color);
            break;
        case Data::Effects::EffectKind::Particle:
            CreateParticle(type.type, position, turn, color);
            break;
        case Data::Effects::EffectKind::Joint:
            CreateJoint(type.type, position, position, turn);
            break;
        case Data::Effects::EffectKind::Sprite:
            CreateSprite(type.type, position, 1.f, color, nullptr, turn[2]);
            break;
        }
    }

    void Add(std::string name, HookFunction hook)
    {
        m_hooks[std::move(name)] = std::move(hook);
    }

private:
    std::unordered_map<std::string, HookFunction> m_hooks;
    std::unordered_set<std::string> m_unknown;
};

struct GameSystems
{
    ModuleRegistry modules;
    GameAssets assets;
    ObjectView view;
    GameEvents events;
    GameModels models;
    GameRandomStream random;
    SystemWorld world{modules, assets};
    Data::Effects::Cues::CueLibrary cues;

    GameSystems()
    {
        AddBuiltInModules(modules);
    }
};

GameSystems& Game()
{
    static GameSystems systems;
    return systems;
}
} // namespace

void AddHook(std::string name, HookFunction hook)
{
    Game().events.Add(std::move(name), std::move(hook));
}

bool LoadGameSystems(std::string& errorMessage)
{
    std::vector<Data::Items::ItemDataIssue> issues;
    std::vector<Data::Effects::Systems::SystemSource> sources =
        Data::Effects::ReadEffectSystemFiles(Data::Effects::EffectSystemsFolder, issues);
    std::optional<std::string> cues = Data::Effects::ReadEffectCueFile(Data::Effects::EffectCuesFile, issues);
    return LoadGameSystems(std::move(sources), cues, std::move(issues), errorMessage);
}

bool LoadGameSystems(std::vector<Data::Effects::Systems::SystemSource> sources,
                     const std::optional<std::string>& cueText, std::vector<Data::Items::ItemDataIssue> issues,
                     std::string& errorMessage)
{
    const auto loadStart = std::chrono::steady_clock::now();
    Data::Effects::Systems::SystemLibrary library =
        Data::Effects::Systems::LoadSystems(sources, Game().modules.Lookup());
    issues.insert(issues.end(), library.issues.begin(), library.issues.end());
    for (const std::string_view name : g_EffectTypeCatalogue.SystemNames())
    {
        if (library.Find(name) == nullptr)
        {
            issues.push_back({Data::Items::ItemDataIssueSeverity::Fatal, "Data/Effects/EffectTypes.json",
                              Data::Items::ItemDataIssue::NoItem, Data::Items::ItemDataIssue::NoItem, std::string(name),
                              "is the system of an effect type, and no system file has that name"});
        }
    }
    Data::Effects::Cues::CueLibrary cues;
    if (cueText)
    {
        cues = Data::Effects::Cues::ReadCues(*cueText, std::string(Data::Effects::EffectCuesFile));
        issues.insert(issues.end(), cues.issues.begin(), cues.issues.end());
        Data::Effects::Cues::CheckCueSystems(cues, library, std::string(Data::Effects::EffectCuesFile), issues);
    }
    Data::LogDataIssues(SystemDataLabel, issues);
    if (Data::Items::HasFatal(issues))
    {
        errorMessage = Data::DescribeFatalIssues(SystemDataName,
                                                 std::filesystem::path(Data::Effects::EffectSystemsFolder), issues);
        return false;
    }
    const size_t count = library.systems.size();
    Game().world.Load(std::move(library));
    Game().cues = std::move(cues);
    const std::chrono::duration<double, std::milli> elapsed = std::chrono::steady_clock::now() - loadStart;
    MU_LOG_INFO(mu::log::Get("data"), "Loaded {} effect systems from {} and {} cues in {:.1f} ms", count,
                Data::Effects::EffectSystemsFolder, Game().cues.cues.size(), elapsed.count());
    return true;
}

bool ReloadGameSystems(std::string& errorMessage)
{
    if (!LoadGameSystems(errorMessage))
    {
        MU_LOG_WARN(mu::log::Get("data"), "{}: not reloaded, the loaded systems stay: {}", SystemDataLabel,
                    errorMessage);
        return false;
    }
    return true;
}

std::vector<std::filesystem::path> GameSystemFileRoots()
{
    std::vector<std::filesystem::path> roots;
    for (const std::string_view file : {Data::Effects::EffectSystemsFolder, Data::Effects::EffectCuesFile})
    {
        const std::optional<Content::Path> path = Content::Path::From(std::string(file));
        if (!path)
        {
            continue;
        }
        for (const Content::Layer& layer : Content::Layers(*path))
        {
            roots.emplace_back(Data::Paths::ToLoaderPath(layer.place.str()));
        }
    }
    return roots;
}

SystemWorld& GameSystemWorld()
{
    return Game().world;
}

Frame GameFrame()
{
    GameSystems& game = Game();
    return {FPS_ANIMATION_FACTOR, WorldTime, &game.random, &game.view, &game.events};
}

bool SpawnGameSystem(std::string_view name, const SpawnRequest& request)
{
    return Game().world.Spawn(name, request, GameFrame());
}

bool PlayForEffectCall(std::string_view system, const EffectCall& call)
{
    SpawnRequest request;
    request.origin = call.position;
    request.facing = call.angle[2];
    request.owner = call.owner;
    if (call.owner != nullptr)
    {
        request.parameters.emplace_back("owner", call.owner);
    }
    request.parameters.emplace_back("light", Components{call.light[0], call.light[1], call.light[2], 1.f});
    request.parameters.emplace_back("angle", Components{call.angle[0], call.angle[1], call.angle[2], 0.f});
    request.parameters.emplace_back("scale", Components{call.scale, 0.f, 0.f, 0.f});
    request.parameters.emplace_back("subType", Components{static_cast<float>(call.subType), 0.f, 0.f, 0.f});
    return SpawnGameSystem(system, request);
}

void UpdateGameSystems()
{
    Game().world.Update(GameFrame());
}

namespace
{
CueActor ActorOf(const OBJECT* object)
{
    if (object == nullptr)
        return {};
    return {object, {object->Position[0], object->Position[1], object->Position[2]}, object->Angle[2]};
}

bool PlayCue(const Data::Effects::Cues::CueTrigger& trigger, Data::Effects::Cues::CuePhase phase, const OBJECT* caster,
             const OBJECT* target)
{
    GameSystems& game = Game();
    const Data::Effects::Cues::Cue* cue = game.cues.Find(trigger);
    if (cue == nullptr)
        return false;
    PlayCuePhase(*cue, phase, {ActorOf(caster), ActorOf(target)}, game.world, GameFrame());
    return true;
}
} // namespace

bool HasSkillCue(int skill)
{
    return Game().cues.Find({.kind = Data::Effects::Cues::CueTrigger::Kind::Skill, .number = skill}) != nullptr;
}

bool PlaySkillCue(int skill, Data::Effects::Cues::CuePhase phase, const OBJECT* caster, const OBJECT* target)
{
    return PlayCue({.kind = Data::Effects::Cues::CueTrigger::Kind::Skill, .number = skill}, phase, caster, target);
}

bool PlayMonsterCue(int monster, int animation, Data::Effects::Cues::CuePhase phase, const OBJECT* monsterObject,
                    const OBJECT* target)
{
    return PlayCue({.kind = Data::Effects::Cues::CueTrigger::Kind::Monster, .number = monster, .animation = animation},
                   phase, monsterObject, target);
}

void DrawGameSystems()
{
    SystemWorld& world = Game().world;
    if (world.InstanceCount() == 0)
    {
        return;
    }
    Render::EffectDrawing::EffectDrawer& drawer = Render::EffectDrawing::ActiveEffectDrawer();
    world.Describe(GameFrame(), drawer, &Game().models);
    // As the effects before it leave it.
    drawer.SetState({.blend = Render::EffectDrawing::Blend::Off});
}
} // namespace Render::Effects::Systems
