#include "stdafx.h"

#include "CueJson.h"

#include "Data/GameData/Common/DataJson.h"
#include "Data/GameData/MonsterData/MonsterAnimations.h"

#include <algorithm>
#include <array>
#include <map>
#include <set>
#include <utility>

namespace Data::Effects::Cues
{
namespace
{
using Items::ItemDataIssue;
using Items::ItemDataIssueSeverity;
using Json::OrderedJson;

constexpr std::array<std::string_view, CuePhaseCount> PhaseNames = {"cast", "travel", "hit", "loop", "end"};
constexpr std::array<std::string_view, 2> RoleNames = {"caster", "target"};

// Skill and monster numbers travel as 16-bit words.
constexpr int MaxTriggerNumber = 65535;

std::string Describe(const CueTrigger& trigger)
{
    if (trigger.kind == CueTrigger::Kind::Skill)
        return "skill " + std::to_string(trigger.number);
    return "monster " + std::to_string(trigger.number) + " " + Monsters::GetMonsterAnimationName(trigger.animation);
}

class Reader
{
public:
    Reader(std::string path, std::vector<ItemDataIssue>& issues) : m_path(std::move(path)), m_issues(issues) {}

    void Fatal(const std::string& field, const std::string& message)
    {
        m_fatal = true;
        Add(ItemDataIssueSeverity::Fatal, field, message);
    }

    void Warning(const std::string& field, const std::string& message)
    {
        Add(ItemDataIssueSeverity::Warning, field, message);
    }

    void Known(const OrderedJson& json, const Json::KeySet& keys, const std::string& prefix)
    {
        Json::WarnAboutUnknownKeys(json, keys, prefix, [this](const std::string& field, const std::string& message)
                                   { Warning(field, message); });
    }

    // Whether a fatal problem was found since the last call.
    bool TakeFatal()
    {
        return std::exchange(m_fatal, false);
    }

    bool ReadCue(const OrderedJson& json, const std::string& prefix, Cue& cue)
    {
        if (!json.is_object())
        {
            Fatal(prefix, "must be an object");
            return false;
        }
        Known(json, {"id", "trigger", "phases"}, prefix + ".");
        if (!json.contains("id") || !json["id"].is_string() ||
            !Systems::IsDottedName(json["id"].get_ref<const std::string&>()))
        {
            Fatal(prefix + ".id", "must be a dotted name (\"skill.deathStab\")");
        }
        else
        {
            cue.id = json["id"].get<std::string>();
        }
        ReadTrigger(json, prefix + ".trigger", cue.trigger);
        ReadPhases(json, prefix + ".phases", cue);
        return !TakeFatal();
    }

private:
    std::string m_path;
    std::vector<ItemDataIssue>& m_issues;
    bool m_fatal = false;

    void Add(ItemDataIssueSeverity severity, const std::string& field, const std::string& message)
    {
        m_issues.push_back({severity, m_path, ItemDataIssue::NoItem, ItemDataIssue::NoItem, field, message});
    }

    void ReadTrigger(const OrderedJson& cue, const std::string& field, CueTrigger& trigger)
    {
        if (!cue.contains("trigger") || !cue["trigger"].is_object())
        {
            Fatal(field, "must be an object with \"skill\", or \"monster\" and \"action\"");
            return;
        }
        const OrderedJson& json = cue["trigger"];
        Known(json, {"skill", "monster", "action"}, field + ".");
        const bool skill = json.contains("skill");
        const bool monster = json.contains("monster");
        if (skill == monster)
        {
            Fatal(field, "must have one of \"skill\" and \"monster\"");
            return;
        }
        const auto addFatal = [this](const std::string& name, const std::string& message) { Fatal(name, message); };
        if (skill)
        {
            trigger.kind = CueTrigger::Kind::Skill;
            Json::ReadWholeNumberInRange(json["skill"], field + ".skill", 0, MaxTriggerNumber, trigger.number,
                                         addFatal);
            if (json.contains("action"))
                Fatal(field + ".action", "is for a monster's trigger");
            return;
        }
        trigger.kind = CueTrigger::Kind::Monster;
        Json::ReadWholeNumberInRange(json["monster"], field + ".monster", 0, MaxTriggerNumber, trigger.number,
                                     addFatal);
        const std::optional<int> animation =
            json.contains("action") && json["action"].is_string()
                ? Monsters::FindMonsterAnimation(json["action"].get_ref<const std::string&>())
                : std::nullopt;
        if (!animation)
        {
            Fatal(field + ".action", "must be a monster animation's name (\"attack1\")");
            return;
        }
        trigger.animation = *animation;
    }

