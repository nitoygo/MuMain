#include "ItemViewBox.h"

#include "UI/RmlBridge/RmlElementBox.h"

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>

namespace UI::Items
{
namespace
{
// Whether `element` or one of its ancestors has a transform: what it is drawn at may then differ from
// its layout, and only drawing it tells by how much.
bool UnderTransform(const Rml::Element& element)
{
    for (const Rml::Element* node = &element; node != nullptr; node = node->GetParentNode())
    {
        if (node->GetComputedValues().has_local_transform())
            return true;
    }
    return false;
}
} // namespace

bool ShownItemViewBox(Rml::Element& view, Rml::Vector2f& offset, Rml::Vector2f& size)
{
    Rml::ElementDocument* document = view.GetOwnerDocument();
    if (document != nullptr && !document->IsVisible() && UnderTransform(view))
        return false;
    Rml::Element* parent = view.GetParentNode();
    if (parent == nullptr || view.GetComputedValues().has_local_transform())
        return UI::RmlBridge::DrawnContentBox(view, offset, size);

    const Rml::Vector2f parentLayout = parent->GetBox().GetSize(Rml::BoxArea::Border);
    if (parentLayout.x <= 0.f || parentLayout.y <= 0.f)
        return UI::RmlBridge::DrawnContentBox(view, offset, size);
    Rml::Vector2f parentOffset;
    Rml::Vector2f parentSize;
    if (!UI::RmlBridge::DrawnBox(*parent, Rml::BoxArea::Border, parentOffset, parentSize))
        return false;
    // The view has no transform of its own: the parent's scale and place map it.
    const Rml::Vector2f scale(parentSize.x / parentLayout.x, parentSize.y / parentLayout.y);
    const Rml::Vector2f local =
        view.GetAbsoluteOffset(Rml::BoxArea::Content) - parent->GetAbsoluteOffset(Rml::BoxArea::Border);
    const Rml::Vector2f layout = view.GetBox().GetSize(Rml::BoxArea::Content);
    offset = parentOffset + Rml::Vector2f(local.x * scale.x, local.y * scale.y);
    size = Rml::Vector2f(layout.x * scale.x, layout.y * scale.y);
    return size.x > 0.f && size.y > 0.f;
}
} // namespace UI::Items
