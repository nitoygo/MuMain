#pragma once

// A gamepad's buttons as virtual-key codes, so the key bindings, the key state and the Controls tab take them as
// they take keys. The values are Windows' own for an Xbox controller (VK_GAMEPAD_A and on), used on every platform;
// other controllers' buttons map by place (the bottom face button is PadA). The triggers and the two sticks'
// directions count as buttons once pushed far enough (Core::Input::Gamepad).
namespace Core::Input
{
inline constexpr int PadA = 0xC3;
inline constexpr int PadB = 0xC4;
inline constexpr int PadX = 0xC5;
inline constexpr int PadY = 0xC6;
inline constexpr int PadRB = 0xC7;
inline constexpr int PadLB = 0xC8;
inline constexpr int PadLT = 0xC9;
inline constexpr int PadRT = 0xCA;
inline constexpr int PadUp = 0xCB;
inline constexpr int PadDown = 0xCC;
inline constexpr int PadLeft = 0xCD;
inline constexpr int PadRight = 0xCE;
inline constexpr int PadMenu = 0xCF;
inline constexpr int PadView = 0xD0;
inline constexpr int PadL3 = 0xD1;
inline constexpr int PadR3 = 0xD2;
inline constexpr int PadLSUp = 0xD3;
inline constexpr int PadLSDown = 0xD4;
inline constexpr int PadLSRight = 0xD5;
inline constexpr int PadLSLeft = 0xD6;
inline constexpr int PadRSUp = 0xD7;
inline constexpr int PadRSDown = 0xD8;
inline constexpr int PadRSRight = 0xD9;
inline constexpr int PadRSLeft = 0xDA;
inline constexpr int PadFirst = PadA;
inline constexpr int PadLast = PadRSLeft;

[[nodiscard]] constexpr bool IsPadKey(int virtualKey)
{
    return virtualKey >= PadFirst && virtualKey <= PadLast;
}
} // namespace Core::Input