    void ReadPhases(const OrderedJson& cue, const std::string& field, Cue& result)
    {
        if (!cue.contains("phases") || !cue["phases"].is_object() || cue["phases"].empty())
        {
            Fatal(field, "must be an object of at least one phase (cast, travel, hit, loop, end)");
            return;
        }
        for (const auto& [name, steps] : cue["phases"].items())
        {
            const std::string prefix = field + "." + name;
            const std::optional<CuePhase> phase = FindCuePhase(name);
            if (!phase)
            {
                Fatal(prefix, "is not a phase (cast, travel, hit, loop, end)");
                continue;
            }
            if (!steps.is_array() || steps.empty())
            {
                Fatal(prefix, "must be a list of at least one step");
                continue;
            }
            std::vector<CueStep>& out = result.phases[static_cast<std::size_t>(*phase)];
            for (std::size_t i = 0; i < steps.size(); ++i)
                ReadStep(steps[i], prefix + "[" + std::to_string(i) + "]", out.emplace_back());
        }
    }

    void ReadStep(const OrderedJson& json, const std::string& prefix, CueStep& step)
    {
        if (!json.is_object())
        {
            Fatal(prefix, "must be an object");
            return;
        }
        Known(json, {"system", "hook", "at", "parameters"}, prefix + ".");
        const bool system = json.contains("system");
        const bool hook = json.contains("hook");
        if (system == hook)
        {
            Fatal(prefix, "must have one of \"system\" and \"hook\"");
            return;
        }
        if (system)
        {
            if (!json["system"].is_string() || !Systems::IsDottedName(json["system"].get_ref<const std::string&>()))
                Fatal(prefix + ".system", "must be a system's dotted name");
            else
                step.system = json["system"].get<std::string>();
        }
        else if (!json["hook"].is_string() || json["hook"].get_ref<const std::string&>().empty())
        {
            Fatal(prefix + ".hook", "must be a hook's name");
        }
        else
        {
            step.hook = json["hook"].get<std::string>();
        }
        if (json.contains("at"))
        {
            const std::optional<CueRole> role =
                json["at"].is_string() ? FindCueRole(json["at"].get_ref<const std::string&>()) : std::nullopt;
            if (!role)
                Fatal(prefix + ".at", "must be \"caster\" or \"target\"");
            else
                step.at = *role;
        }
        if (!json.contains("parameters"))
            return;
        const OrderedJson& parameters = json["parameters"];
        if (!parameters.is_object())
        {
            Fatal(prefix + ".parameters", "must be an object of parameter names to roles");
            return;
        }
        if (hook && !parameters.empty())
        {
            Fatal(prefix + ".parameters", "is for a system's step: a hook gets the object it is at");
            return;
        }
        for (const auto& [name, role] : parameters.items())
        {
            const std::optional<CueRole> found =
                role.is_string() ? FindCueRole(role.get_ref<const std::string&>()) : std::nullopt;
            if (!found)
                Fatal(prefix + ".parameters." + name, "must be \"caster\" or \"target\"");
            else
                step.parameters.push_back({name, *found});
        }
    }
};
} // namespace

std::string_view NameOf(CuePhase phase)
{
    return PhaseNames[static_cast<std::size_t>(phase)];
}

std::optional<CuePhase> FindCuePhase(std::string_view name)
{
    const auto found = std::ranges::find(PhaseNames, name);
    if (found == PhaseNames.end())
        return std::nullopt;
    return static_cast<CuePhase>(found - PhaseNames.begin());
}

std::string_view NameOf(CueRole role)
{
    return RoleNames[static_cast<std::size_t>(role)];
}

std::optional<CueRole> FindCueRole(std::string_view name)
{
    const auto found = std::ranges::find(RoleNames, name);
    if (found == RoleNames.end())
        return std::nullopt;
    return static_cast<CueRole>(found - RoleNames.begin());
}

const Cue* CueLibrary::Find(const CueTrigger& trigger) const
{
    const auto found = std::ranges::find(cues, trigger, &Cue::trigger);
    return found == cues.end() ? nullptr : &*found;
}

CueLibrary ReadCues(std::string_view text, const std::string& path)
{
    CueLibrary library;
    Reader reader(path, library.issues);
    const OrderedJson json = OrderedJson::parse(text, nullptr, false);
    if (json.is_discarded() || !json.is_object())
    {
        reader.Fatal("", "is not a JSON object");
        return library;
    }
    reader.Known(json, {"formatVersion", "cues"}, "");
    if (!json.contains("formatVersion") || json["formatVersion"] != CueFormatVersion)
    {
        reader.Fatal("formatVersion", "must be " + std::to_string(CueFormatVersion));
        return library;
    }
    if (!json.contains("cues") || !json["cues"].is_array())
    {
        reader.Fatal("cues", "must be a list");
        return library;
    }
    reader.TakeFatal();
    std::set<std::string, std::less<>> ids;
    std::map<std::string, std::string> triggers;
    const OrderedJson& cues = json["cues"];
    for (std::size_t i = 0; i < cues.size(); ++i)
    {
        const std::string prefix = "cues[" + std::to_string(i) + "]";
        Cue cue;
        if (!reader.ReadCue(cues[i], prefix, cue))
            continue;
        if (!ids.insert(cue.id).second)
        {
            reader.Fatal(prefix + ".id", "\"" + cue.id + "\" is the id of an earlier cue");
            reader.TakeFatal();
            continue;
        }
        const auto [earlier, added] = triggers.try_emplace(Describe(cue.trigger), cue.id);
        if (!added)
        {
            reader.Fatal(prefix + ".trigger", Describe(cue.trigger) + " is the trigger of \"" + earlier->second + "\"");
            reader.TakeFatal();
            continue;
        }
        library.cues.push_back(std::move(cue));
    }
    return library;
}

void CheckCueSystems(const CueLibrary& cues, const Systems::SystemLibrary& systems, const std::string& path,
                     std::vector<Items::ItemDataIssue>& issues)
{
    for (const Cue& cue : cues.cues)
    {
        for (std::size_t phase = 0; phase < CuePhaseCount; ++phase)
        {
            for (const CueStep& step : cue.phases[phase])
            {
                if (step.system.empty())
                    continue;
                const std::string field = cue.id + "." + std::string(PhaseNames[phase]);
                const Systems::SystemAsset* system = systems.Find(step.system);
                if (system == nullptr)
                {
                    issues.push_back({ItemDataIssueSeverity::Fatal, path, ItemDataIssue::NoItem, ItemDataIssue::NoItem,
                                      field, "starts \"" + step.system + "\", and no system file has that name"});
                    continue;
                }
                for (const CueParameter& parameter : step.parameters)
                {
                    const auto declared =
                        std::ranges::find(system->parameters, parameter.name, &Systems::ParameterDecl::name);
                    if (declared == system->parameters.end() || declared->type != Systems::ParameterType::Object)
                    {
                        issues.push_back({ItemDataIssueSeverity::Fatal, path, ItemDataIssue::NoItem,
                                          ItemDataIssue::NoItem, field + ".parameters." + parameter.name,
                                          "\"" + step.system + "\" declares no object parameter of that name"});
                    }
                }
            }
        }
    }
}
} // namespace Data::Effects::Cues
