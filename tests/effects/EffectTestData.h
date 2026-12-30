#pragma once

#include "Data/DataHandler/EffectData/EffectTypeStorage.h"
#include "Data/GameData/EffectData/EffectCreateParams.h"

#include <filesystem>
#include <span>
#include <string>
#include <vector>

// The shipped effect catalogue (src/bin/Data/Effects) and the effect registry
// as the game builds it from it, for the effect tests. Compiled once for them
// as mu_test_effect_data, which defines MU_TEST_DATA_DIR.
namespace EffectTestData
{
// src/bin/Data/Effects.
std::filesystem::path ShippedEffectDirectory();

const Data::Effects::EffectTypesLoadResult& ShippedTypes();

// The effect systems as the game loads them on the loading screen: the shipped catalogue in g_EffectTypeCatalogue
// (so CreateEffect plays a type's system), the shipped systems and cues, and the files of the model slots their mesh
// renderers draw. Done once; BuildShippedRegistry does it too. A system that draws a model with no slot here fails
// the test.
void LoadShippedSystems();

// The registry as the game builds it on the loading screen, without the
// creation values of `withoutCreationValuesOf` (so their legacy cases run
// while they are still in ZzzEffect.cpp) and with `extraRows` in place of the
// rows of their types. A type in `withoutCreationValuesOf` that has no row
// fails the test: both sides of a comparison would run its legacy case.
void BuildShippedRegistry(std::span<const int> withoutCreationValuesOf = {},
                          std::span<const Data::Effects::EffectTypeCreateParams> extraRows = {});
// The part names of an effect model whose meshes the shipped catalogue names by part.
struct EffectModelParts
{
    int type = 0;
    short meshCount = 0;
    std::vector<std::string> names;
};

// The part names of the effect models whose meshes the shipped catalogue names
// by part, read once from the files the game opens into their slots, so the
// recorder resolves those names as the game does. A type that names a part
// and has no file here fails the test.
const std::vector<EffectModelParts>& ShippedEffectModelParts();
} // namespace EffectTestData
