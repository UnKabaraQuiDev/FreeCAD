// SPDX-License-Identifier: LGPL-2.1-or-later

#include "FeaturePolarPattern.h"

#include <Mod/Part/App/CircularPatternExtension.h>

using namespace Sketcher;

PROPERTY_SOURCE_WITH_EXTENSIONS(Sketcher::PolarPattern, Sketcher::Transformed)

PolarPattern::PolarPattern()
{
    Part::PolarPatternExtension::initExtension(this);
    Axis.setScope(App::LinkScope::Global);
}

std::list<gp_Trsf> PolarPattern::getTransformations()
{
    return calculateTransformations();
}

gp_Ax2 PolarPattern::getRotation() const
{
    return getPatternAxis(Axis).value_or(gp_Ax2());
}
