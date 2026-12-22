#pragma once

#include <string>
#include <string_view>
#include <vector>

// File name rules of the models and their textures, shared by the loader
// messages, the model file checks and the tests.
namespace Data::Items
{
bool EqualsIgnoringCase(std::string_view left, std::string_view right);
bool EndsWithIgnoringCase(std::string_view text, std::string_view ending);

// Meshes whose texture name starts with "hid" are not drawn; their texture
// is never loaded.
bool IsHiddenTexture(std::string_view textureFileName);

// The file names a .jpg or .tga texture is stored as, the standard image first
// (Render/Textures/TextureForms.h): "Sword01.jpg" is Sword01.jpg or
// Sword01.OZJ, "hair.tga" hair.png or hair.OZT. Empty for other file types.
std::vector<std::string> GetStoredTextureFileNames(std::string_view textureFileName);
} // namespace Data::Items
