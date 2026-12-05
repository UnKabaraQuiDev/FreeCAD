// SPDX-License-Identifier: LGPL-2.1-or-later

#include "FeaturePathPattern.h"

using namespace Sketcher;

PROPERTY_SOURCE_WITH_EXTENSIONS(Sketcher::PathPattern, Sketcher::Transformed)

PathPattern::PathPattern()
{
    Part::PathPatternExtension::initExtension(this);
    Path.setScope(App::LinkScope::Global);
    VerticalAxis.setScope(App::LinkScope::Global);
    TangentAxis.setScope(App::LinkScope::Global);
}

std::list<gp_Trsf> PathPattern::getTransformations()
{
    return calculateTransformations();
}
