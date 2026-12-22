#include "stdafx.h"

#include "ItemTextureFiles.h"

#include "Render/Textures/TextureForms.h"

#include <algorithm>
#include <array>
#include <cctype>

namespace Data::Items
{
namespace
{
constexpr std::string_view HiddenTexturePrefix = "hid";
} // namespace

bool EqualsIgnoringCase(std::string_view left, std::string_view right)
{
    return left.size() == right.size() &&
           std::equal(
               left.begin(), left.end(), right.begin(), [](char a, char b)
               { return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b)); });
}

bool EndsWithIgnoringCase(std::string_view text, std::string_view ending)
{
    return text.size() >= ending.size() && EqualsIgnoringCase(text.substr(text.size() - ending.size()), ending);
}

bool IsHiddenTexture(std::string_view textureFileName)
{
    return textureFileName.starts_with(HiddenTexturePrefix);
}

std::vector<std::string> GetStoredTextureFileNames(std::string_view textureFileName)
{
    return Render::Textures::FormNamesOf(textureFileName);
}
} // namespace Data::Items
