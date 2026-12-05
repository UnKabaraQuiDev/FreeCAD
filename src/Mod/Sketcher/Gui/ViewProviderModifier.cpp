// SPDX-License-Identifier: LGPL-2.1-or-later

#include "ViewProviderModifier.h"

#include <App/Datums.h>
#include <App/ElementNamingUtils.h>
#include <Mod/Part/App/Tools.h>
#include <Mod/Part/App/Converter.h>
#include <Mod/Sketcher/App/Feature.h>
#include <Mod/Sketcher/App/SketchObject.h>

using namespace SketcherGui;

PROPERTY_SOURCE(SketcherGui::ViewProviderModifier, PartGui::ViewProvider2DObject)

std::vector<App::DocumentObject*> ViewProviderModifier::claimChildren() const
{
    const auto* feature = freecad_cast<Sketcher::Feature*>(getObject());
    if (!feature) {
        return {};
    }
    auto children = feature->Originals.getValues();
    for (auto* object : feature->getOutList()) {
        const auto* datum = freecad_cast<App::DatumElement*>(object);
        if ((!datum || !datum->isOriginFeature()) && !std::ranges::contains(children, object)) {
            children.push_back(object);
        }
    }
    return children;
}

bool ViewProviderModifier::showInternals() const
{
    const auto* feature = getObject<Sketcher::Feature>();
    return feature->MakeInternals.getValue() && !feature->InternalShape.getShape().isNull();
}

Part::TopoShape ViewProviderModifier::getRenderedShape() const
{
    if (!showInternals()) {
        return inherited::getRenderedShape();
    }
    const auto* feature = getObject<Sketcher::Feature>();
    auto shape = feature->InternalShape.getShape();
    shape.move(Base::convertTo<gp_Trsf>(feature->Placement.getValue()));
    return shape;
}

const char* ViewProviderModifier::getDefaultDisplayMode() const
{
    return "Flat Lines";
}

std::string ViewProviderModifier::getElement(const SoDetail* detail) const
{
    auto element = inherited::getElement(detail);
    if (!element.empty() && showInternals()) {
        element.insert(0, Sketcher::SketchObject::internalPrefix());
    }
    return element;
}

SoDetail* ViewProviderModifier::getDetail(const char* element) const
{
    const auto name = Data::oldElementName(element);
    const auto& prefix = Sketcher::SketchObject::internalPrefix();
    if (showInternals() && name.starts_with(prefix)) {
        return inherited::getDetail(name.c_str() + prefix.size());
    }
    return inherited::getDetail(element);
}
