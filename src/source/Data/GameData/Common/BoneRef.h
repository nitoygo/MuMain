#pragma once

#include "Data/GameData/Common/MeshLimits.h"

#include <string>
#include <utility>

namespace Data
{
// A bone of a model: its number, or its name in the model (a glTF joint's node name, a BMD bone's name). What uses it
// turns a name into the number of the model at hand.
struct BoneRef
{
    int number = -1;
    std::string name;

    BoneRef() = default;
    // Implicit, so a number still reads as a bone.
    BoneRef(int bone) : number(bone) {} // NOLINT(google-explicit-constructor)
    explicit BoneRef(std::string boneName) : name(std::move(boneName)) {}

    [[nodiscard]] bool IsName() const
    {
        return !name.empty();
    }
    bool operator==(const BoneRef&) const = default;
    bool operator==(int bone) const
    {
        return name.empty() && number == bone;
    }
};

// What a bone name a model doesn't have turns into: a number no bone has, so nothing goes at it.
inline constexpr int NoSuchBone = MaxModelBones;
} // namespace Data
