#include "stdafx.h"

#include "Render/Effects/Systems/SystemRuntime.h"

#include "Core/Utilities/Random.h"

#include <cstdlib>

// The game's random stream for effect systems: the CRT stream the C++ effects draw from, so a system moved from C++
// rolls as the code did. A file of its own, so the runtime links without the game.
namespace Render::Effects::Systems
{
int GameRandomStream::Below(int count)
{
    return count <= 1 ? 0 : Random::Rand() % count;
}

float GameRandomStream::Unit()
{
    return static_cast<float>(Random::Rand()) / static_cast<float>(RAND_MAX);
}
} // namespace Render::Effects::Systems
