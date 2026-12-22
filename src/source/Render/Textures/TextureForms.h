#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The files a texture is stored as. The game asks for a texture by a ".jpg" or ".tga" name, as the original models
// and code name it; the file is a standard image (".jpg", ".png") or MU's own wrapper of one (".OZJ": a JPEG behind
// a 24-byte header; ".OZT": a 32-bit TGA behind a 4-byte header, rows bottom up).
namespace Render::Textures
{
enum class TextureEncoding
{
    Jpeg,
    Png,
    MuJpeg,
    MuTga,
};

struct TextureForm
{
    std::wstring path;
    TextureEncoding encoding;
};

// The forms a texture asked for as `name` can be stored in, the one tried first first: the standard image, then
// MU's. "X.jpg" is X.jpg or X.OZJ; "X.tga" is X.png or X.OZT; empty for any other name. The extension is matched in
// any case.
std::vector<TextureForm> FormsOf(const std::wstring& name);

// FormsOf for a UTF-8 name: the names of its forms, the standard one first.
std::vector<std::string> FormNamesOf(std::string_view name);

// How the file at `path` is encoded, by its extension (any case); nullopt for a file that is no texture form.
std::optional<TextureEncoding> EncodingOf(const std::wstring& path);

// The name the game asks for the texture stored as `path`, the inverse of FormsOf: X.png and X.OZT are "X.tga",
// X.jpg and X.OZJ are "X.jpg"; nullopt for a file that is no texture form.
std::optional<std::wstring> AskedNameOf(const std::wstring& path);

// Each stored copy of the texture asked for as `name`, the one read first first: for each place that can hold it (a
// texture pack, Override, the content's own files: Content::Layers), its standard form, then MU's. A name outside the
// content gives its forms that are files on disk.
std::vector<TextureForm> StoredCopies(const std::wstring& name);
} // namespace Render::Textures
