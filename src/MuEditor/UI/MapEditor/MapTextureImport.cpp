#include "stdafx.h"

#ifdef _EDITOR

#include "MapTextureImport.h"
#include "MapEditorFileUtil.h"

#include "Core/Globals/_TextureIndex.h"  // BITMAP_MAPTILE
#include "Render/Sprites/GlobalBitmap.h" // GL_LINEAR / GL_REPEAT
#include "Render/Textures/ZzzTexture.h"  // LoadBitmap
#include "UI/Console/MuEditorConsoleUI.h"
#include "Core/Content/ContentStore.h"
#include "Data/GameData/MapData/MapTable.h"
#include "World/MapInfra/MapManager.h"

#include <algorithm>
#include <cstdio>
#include <cwctype>
#include <filesystem>
#include <vector>

namespace fs = std::filesystem;

namespace Editor::TextureImport
{
namespace
{
// The current map's ExtTiles and the tile index ExtTile01 loads into (Data/Maps/Maps.json).
Data::Maps::MapTiles CurrentMapTiles()
{
    return Data::Maps::g_MapTable.FindTiles(gMapManager.WorldActive);
}

// An OZJ is a 24-byte header, then the JPEG (Render/Textures/TextureForms.h).
constexpr size_t OZJ_HEADER_BYTES = 24;

std::wstring ToLower(std::wstring s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](wchar_t c) { return (wchar_t)towlower(c); });
    return s;
}

// ExtTile01..09 are zero-padded, ExtTile10 on are not (matches the client's
// CreateTerrain naming).
std::wstring ExtTileBaseName(int i)
{
    wchar_t buf[16];
    if (i < 10)
        swprintf_s(buf, L"ExtTile0%d", i);
    else
        swprintf_s(buf, L"ExtTile%d", i);
    return buf;
}

std::wstring WorldFolder(int world)
{
    return L"Data\\World" + std::to_wstring(world);
}

// First ExtTile index (1..the map's extTiles) with no file yet, or -1 if all are taken.
int FindFreeExtIndex(int world)
{
    const std::wstring folder = WorldFolder(world);
    for (int i = 1; i <= CurrentMapTiles().extTiles; ++i)
    {
        const std::wstring base = folder + L"\\" + ExtTileBaseName(i);
        std::error_code ec;
        if (!fs::exists(base + L".OZJ", ec) && !fs::exists(base + L".jpg", ec) && !fs::exists(base + L".ozj", ec))
            return i;
    }
    return -1;
}

// MSVC's STL has a non-standard std::ifstream/ofstream(std::wstring, ...)
// extension; libstdc++ (GCC/MinGW) has no such overload, so this must use
// the wide-path FILE* API (_wfopen) that the rest of the Map Editor's file
// I/O already uses, rather than iostreams, to build with both compilers.
std::vector<unsigned char> ReadFile(const std::wstring& path)
{
    FILE* fp = _wfopen(path.c_str(), L"rb");
    if (fp == nullptr)
        return {};

    fseek(fp, 0, SEEK_END);
    const long size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (size <= 0)
    {
        fclose(fp);
        return {};
    }

    std::vector<unsigned char> data(static_cast<size_t>(size));
    const size_t read = fread(data.data(), 1, data.size(), fp);
    fclose(fp);
    if (read != data.size())
        return {};
    return data;
}

// Writes the ExtTile's JPEG for the target slot from a .jpg/.jpeg (copied as it is) or a .ozj (the JPEG behind
// its header). Returns false on any unsupported input or write error.
bool WriteExtTileJpeg(const std::wstring& destJpeg, const std::wstring& sourcePath)
{
    const Content::RefreshAfterWrite refreshAfterWrite;
    const std::wstring ext = ToLower(fs::path(sourcePath).extension().wstring());
    const std::vector<unsigned char> src = ReadFile(sourcePath);
    size_t skip = 0;
    if (ext == L".ozj")
        skip = OZJ_HEADER_BYTES;
    else if (ext != L".jpg" && ext != L".jpeg")
        return false;
    if (src.size() <= skip)
        return false;

    FILE* out = _wfopen(destJpeg.c_str(), L"wb");
    if (out == nullptr)
        return false;
    const bool ok = fwrite(src.data() + skip, 1, src.size() - skip, out) == src.size() - skip;
    fclose(out);
    return ok;
}
} // namespace

int UseTextureFile(int world, const std::wstring& sourcePath)
{
    const int i = FindFreeExtIndex(world);
    if (i < 0)
    {
        g_MuEditorConsoleUI.LogEditor("[MapEditor] Import failed: all ExtTile slots of this map (extTiles) are used");
        return -1;
    }

    std::error_code ec;
    fs::create_directories(WorldFolder(world), ec);

    const std::wstring destJpeg = WorldFolder(world) + L"\\" + ExtTileBaseName(i) + L".jpg";
    if (!WriteExtTileJpeg(destJpeg, sourcePath))
    {
        g_MuEditorConsoleUI.LogEditor("[MapEditor] Import failed: source must be a .jpg/.jpeg or .ozj file");
        return -1;
    }

    // Load it live into the matching tile slot (LoadBitmap prepends Data\\, so pass
    // the world-relative name).
    const int tileIndex = Data::Maps::ExtTileId(CurrentMapTiles().layout, i);
    const std::wstring relative = L"World" + std::to_wstring(world) + L"\\" + ExtTileBaseName(i) + L".jpg";
    if (!LoadBitmap(relative.c_str(), BITMAP_MAPTILE + tileIndex, GL_LINEAR, GL_REPEAT, false))
    {
        g_MuEditorConsoleUI.LogEditor("[MapEditor] Import: file written but failed to load as a texture");
        return -1;
    }

    // The palette/terrain read this slot through a quick-cache that may have cached
    // it as "empty" (it was polled every frame while unused). Invalidate that entry
    // so the freshly loaded texture shows immediately instead of only after a reload.
    Bitmaps.RefreshCacheEntry(BITMAP_MAPTILE + tileIndex);

    char msg[128];
    snprintf(msg, sizeof(msg), "[MapEditor] Imported texture into slot %d (ExtTile%02d)", tileIndex, i);
    g_MuEditorConsoleUI.LogEditor(msg);
    return tileIndex;
}

bool PickImageFile(std::wstring& outPath)
{
    return Editor::Files::PickFileToOpen(L"Textures (*.jpg;*.jpeg;*.ozj)\0*.jpg;*.jpeg;*.ozj\0All Files\0*.*\0",
                                         L"Select a texture to import (JPEG or OZJ)", outPath);
}

} // namespace Editor::TextureImport

#endif // _EDITOR
