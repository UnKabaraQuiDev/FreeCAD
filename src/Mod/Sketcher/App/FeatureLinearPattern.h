// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <Mod/Part/App/LinearPatternExtension.h>

#include "FeatureTransformed.h"

namespace Sketcher
{

class SketcherExport LinearPattern: public Transformed, public Part::LinearPatternExtension
{
    PROPERTY_HEADER_WITH_EXTENSIONS(Sketcher::LinearPattern);

public:
    LinearPattern();

protected:
    std::list<gp_Trsf> getTransformations() override;
    gp_Dir getDirectionFromProperty(const App::PropertyLinkSub& property) const override;
    bool isSuppressed(int index) const override;
};

}  // namespace Sketcher
