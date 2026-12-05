// SPDX-License-Identifier: LGPL-2.1-or-later

#include "FeatureLinearPattern.h"

#include <Mod/Part/App/PatternConstants.h>

using namespace Sketcher;

PROPERTY_SOURCE_WITH_EXTENSIONS(Sketcher::LinearPattern, Sketcher::Transformed)

LinearPattern::LinearPattern()
{
    Part::LinearPatternExtension::initExtension(this);
    Direction.setScope(App::LinkScope::Global);
    Direction2.setScope(App::LinkScope::Global);
}

std::list<gp_Trsf> LinearPattern::getTransformations()
{
    if (static_cast<long long>(Occurrences.getValue()) * Occurrences2.getValue()
        > Part::PatternConstants::MaximumOccurrences) {
        throw Base::ValueError("The linear pattern has too many occurrences");
    }
    return calculateTransformations(gp_Vec(1, 0, 0), gp_Vec(0, 1, 0));
}

gp_Dir LinearPattern::getDirectionFromProperty(const App::PropertyLinkSub& property) const
{
    const auto axis = getPatternAxis(property);
    if (!axis) {
        throw Base::ValueError("Select a linear pattern direction");
    }
    return axis->Direction();
}

bool LinearPattern::isSuppressed(int index) const
{
    return isInstanceSuppressed(index);
}
