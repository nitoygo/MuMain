#include "stdafx.h"

#include "Render/Models/Gltf/EmbeddedTextures.h"

#include "Core/Text/Utf8.h"
#include "Core/Utilities/Log/MuLogger.h"
#include "Render/Models/Gltf/SkinnedModel.h"
#include "Render/Models/ZzzBMD.h"
#include "Render/Sprites/BitmapTextureLimits.h"
#include "Render/Sprites/GlobalBitmap.h"

#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_surface.h>
#include <turbojpeg.h>

#include <algorithm>
#include <cstring>
#include <cwctype>
#include <memory>
#include <string_view>

namespace Render::Models::Gltf
{
namespace
{
constexpr const char* PngMimeType = "image/png";
constexpr const char* JpegMimeType = "image/jpeg";

struct SurfaceDeleter
{
    void operator()(SDL_Surface* surface) const
    {
        SDL_DestroySurface(surface);
    }
};
using SurfacePointer = std::unique_ptr<SDL_Surface, SurfaceDeleter>;

bool FitsModelTexture(int width, int height, std::string& reason)
{
    if (width <= Render::Sprites::kModelTextureMaximumWidth && height <= Render::Sprites::kModelTextureMaximumHeight)
    {
        return true;
    }
    reason = "it is " + std::to_string(width) + "x" + std::to_string(height) + ", above the " +
             std::to_string(Render::Sprites::kModelTextureMaximumWidth) + "x" +
             std::to_string(Render::Sprites::kModelTextureMaximumHeight) + " texture limit";
    return false;
}

// A JPEG decoded as the OZJ textures are (TurboJPEG), opaque.
bool DecodeJpeg(const ModelImage& image, DecodedImage& decoded, std::string& reason)
{
    const std::unique_ptr<void, int (*)(tjhandle)> handle{tjInitDecompress(), tjDestroy};
    const auto* bytes = reinterpret_cast<const unsigned char*>(image.bytes.data());
    const auto size = static_cast<unsigned long>(image.bytes.size());
    int width = 0, height = 0, subsampling = 0, colorspace = 0;
    if (!handle || tjDecompressHeader3(handle.get(), bytes, size, &width, &height, &subsampling, &colorspace) != 0 ||
        width <= 0 || height <= 0)
    {
        reason = std::string("it is no readable JPEG: ") + tjGetErrorStr2(handle.get());
        return false;
    }
    if (!FitsModelTexture(width, height, reason))
    {
        return false;
    }
    decoded.rgba.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u);
    if (tjDecompress2(handle.get(), bytes, size, decoded.rgba.data(), width, 0, height, TJPF_RGBA, TJFLAG_FASTDCT) != 0)
    {
        reason = std::string("it is no readable JPEG: ") + tjGetErrorStr2(handle.get());
        return false;
    }
    decoded.width = width;
    decoded.height = height;
    decoded.hasAlpha = false;
    return true;
}
} // namespace

bool DecodeEmbeddedImage(const ModelImage& image, DecodedImage& decoded, std::string& reason)
{
    if (image.mimeType == JpegMimeType)
    {
        return DecodeJpeg(image, decoded, reason);
    }
    if (image.mimeType != PngMimeType)
    {
        reason = "its type \"" + image.mimeType + "\" is neither " + PngMimeType + " nor " + JpegMimeType;
        return false;
    }
    SDL_IOStream* stream = SDL_IOFromConstMem(image.bytes.data(), image.bytes.size());
    const SurfacePointer loaded{stream ? SDL_LoadPNG_IO(stream, true) : nullptr};
    if (!loaded)
    {
        reason = std::string("it is no readable PNG: ") + SDL_GetError();
        return false;
    }
    if (!FitsModelTexture(loaded->w, loaded->h, reason))
    {
        return false;
    }
    const SurfacePointer rgba{SDL_ConvertSurface(loaded.get(), SDL_PIXELFORMAT_RGBA32)};
    if (!rgba)
    {
        reason = std::string("it cannot be converted to RGBA: ") + SDL_GetError();
        return false;
    }
    decoded.width = rgba->w;
    decoded.height = rgba->h;
    decoded.hasAlpha = SDL_ISPIXELFORMAT_ALPHA(loaded->format);
    const std::size_t rowBytes = static_cast<std::size_t>(rgba->w) * 4u;
    decoded.rgba.resize(rowBytes * static_cast<std::size_t>(rgba->h));
    for (int row = 0; row < rgba->h; ++row)
    {
        std::memcpy(&decoded.rgba[rowBytes * static_cast<std::size_t>(row)],
                    static_cast<const std::uint8_t*>(rgba->pixels) + static_cast<std::size_t>(row) * rgba->pitch,
                    rowBytes);
    }
    return true;
}

