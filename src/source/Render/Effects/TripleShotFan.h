#pragma once

#include <array>
#include <span>

// The fan of arrows a Triple Shot draws: each arrow's turn from the caster's facing, in degrees (#779).
namespace Render::Effects::TripleShotFan
{
// Three arrows: straight ahead and one on each side.
inline constexpr std::array<float, 3> ThreeArrows{0.f, 15.f, -15.f};
// Four arrows, two on each side: the best bows and crossbows, and Triple Shot Mastery's extra arrow.
inline constexpr std::array<float, 4> FourArrows{5.f, 15.f, -5.f, -15.f};

// The arrows of a Triple Shot. `bestBow`: the caster holds one of the bows or crossbows that always shoot four.
// `mastery`: the shot is Triple Shot Mastery, which adds the fourth arrow to any bow.
[[nodiscard]] constexpr std::span<const float> Arrows(bool bestBow, bool mastery)
{
    if (bestBow || mastery)
        return FourArrows;
    return ThreeArrows;
}
} // namespace Render::Effects::TripleShotFan
