#include "ScopedItemDrawScale.h"

#include <utility>

namespace Render::Items
{
namespace
{
// Only the main thread draws items.
float s_itemDrawScale = 1.f;
} // namespace

float ItemDrawScale()
{
    return s_itemDrawScale;
}

ScopedItemDrawScale::ScopedItemDrawScale(float scale) : m_previous(std::exchange(s_itemDrawScale, scale)) {}

ScopedItemDrawScale::~ScopedItemDrawScale()
{
    s_itemDrawScale = m_previous;
}
} // namespace Render::Items