namespace
{
// The images of a model loaded as textures on first use: each image once.
class EmbeddedTextureLoader
{
public:
    EmbeddedTextureLoader(const SkinnedModel& model, const std::wstring& modelFile, int wrap, int filter)
        : model_(model), modelFile_(modelFile), wrap_(wrap), filter_(filter),
          loaded_(model.images.size(), BITMAP_UNKNOWN), tried_(model.images.size(), false)
    {
    }

    // The texture of image `image` (-1: none), BITMAP_UNKNOWN when it cannot be used (logged once).
    GLuint Texture(int image)
    {
        if (image < 0 || image >= static_cast<int>(loaded_.size()))
        {
            return BITMAP_UNKNOWN;
        }
        if (!tried_[image])
        {
            tried_[image] = true;
            loaded_[image] = Load(model_.images[image]);
        }
        return loaded_[image];
    }

private:
    GLuint Load(const ModelImage& embedded) const
    {
        if (!embedded.file.empty())
        {
            return LoadLinked(embedded);
        }
        DecodedImage decoded;
        std::string reason;
        if (!DecodeEmbeddedImage(embedded, decoded, reason))
        {
            MU_LOG_WARN(mu::log::Get("render"), "Image {} of {} is not used, {}; its meshes keep their texture.",
                        embedded.name, Core::Text::ToUtf8(modelFile_.c_str()), reason);
            return BITMAP_UNKNOWN;
        }
        const std::wstring name = modelFile_ + L"#" + Core::Text::FromUtf8(embedded.name);
        const GLuint texture =
            Bitmaps.LoadImagePixels(name, decoded.rgba, decoded.width, decoded.height, decoded.hasAlpha,
                                    static_cast<GLuint>(filter_), static_cast<GLuint>(wrap_));
        if (texture == BITMAP_UNKNOWN)
        {
            MU_LOG_WARN(mu::log::Get("render"), "Image {} of {} could not be loaded as texture.", embedded.name,
                        Core::Text::ToUtf8(modelFile_.c_str()));
        }
        return texture;
    }

    // A linked image loads as the texture it names, sampled as a texture of that name found in a model's texture
    // folders is: a ".tga" one always sharp.
    GLuint LoadLinked(const ModelImage& linked) const
    {
        const std::wstring_view tail =
            std::wstring_view(linked.file).substr(linked.file.size() >= 4 ? linked.file.size() - 4 : 0);
        const bool tga =
            std::equal(tail.begin(), tail.end(), std::wstring_view(L".tga").begin(), std::wstring_view(L".tga").end(),
                       [](wchar_t left, wchar_t right) { return std::towlower(left) == right; });
        const GLuint texture =
            Bitmaps.LoadImage(linked.file, tga ? GL_NEAREST : static_cast<GLuint>(filter_), static_cast<GLuint>(wrap_));
        if (texture == BITMAP_UNKNOWN)
        {
            MU_LOG_WARN(mu::log::Get("render"),
                        "Image {} of {} links {}, which is not found or not readable; its meshes keep their texture.",
                        linked.name, Core::Text::ToUtf8(modelFile_.c_str()), Core::Text::ToUtf8(linked.file.c_str()));
        }
        return texture;
    }

