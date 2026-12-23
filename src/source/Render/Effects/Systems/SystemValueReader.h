#pragma once

#include "Render/Effects/Systems/SystemRuntime.h"

#include <cstdint>

namespace Render::Effects::Systems
{
// Evaluates one Value of a module (docs/effect-system.md, "Values") for an element or for the system.
//
// A range rolls from the frame's random stream at an element's birth, in component order; after birth it takes its
// numbers from the element's seed, so a range in an update stage stays the same for the element over its life
// without storing it. `salt` keeps two ranges of one element apart.
class ValueReader
{
public:
    ValueReader() = default;
    ValueReader(const Data::Effects::Systems::Value* value, std::uint32_t salt);

    bool IsSet() const
    {
        return m_value != nullptr;
    }

    Components At(const ElementRange& range, int element) const;
    // An element's value after its birth, for code that only reads the elements (a renderer).
    Components AtElement(const Elements& elements, int element, const Instance& instance, const Frame& frame) const;
    // Without an element (spawn and event steps): a curve over life reads 0, a range rolls from the stream.
    Components AtSystem(const Instance& instance, const Frame& frame) const;
    float ScalarAt(const ElementRange& range, int element) const
    {
        return At(range, element)[0];
    }

private:
    Components Evaluate(const Instance& instance, const Frame& frame, float life, float age, bool roll,
                        std::uint32_t seed) const;

    const Data::Effects::Systems::Value* m_value = nullptr;
    std::uint32_t m_salt = 0;
};

// A curve's value at `at`.
Components SampleCurve(const Data::Effects::Systems::Curve& curve, float at);

// A number from 0 to 1 from a seed, a salt and a component, the same every time.
float HashUnit(std::uint32_t seed, std::uint32_t salt, std::uint32_t component);
} // namespace Render::Effects::Systems
