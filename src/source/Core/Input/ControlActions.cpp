#include "Core/Input/ControlActions.h"

#include <algorithm>
#include <vector>

namespace Core::Input::ControlActions
{
namespace
{
// A handful of controls at most: small lists beat a map.
std::vector<int> g_pressed;
std::vector<int> g_held;

bool Contains(const std::vector<int>& list, int action)
{
    return std::find(list.begin(), list.end(), action) != list.end();
}
} // namespace

void Press(int action)
{
    if (!Contains(g_pressed, action))
        g_pressed.push_back(action);
    if (!Contains(g_held, action))
        g_held.push_back(action);
}

void Release(int action)
{
    std::erase(g_held, action);
}

void ReleaseAll()
{
    g_held.clear();
    g_pressed.clear();
}

bool WasPressed(int action)
{
    return Contains(g_pressed, action);
}

bool IsHeld(int action)
{
    return Contains(g_held, action);
}

void ClearPressed()
{
    g_pressed.clear();
}
} // namespace Core::Input::ControlActions
