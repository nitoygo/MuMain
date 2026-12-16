#include <doctest.h>

#include "Render/Effects/TripleShotFan.h"

#include <algorithm>

namespace Fan = Render::Effects::TripleShotFan;

TEST_CASE("Triple Shot draws three arrows with an ordinary bow")
{
    const auto arrows = Fan::Arrows(false, false);
    CHECK(arrows.size() == 3);
    CHECK(std::ranges::equal(arrows, Fan::ThreeArrows));
}

// #779: the original client draws a fourth arrow for Triple Shot Mastery.
TEST_CASE("Triple Shot Mastery adds the fourth arrow to any bow")
{
    CHECK(Fan::Arrows(false, true).size() == 4);
    CHECK(Fan::Arrows(true, true).size() == 4);
}

TEST_CASE("The best bows draw four arrows without the mastery")
{
    CHECK(std::ranges::equal(Fan::Arrows(true, false), Fan::FourArrows));
}

TEST_CASE("Each fan is balanced around the caster's facing")
{
    for (const auto& fan : {std::span<const float>(Fan::ThreeArrows), std::span<const float>(Fan::FourArrows)})
    {
        float sum = 0.f;
        for (const float turn : fan)
            sum += turn;
        CHECK(sum == doctest::Approx(0.f));
    }
}
