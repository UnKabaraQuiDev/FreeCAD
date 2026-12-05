// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "Feature.h"

namespace Sketcher
{

class SketcherExport Project: public Feature
{
    using inherited = Feature;
    PROPERTY_HEADER_WITH_OVERRIDE(Sketcher::Project);

public:
    Project();

    App::PropertyLinkSub ProjectPlane;

    short mustExecute() const override;

protected:
    bool requiresCoplanarInputs() const override;
    Base::Placement getProfilePlacement(const Part::Part2DObject& first) const override;
    Part::TopoShape makeProfile(const std::vector<Part::TopoShape>& profiles) override;
};

}  // namespace Sketcher
