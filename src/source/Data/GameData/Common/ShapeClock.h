#pragma once

#include "Data/GameData/Common/DataValues.h"

// What a shape (DataValues.h) reads at a clock: the one evaluation item looks, effect systems and the Style Editor's
// curves share, so each shows what the others draw.
namespace Data
{
constexpr double ShapeClockPi = 3.14159265358979323846;

// The angle at the clock `time` (milliseconds) of a sine that turns `radiansPerCycle` in `seconds`, as the looks in
// code wrote it: the clock times a float constant.
float ClockAngle(double radiansPerCycle, double seconds, double time);

// The value of a shape that follows the clock (wave, bounce, scroll, ramp, zigzag, frames) at the clock `time`, in
// milliseconds like WorldTime, never above its top (atMost); `from` for a shape that doesn't follow it (random, turn).
float ShapeAtClock(const Shape& shape, double time);
} // namespace Data
