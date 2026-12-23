#pragma once

#include "EffectRecorder.h"

#include <string>

// What the effect passes draw in a frame, as the effect drawer, the model drawer and the renderer receive it: the draw
// recordings of docs/effect-system.md. A recording proves what the player sees, wherever the effect lives (the pools
// or an effect system), so it holds across a move into a system.
namespace DrawRecorder
{
// Runs the game's effect passes of a frame in the main scene's order on a map without water (culling, effect
// shadows, joints, effects, blurs, sprites, particles, points, after-effects). Each draw the passes describe becomes
// one value of `record`, its path `<prefix>draw.<n>`, n counting from 0 in draw order; null records nothing and only
// draws, so what drawing changes in the pools happens either way.
//
// While it draws, every model slot has meshes that hold nothing, so a model reaches the model drawer as a loaded one
// would; the drawers and the renderer only record, so nothing is drawn.
void DrawFrame(EffectRecorder::Record* record, const std::string& prefix);
} // namespace DrawRecorder
