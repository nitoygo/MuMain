#pragma once

#ifdef _EDITOR

#include <string>

// Generates a top-down minimap image directly from the map's terrain tiles.
//
// This does NOT screenshot the screen - it averages each tile texture's colour and
// composes an image where pixel (x, y) maps to terrain tile (x, y), the exact same
// mapping the game uses to place the position marker (NewUIMiniMap.cpp:141). That
// makes the in-game marker land on the player by construction, with no HUD, no
// perspective and no dependence on the camera.
//
// Writes Data\World{N}\mini_map.png, 1024x1024 like every stock world minimap (and mirrors it next to Main.exe):
// the file the game reads for the minimap, which any image editor opens to touch up.
namespace Editor::Minimap
{
bool GenerateFromTiles(int world, std::string& outMsg);
}

#endif // _EDITOR
