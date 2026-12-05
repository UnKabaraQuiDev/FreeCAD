// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <Mod/Part/App/PointPatternExtension.h>

#include "FeatureTransformed.h"

namespace Sketcher
{

class SketcherExport PointPattern: public Transformed, public Part::PointPatternExtension
{
    PROPERTY_HEADER_WITH_EXTENSIONS(Sketcher::PointPattern);

public:
    PointPattern();

protected:
    std::list<gp_Trsf> getTransformations() override;
};

}  // namespace Sketcher
