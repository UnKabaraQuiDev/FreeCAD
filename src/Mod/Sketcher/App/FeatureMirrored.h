// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "FeatureTransformed.h"

namespace Sketcher
{

class SketcherExport Mirrored: public Transformed
{
    using inherited = Transformed;
    PROPERTY_HEADER_WITH_OVERRIDE(Sketcher::Mirrored);

public:
    Mirrored();

    App::PropertyLinkSub MirrorPlane;
    App::PropertyBool IncludeOriginal;

    short mustExecute() const override;

protected:
    std::list<gp_Trsf> getTransformations() override;
};

}  // namespace Sketcher
