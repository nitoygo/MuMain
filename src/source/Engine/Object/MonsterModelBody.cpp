#include "stdafx.h"

#include "MonsterModelBody.h"

#include "Core/Math/ZzzMathLib.h"
#include "Data/GameData/MonsterData/MonsterModelDefinition.h"
#include "Engine/Object/w_CharacterInfo.h"
#include "Render/Models/ZzzBMD.h"

#include <array>

namespace Engine::Object::MonsterBody
{
namespace
{
constexpr int DefaultRightHandBone = 33;
constexpr int DefaultLeftHandBone = 42;

void SetPoint(const std::array<float, 3>& point, vec3_t target)
{
    Vector(point[0], point[1], point[2], target);
}
} // namespace

void ApplyBoundingBox(OBJECT& object, const Data::Monsters::MonsterModelBody& body)
{
    SetPoint(GetBoxMin(&body), object.BoundingBoxMin);
    SetPoint(GetBoxMax(&body), object.BoundingBoxMax);
}

std::array<float, 3> GetBoxMin(const Data::Monsters::MonsterModelBody* body)
{
    return body != nullptr && body->boxMin ? *body->boxMin : DefaultBoxMin;
}

std::array<float, 3> GetBoxMax(const Data::Monsters::MonsterModelBody* body)
{
    return body != nullptr && body->boxMax ? *body->boxMax : DefaultBoxMax;
}

void ApplyLinkBones(CHARACTER& character, const Data::Monsters::MonsterModelBody& body, const BMD& model)
{
    if (!body.linkBones)
    {
        // The model file's weapon roles, else the Biped's hands.
        const int right = model.FindAttachment("weapon.right");
        const int left = model.FindAttachment("weapon.left");
        character.Weapon[0].LinkBone = static_cast<BYTE>(right >= 0 ? right : DefaultRightHandBone);
        character.Weapon[1].LinkBone = static_cast<BYTE>(left >= 0 ? left : DefaultLeftHandBone);
        return;
    }
    for (size_t hand = 0; hand < body.linkBones->size() && hand < 2; ++hand)
    {
        const Data::BoneRef& bone = (*body.linkBones)[hand];
        const int number = bone.IsName() ? model.FindBone(bone.name) : bone.number;
        if (number >= 0)
        {
            character.Weapon[hand].LinkBone = static_cast<BYTE>(number);
        }
    }
}
} // namespace Engine::Object::MonsterBody
