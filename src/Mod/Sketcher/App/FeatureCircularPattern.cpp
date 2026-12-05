// SPDX-License-Identifier: LGPL-2.1-or-later

#include "FeatureCircularPattern.h"

#include <iterator>

using namespace Sketcher;

PROPERTY_SOURCE_WITH_EXTENSIONS(Sketcher::CircularPattern, Sketcher::Transformed)

CircularPattern::CircularPattern()
{
    Part::CircularPatternExtension::initExtension(this);
    Axis.setScope(App::LinkScope::Global);
    BinormalAxis.setScope(App::LinkScope::Global);
}

std::list<gp_Trsf> CircularPattern::getTransformations()
{
    auto transforms = calculateTransformations();
    if (StartAtShape.getValue() && transforms.size() > 1
        && std::next(transforms.begin())->Form() == gp_Identity) {
        // The zero-radius ring already includes the original occurrence.
        transforms.pop_front();
    }
    return transforms;
}

std::optional<gp_Ax2> CircularPattern::getAxis(const App::PropertyLinkSub& property) const
{
    return getPatternAxis(property);
}