    const SkinnedModel& model_;
    const std::wstring& modelFile_;
    int wrap_;
    int filter_;
    std::vector<GLuint> loaded_;
    std::vector<bool> tried_;
};

// The texture of a coarser LOD's mesh without a usable image of its own: that
// of the BMD mesh with the same texture name, else of the BMD mesh of its index.
GLuint LodFallbackTexture(const BMD& model, const LodMesh& mesh, int index)
{
    for (int i = 0; i < model.NumMeshs; ++i)
    {
        if (!mesh.texture.empty() && mesh.texture == model.Textures[i].FileName)
        {
            return model.IndexTexture[i];
        }
    }
    return index < model.NumMeshs ? model.IndexTexture[index] : BITMAP_UNKNOWN;
}

// A linked image that is the very file the mesh already has from its texture folders: loading it again would add a
// second reference to the same bitmap and lose the roles the folders' pass gave it (skin, hair).
bool HasLinkedFile(const SkinnedModel& skinned, int image, GLuint current)
{
    if (image < 0 || static_cast<std::size_t>(image) >= skinned.images.size() || current == BITMAP_UNKNOWN)
    {
        return false;
    }
    const ModelImage& own = skinned.images[static_cast<std::size_t>(image)];
    if (!own.bytes.empty() || own.file.empty())
    {
        return false;
    }
    const BITMAP_t* bitmap = Bitmaps.FindTexture(current);
    return bitmap != nullptr && SameTextureFile(bitmap->FileName, own.file);
}
} // namespace

bool SameTextureFile(std::wstring_view left, std::wstring_view right)
{
    const auto normal = [](wchar_t c) { return c == L'/' ? L'\\' : static_cast<wchar_t>(std::towlower(c)); };
    return std::equal(left.begin(), left.end(), right.begin(), right.end(),
                      [&normal](wchar_t a, wchar_t b) { return normal(a) == normal(b); });
}

int OpenEmbeddedTextures(BMD& model, const std::wstring& modelFile, int wrap, int filter)
{
    const SkinnedModel* skinned = SkinnedModelOf(model);
    if (!skinned)
    {
        return 0;
    }
    EmbeddedTextureLoader loader(*skinned, modelFile, wrap, filter);
    int textured = 0;
    // A mesh its texture name hides (BITMAP_HIDE, set by the folders' pass) stays hidden: its images are not loaded.
    const auto hidden = [&model](int mesh) { return mesh < model.NumMeshs && model.IndexTexture[mesh] == BITMAP_HIDE; };
    for (int mesh = 0; mesh < model.NumMeshs && mesh < static_cast<int>(skinned->meshImages.size()); ++mesh)
    {
        const int image = skinned->MaterialOf(0, mesh).image;
        if (hidden(mesh) || HasLinkedFile(*skinned, image, model.IndexTexture[mesh]))
        {
            continue;
        }
        const GLuint texture = loader.Texture(image);
        if (texture != BITMAP_UNKNOWN)
        {
            model.IndexTexture[mesh] = texture;
            ++textured;
        }
    }
    skinned->meshNormalTextures.assign(skinned->meshNormalMaps.size(), BITMAP_UNKNOWN);
    for (size_t mesh = 0; mesh < skinned->meshNormalMaps.size(); ++mesh)
    {
        if (hidden(static_cast<int>(mesh)))
        {
            continue;
        }
        skinned->meshNormalTextures[mesh] =
            loader.Texture(skinned->MaterialOf(0, static_cast<int>(mesh)).normalMap.image);
    }
    skinned->lodTextures.resize(skinned->lods.size());
    skinned->lodNormalTextures.resize(skinned->lods.size());
    for (size_t lod = 0; lod < skinned->lods.size(); ++lod)
    {
        const std::vector<LodMesh>& meshes = skinned->lods[lod];
        std::vector<unsigned int>& textures = skinned->lodTextures[lod];
        std::vector<unsigned int>& normalTextures = skinned->lodNormalTextures[lod];
        textures.resize(meshes.size());
        normalTextures.resize(meshes.size());
        for (size_t mesh = 0; mesh < meshes.size(); ++mesh)
        {
            const GLuint fallback = LodFallbackTexture(model, meshes[mesh], static_cast<int>(mesh));
            if (fallback == BITMAP_HIDE)
            {
                textures[mesh] = BITMAP_HIDE;
                normalTextures[mesh] = BITMAP_UNKNOWN;
                continue;
            }
            const MeshMaterial material = skinned->MaterialOf(static_cast<int>(lod) + 1, static_cast<int>(mesh));
            const GLuint texture =
                HasLinkedFile(*skinned, material.image, fallback) ? fallback : loader.Texture(material.image);
            textures[mesh] = texture != BITMAP_UNKNOWN ? texture : fallback;
            normalTextures[mesh] = loader.Texture(material.normalMap.image);
        }
    }
    return textured;
}
} // namespace Render::Models::Gltf
