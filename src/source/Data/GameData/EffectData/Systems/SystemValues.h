#pragma once

#include "Data/GameData/Common/DataValues.h"

#include <array>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

// The values an effect system's file holds (docs/effect-system.md, "Values"): numbers with their units, and values
// that are constant, rolled, keyed over a life or taken from a parameter.
namespace Data::Effects::Systems
{
// Frames of the game's reference rate (ADR 0001): a file's seconds are converted on reading.
constexpr double ReferenceFramesPerSecond = 25.0;

// How long something lasts: {"frames": 8} or {"seconds": 0.32} in a file, in reference frames here.
struct Duration
{
    double referenceFrames = 0.0;

    bool operator==(const Duration&) const = default;
};

// How often something happens: {"perFrame": 2} or {"perSecond": 50} in a file, per reference frame here.
struct Rate
{
    double perReferenceFrame = 0.0;

    bool operator==(const Rate&) const = default;
};

// How many numbers a value has: one (a scale), three (a position, an angle in degrees, a colour) or four (a colour
// with alpha). Each module parameter says which it takes.
enum class ValueSize : std::uint8_t
{
    Scalar = 1,
    Vector3 = 3,
    Vector4 = 4,
};

using Components = std::array<float, 4>;

// The same numbers every time.
struct Constant
{
    Components value{};

    bool operator==(const Constant&) const = default;
};

// {"range": [min, max]}: rolled once per element, each component uniformly between its bounds.
struct Range
{
    Components min{};
    Components max{};

    bool operator==(const Range&) const = default;
};

// What a curve is keyed over.
enum class CurveDomain : std::uint8_t
{
    // The element's life, from 0 when born to 1 when it dies.
    Life,
    // The element's age in reference frames.
    Age,
    // The system's age in reference frames.
    SystemAge,
};

enum class Interpolation : std::uint8_t
{
    Linear,
    // Each key's value until the next key.
    Step,
    // Smoothstep between keys.
    Smooth,
};

struct CurveKey
{
    float at = 0.f;
    Components value{};

    bool operator==(const CurveKey&) const = default;
};

// {"curve": [[at, value], ...], "over": "life", "interpolation": "linear"}; keys in rising order of `at`.
struct Curve
{
    CurveDomain over = CurveDomain::Life;
    Interpolation interpolation = Interpolation::Linear;
    std::vector<CurveKey> keys;

    bool operator==(const Curve&) const = default;
};

// {"parameter": "light"}: a parameter of the system; `index` is its place in the system's parameters, set when the
// system is read.
struct ParameterRef
{
    std::string name;
    int index = -1;

    bool operator==(const ParameterRef&) const = default;
};

// A value a module or renderer takes (docs/effect-system.md, "Values"). A shape is the shared time shape of item
// looks (DataValues.h), in seconds of the clock.
struct Value
{
    ValueSize size = ValueSize::Scalar;
    std::variant<Constant, Range, Curve, Shape, ParameterRef> form = Constant{};

    bool operator==(const Value&) const = default;
};
} // namespace Data::Effects::Systems
