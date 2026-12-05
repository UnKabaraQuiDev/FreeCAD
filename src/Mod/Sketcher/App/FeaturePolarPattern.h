// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <Mod/Part/App/PolarPatternExtension.h>

#include "FeatureTransformed.h"

namespace Sketcher
{

class SketcherExport PolarPattern: public Transformed, public Part::PolarPatternExtension
{
    PROPERTY_HEADER_WITH_EXTENSIONS(Sketcher::PolarPattern);

public:
    PolarPattern();

protected:
    std::list<gp_Trsf> getTransformations() override;
    gp_Ax2 getRotation() const override;
};

}  // namespace Sketcher
