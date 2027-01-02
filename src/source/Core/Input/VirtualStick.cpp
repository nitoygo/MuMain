#include "Core/Input/VirtualStick.h"

#include <algorithm>

namespace Core::Input::VirtualStick
{
namespace
{
bool g_active = false;
float g_right = 0.f;
float g_up = 0.f;
} // namespace

void Set(float right, float up)
{
    g_right = std::clamp(right, -1.f, 1.f);
    g_up = std::clamp(up, -1.f, 1.f);
    g_active = g_right != 0.f || g_up != 0.f;
}

void Release()
{
    g_active = false;
    g_right = 0.f;
    g_up = 0.f;
}

bool Active()
{
    return g_active;
}

float Right()
{
    return g_right;
}

float Up()
{
    return g_up;
}
} // namespace Core::Input::VirtualStick
