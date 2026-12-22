#include "stdafx.h"

#include "Render/Textures/PngImage.h"

#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_surface.h>

#include <cstring>
#include <memory>

namespace Render::Textures
{
namespace
{
struct SurfaceCloser
{
    void operator()(SDL_Surface* surface) const noexcept
    {
        SDL_DestroySurface(surface);
    }
};
using Surface = std::unique_ptr<SDL_Surface, SurfaceCloser>;
} // namespace

bool DecodePng(std::span<const std::uint8_t> file, int maxWidth, int maxHeight, PngImage& image, std::string& error)
{
    SDL_IOStream* stream = SDL_IOFromConstMem(file.data(), file.size());
    const Surface loaded{stream != nullptr ? SDL_LoadPNG_IO(stream, true) : nullptr};
    if (!loaded)
    {
        error = std::string("no readable PNG: ") + SDL_GetError();
        return false;
    }
    if (loaded->w <= 0 || loaded->h <= 0 || loaded->w > maxWidth || loaded->h > maxHeight)
    {
        error = "image size " + std::to_string(loaded->w) + "x" + std::to_string(loaded->h) + ", at most " +
                std::to_string(maxWidth) + "x" + std::to_string(maxHeight);
        return false;
    }
    const Surface rgba{SDL_ConvertSurface(loaded.get(), SDL_PIXELFORMAT_RGBA32)};
    if (!rgba)
    {
        error = std::string("cannot be converted to RGBA: ") + SDL_GetError();
        return false;
    }
    image.width = rgba->w;
    image.height = rgba->h;
    image.hasAlpha = SDL_ISPIXELFORMAT_ALPHA(loaded->format);
    const std::size_t rowBytes = static_cast<std::size_t>(rgba->w) * 4u;
    image.rgba.resize(rowBytes * static_cast<std::size_t>(rgba->h));
    for (int row = 0; row < rgba->h; ++row)
    {
        std::memcpy(image.rgba.data() + static_cast<std::size_t>(row) * rowBytes,
                    static_cast<const std::uint8_t*>(rgba->pixels) + static_cast<std::size_t>(row) * rgba->pitch,
                    rowBytes);
    }
    return true;
}
} // namespace Render::Textures
