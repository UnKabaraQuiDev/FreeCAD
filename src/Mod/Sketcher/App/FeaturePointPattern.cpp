// SPDX-License-Identifier: LGPL-2.1-or-later

#include "FeaturePointPattern.h"

#include <Mod/Part/App/Tools.h>
#include <Mod/Part/App/Converter.h>

using namespace Sketcher;

PROPERTY_SOURCE_WITH_EXTENSIONS(Sketcher::PointPattern, Sketcher::Transformed)

PointPattern::PointPattern()
{
    Part::PointPatternExtension::initExtension(this);
    PointObject.setScope(App::LinkScope::Global);
}

std::list<gp_Trsf> PointPattern::getTransformations()
{
    auto transforms = calculateTransformations();
    if (transforms.empty()) {
        return transforms;
    }

    const auto pointToProfile = Base::convertTo<gp_Trsf>(
        App::GeoFeature::getGlobalPlacement(this).inverse()
        * getParentPlacement(PointObject.getValue())
    );
    for (auto& transform : transforms) {
        if (RelativeToFirst.getValue()) {
            gp_Pnt point(transform.TranslationPart());
            point.Transform(pointToProfile);
            transform.SetTranslationPart(gp_Vec(point.XYZ()));
        }
        else {
            gp_Vec offset(transform.TranslationPart());
            offset.Transform(pointToProfile);
            transform.SetTranslationPart(offset);
        }
    }
    return transforms;
}
