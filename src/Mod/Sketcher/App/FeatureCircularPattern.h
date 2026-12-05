// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <Mod/Part/App/CircularPatternExtension.h>

#include "FeatureTransformed.h"

namespace Sketcher
{

class SketcherExport CircularPattern: public Transformed, public Part::CircularPatternExtension
{
    PROPERTY_HEADER_WITH_EXTENSIONS(Sketcher::CircularPattern);

public:
    CircularPattern();
    using Transformed::getAxis;

protected:
    std::list<gp_Trsf> getTransformations() override;
    std::optional<gp_Ax2> getAxis(const App::PropertyLinkSub& property) const override;
};

}  // namespace Sketcher
