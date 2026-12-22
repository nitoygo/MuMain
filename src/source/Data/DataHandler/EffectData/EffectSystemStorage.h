#pragma once

#include "Data/GameData/EffectData/Systems/SystemJson.h"
#include "Data/GameData/ItemData/ItemDataIssue.h"

#include <string_view>
#include <vector>

// Reads the effect system files (docs/effect-system.md): one JSON file per system below Data/Effects/Systems, in a
// folder per domain. The content's mounts apply, so a file of the same path in Override replaces the shipped one.
namespace Data::Effects
{
// Data/Effects/Systems, as a content path.
constexpr std::string_view EffectSystemsFolder = "Data/Effects/Systems";

// Every .json file below `folder`, its name the file's name without ".json", in path order. A file that can't be read
// is a fatal issue.
std::vector<Systems::SystemSource> ReadEffectSystemFiles(std::string_view folder,
                                                         std::vector<Items::ItemDataIssue>& issues);
} // namespace Data::Effects
