#pragma once

#include "Data/GameData/Common/DataJson.h"
#include "Data/GameData/EffectData/Systems/SystemAsset.h"
#include "Data/GameData/ItemData/ItemDataIssue.h"

#include <span>
#include <string>
#include <vector>

// Reads effect system files (docs/effect-system.md, "Writing a system"). The runtime lists the files through the
// content layer and hands their text here, so reading needs no disk and no runtime.
namespace Data::Effects::Systems
{
// One system file: its name (the file name without ".json"), where it came from for messages, and its text.
struct SystemSource
{
    std::string name;
    std::string path;
    std::string text;
};

struct SystemLibrary
{
    std::vector<SystemAsset> systems;
    std::vector<Items::ItemDataIssue> issues;

    // The system named `name`; null when there is none.
    const SystemAsset* Find(std::string_view name) const;
};

// Reads every source: `extends` applied, each module checked against its spec, names checked across systems
// (an `extends` or a spawned system that does not exist). A source later in `sources` replaces an earlier one of the
// same name (the override folder after the shipped files). A system with a fatal problem is left out.
SystemLibrary LoadSystems(std::span<const SystemSource> sources, const ModuleLookup& modules);

// One system's JSON, with `extends` already applied, into `system`; false after a fatal problem. Unknown fields are
// warnings.
bool ReadSystemJson(const Json::OrderedJson& json, const std::string& name, const std::string& path,
                    const ModuleLookup& modules, SystemAsset& system, std::vector<Items::ItemDataIssue>& issues);

// `child` over `parent`: each top-level field of the child replaces the parent's, except `parameters`, merged by
// parameter name, and `emitters`, merged by emitter name (an emitter of both gets the child's fields over the
// parent's, a new one is added). Module lists are replaced whole: a stage reads in the order written.
Json::OrderedJson ApplyExtends(const Json::OrderedJson& parent, const Json::OrderedJson& child);

// Whether `name` is a system, emitter or cue name: dot-separated words, each starting with a lower-case letter, then
// letters and digits ("skill.deathStab.cast").
bool IsDottedName(std::string_view name);
} // namespace Data::Effects::Systems
