// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <Mod/Part/App/PathPatternExtension.h>

#include "FeatureTransformed.h"

namespace Sketcher
{

class SketcherExport PathPattern: public Transformed, public Part::PathPatternExtension
{
    PROPERTY_HEADER_WITH_EXTENSIONS(Sketcher::PathPattern);

public:
    PathPattern();

protected:
    std::list<gp_Trsf> getTransformations() override;
};

}  // namespace Sketcher
