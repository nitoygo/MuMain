#pragma once

// Where an item view (the <img> a window shows its 3D items through, ItemCameraTarget.h) is drawn, the
// first frames after its window opens too.
//
// RmlUi works out an element's transform only when it draws the element (Element::Render()), and the game
// measures the drawn box through that transform. A window that gets a scale while hidden (a workspace
// slot's, a theme's opening animation) has its item view, hidden until it has a frame, not drawn the frame
// after either: measured through itself it is read at its unscaled size, and the frame drawn that small is
// shown stretched over the scaled view. Its parent is drawn with the window and carries the same transform,
// so the view is measured through its parent; and while the window's document is not shown yet, under a
// transform nothing of it has been drawn with, it is not measured at all. The parent's transform is taken
// as a scale and a move, which is what the themes give windows (no rotation or skew).
#include <RmlUi/Core/Types.h>

namespace Rml
{
class Element;
} // namespace Rml

namespace UI::Items
{
// The drawn content box of `view` (window pixels), read through its parent's transform. A view with a
// transform of its own, or whose parent has no size, is read through itself (RmlBridge::DrawnContentBox()).
// False while it is not laid out, or while its document is hidden under a transform, and then the view
// shows no frame.
[[nodiscard]] bool ShownItemViewBox(Rml::Element& view, Rml::Vector2f& offset, Rml::Vector2f& size);
} // namespace UI::Items
