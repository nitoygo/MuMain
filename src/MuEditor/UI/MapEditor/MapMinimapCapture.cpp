#include "stdafx.h"

#ifdef _EDITOR

#include "MapMinimapCapture.h"
#include "MapEditorFileUtil.h"
#include "UI/Console/MuEditorConsoleUI.h"
#include "Core/Content/ContentStore.h"

#include "Render/Terrain/ZzzLodTerrain.h" // TerrainMapping*/TERRAIN_SIZE/TERRAIN_INDEX
#include "Render/Sprites/GlobalBitmap.h"  // Bitmaps / BITMAP_t
#include "Core/Globals/_TextureIndex.h"   // BITMAP_MAPTILE

#include <SDL3/SDL_surface.h>

#include <cstdio>
#include <vector>

extern unsigned char TerrainMappingLayer1[];
extern unsigned char TerrainMappingLayer2[];
extern float TerrainMappingAlpha[];

namespace Editor::Minimap
{
namespace
{
constexpr int kOut = 1024;                // every stock world minimap is 1024x1024
constexpr int kTileSlots = MAX_MAP_TILES; // BITMAP_MAPTILE + 0..98

struct RGB
{
    float r, g, b;
    bool valid;
};

// Average colour of a tile texture. BITMAP_t keeps the original decoded CPU-side
// pixel buffer alive for the tile's whole lifetime (it's what UploadTextureSDLGpu
// uploaded from), so this reads that directly instead of reading the GPU texture
// back - no renderer/GL dependency at all, works identically on every backend.
// Returns invalid if the slot isn't loaded.
RGB AverageTileColor(int slot)
{
    RGB out{0, 0, 0, false};
    BITMAP_t& b = Bitmaps[BITMAP_MAPTILE + slot];
    const int w = static_cast<int>(b.Width);
    const int h = static_cast<int>(b.Height);
    const int comps = (b.Components > 0) ? b.Components : 3;
    if (b.Buffer == nullptr || w < 1 || h < 1)
        return out;

    double sr = 0, sg = 0, sb = 0;
    const size_t px = static_cast<size_t>(w) * h;
    for (size_t i = 0; i < px; ++i)
    {
        sr += b.Buffer[i * comps + 0];
        sg += b.Buffer[i * comps + 1];
        sb += b.Buffer[i * comps + 2];
    }
    out.r = static_cast<float>(sr / px);
    out.g = static_cast<float>(sg / px);
    out.b = static_cast<float>(sb / px);
    out.valid = true;
    return out;
}

// Writes `rgba` (rows top first) as a PNG, a standard file the game reads for "mini_map.tga" and any image
// editor opens.
bool SavePng(const wchar_t* path, int width, int height, std::vector<BYTE>& rgba)
{
    const Content::RefreshAfterWrite refreshAfterWrite;
    SDL_Surface* surface = SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_RGBA32, rgba.data(), width * 4);
    if (surface == nullptr)
        return false;
    const bool ok = SDL_SavePNG(surface, mu_wchar_to_utf8(path).c_str());
    SDL_DestroySurface(surface);
    return ok;
}
} // namespace

bool GenerateFromTiles(int world, std::string& outMsg)
{
    // One representative colour per tile slot (averaged once).
    RGB slotColor[kTileSlots];
    for (int i = 0; i < kTileSlots; ++i)
        slotColor[i] = AverageTileColor(i);

    auto colorOf = [&](int idx, float& r, float& g, float& b)
    {
        const int l1 = TerrainMappingLayer1[idx] % kTileSlots;
        const int l2 = TerrainMappingLayer2[idx] % kTileSlots;
        float a = TerrainMappingAlpha[idx];
        if (a < 0.f)
            a = 0.f;
        else if (a > 1.f)
            a = 1.f;

        const RGB& c1 = slotColor[l1];
        const RGB& c2 = slotColor[l2];
        // Blend layer2 over layer1 by the tile's alpha, matching how it renders.
        const float r1 = c1.valid ? c1.r : 0.f, g1 = c1.valid ? c1.g : 0.f, b1 = c1.valid ? c1.b : 0.f;
        const float r2 = c2.valid ? c2.r : r1, g2 = c2.valid ? c2.g : g1, b2 = c2.valid ? c2.b : b1;
        r = r1 * (1.f - a) + r2 * a;
        g = g1 * (1.f - a) + g2 * a;
        b = b1 * (1.f - a) + b2 * a;
    };

    // Compose the image, rows top first. The game indexes the minimap by (horizontal = world Y, vertical = world X)
    // - see NewUIMiniMap.cpp:141 - with the bottom row at world X 0. So for row t (0 = top) and column c:
    //   row t     ->  world X (kOut-1-t)
    //   column c  ->  world Y
    // Building the image from the SAME (x,y) mapping the marker uses guarantees the
    // in-game position marker lands exactly on the player. No screen capture, no HUD,
    // no perspective.
    std::vector<BYTE> pixels(static_cast<size_t>(kOut) * kOut * 4);
    for (int t = 0; t < kOut; ++t)
    {
        const int wx = (kOut - 1 - t) * TERRAIN_SIZE / kOut; // world X (0..255)
        for (int c = 0; c < kOut; ++c)
        {
            const int wy = c * TERRAIN_SIZE / kOut; // world Y (0..255)
            const int idx = TERRAIN_INDEX(wx, wy);  // y*256 + x
            float r, g, b;
            colorOf(idx, r, g, b);
            BYTE* out = pixels.data() + (static_cast<size_t>(t) * kOut + c) * 4;
            out[0] = static_cast<BYTE>(r + 0.5f);
            out[1] = static_cast<BYTE>(g + 0.5f);
            out[2] = static_cast<BYTE>(b + 0.5f);
            out[3] = 255;
        }
    }

    wchar_t pngPath[128];
    swprintf_s(pngPath, L"Data\\World%d\\mini_map.png", world);
    if (!SavePng(pngPath, kOut, kOut, pixels))
    {
        outMsg = "Generate FAILED: could not write mini_map.png.";
        g_MuEditorConsoleUI.LogEditor("[MapEditor] Minimap generate failed to write mini_map.png");
        return false;
    }

    Editor::Files::MirrorNextToExe(pngPath, world);

    char buf[160];
    snprintf(buf, sizeof(buf),
             "Generated mini_map.png (1024x1024) from the map tiles, in Data\\World%d\\ and next to Main.exe.", world);
    outMsg = buf;
    g_MuEditorConsoleUI.LogEditor("[MapEditor] Generated minimap from tiles (PNG)");
    return true;
}

} // namespace Editor::Minimap

#endif // _EDITOR
