#include "stdafx.h"

#include "ShapeClock.h"

#include <algorithm>
#include <cmath>

namespace Data
{
namespace
{
// Milliseconds, rounded to the microsecond, so 0.08 seconds count 80 milliseconds.
double Milliseconds(double seconds)
{
    return std::round(seconds * 1.0e6) / 1.0e3;
}

float UncappedAtClock(const Shape& shape, double time)
{
    const double from = shape.from;
    const double to = shape.to;
    switch (shape.kind)
    {
    case ShapeKind::Wave:
    {
        const auto amplitude = static_cast<float>((to - from) / 2.0);
        const auto middle = static_cast<float>((to + from) / 2.0);
        return sinf(ClockAngle(2.0 * ShapeClockPi, shape.seconds, time)) * amplitude + middle;
    }
    case ShapeKind::Bounce:
        return static_cast<float>(from) +
               fabsf(sinf(ClockAngle(ShapeClockPi, shape.seconds, time))) * static_cast<float>(to - from);
    case ShapeKind::Scroll:
    {
        const auto rate = static_cast<float>(shape.perSecond / 1000.0);
        return static_cast<float>(time * static_cast<double>(rate));
    }
    case ShapeKind::Ramp:
    {
        const int period = std::max(1, static_cast<int>(Milliseconds(shape.seconds)));
        const auto rate = static_cast<float>((to - from) / period);
        return static_cast<float>(from) + static_cast<float>(static_cast<long long>(time) % period) * rate;
    }
    case ShapeKind::Zigzag:
    {
        // As the code wrote it: the clock in steps of the rise, folded back at the top. A falling zigzag folds the
        // same way downwards, and one that neither rises nor falls stays at `from`.
        const double rise = std::fabs(to - from);
        if (rise == 0.0)
        {
            return static_cast<float>(from);
        }
        const double rate = rise / std::max(1.0, Milliseconds(shape.seconds));
        const auto at = static_cast<float>(std::fmod(time * rate, 2.0 * rise));
        const auto up = static_cast<float>(rise);
        const float folded = at < up ? at : static_cast<float>(2.0 * rise) - at;
        return static_cast<float>(from) + (to < from ? -folded : folded);
    }
    case ShapeKind::Frames:
    {
        const double each = std::max(1.0, Milliseconds(shape.seconds));
        const int frame = static_cast<int>(std::floor(time / each)) % std::max(1, shape.count);
        return static_cast<float>(frame) * static_cast<float>(shape.step);
    }
    case ShapeKind::Random:
    case ShapeKind::Turn:
        break;
    }
    return static_cast<float>(from);
}
} // namespace

float ClockAngle(double radiansPerCycle, double seconds, double time)
{
    const auto rate = static_cast<float>(radiansPerCycle / (seconds * 1000.0));
    return static_cast<float>(time * static_cast<double>(rate));
}

float ShapeAtClock(const Shape& shape, double time)
{
    const float value = UncappedAtClock(shape, time);
    return shape.atMost ? std::min(value, static_cast<float>(*shape.atMost)) : value;
}
} // namespace Data
