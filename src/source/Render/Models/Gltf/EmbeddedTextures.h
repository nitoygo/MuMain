#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

class BMD;

namespace Render::Models::Gltf
{
struct ModelImage;

// An embedded image decoded to RGBA8, rows top first.
struct DecodedImage
{
    int width = 0;
    int height = 0;
    // The file has an alpha channel (the texture then blends, like a .tga one).
    bool hasAlpha = false;
    std::vector<std::uint8_t> rgba;
};

// Decodes a PNG or JPEG image a model file carries (a JPEG is opaque, as an
// OZJ texture is). False, with the reason, for another type, an image that
// cannot be read or one above the bitmap size limit
// (Render/Sprites/BitmapTextureLimits.h).
bool DecodeEmbeddedImage(const ModelImage& image, DecodedImage& decoded, std::string& reason);

// Gives every mesh of `model` (loaded from a glTF binary) whose material has
// an image that image as texture (BMD::IndexTexture): an image the file carries
// is loaded under the name "<modelFile>#<image name>", a linked one as the
// texture it names (ModelImage::file), through the texture packs and mounts.
// A mesh without one, or whose image cannot be used (logged), keeps the
// texture it has. Returns the number of meshes that got an image. Also sets the textures of the coarser LODs' meshes
// (SkinnedModel::lodTextures): their image, else the texture of the BMD mesh
// with the same texture name, else that of the BMD mesh of the same index -
// so it runs after the BMD's textures were opened - and loads the normal maps
// of the meshes of every LOD (SkinnedModel::meshNormalTextures,
// lodNormalTextures). A mesh its texture name hides (BITMAP_HIDE) stays hidden, and a mesh that already has the
// file its linked image names (found in the model's texture folders) keeps it: nothing more is loaded for either.
int OpenEmbeddedTextures(BMD& model, const std::wstring& modelFile, int wrap, int filter);

// Whether two content paths ("Data\Player\x.jpg") name the same file: compared ignoring case, either slash.
bool SameTextureFile(std::wstring_view left, std::wstring_view right);
} // namespace Render::Models::Gltf
