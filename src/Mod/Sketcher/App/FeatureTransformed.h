// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <list>
#include <optional>

#include <gp_Ax2.hxx>
#include <gp_Trsf.hxx>

#include "Feature.h"

namespace Sketcher
{

class SketcherExport Transformed: public Feature
{
    PROPERTY_HEADER_WITH_OVERRIDE(Sketcher::Transformed);

protected:
    Part::TopoShape makeProfile(const std::vector<Part::TopoShape>& profiles) override;
    virtual std::list<gp_Trsf> getTransformations() = 0;
    virtual bool isSuppressed(int index) const;
    std::optional<gp_Ax2> getPatternAxis(const App::PropertyLinkSub& property) const;
};

}  // namespace Sketcher
