// SPDX-License-Identifier: LGPL-2.1-or-later

#include "FeatureMirrored.h"

#include <Precision.hxx>
#include <gp_Pln.hxx>

#include <App/Datums.h>
#include <App/ElementNamingUtils.h>
#include <Mod/Part/App/Tools.h>
#include <Mod/Part/App/Converter.h>

using namespace Sketcher;

PROPERTY_SOURCE(Sketcher::Mirrored, Sketcher::Transformed)

Mirrored::Mirrored()
{
    ADD_PROPERTY_TYPE(
        MirrorPlane,
        (nullptr),
        "Mirror",
        App::Prop_None,
        "Mirror plane or in-plane axis; defaults to local YZ"
    );
    ADD_PROPERTY_TYPE(IncludeOriginal, (false), "Mirror", App::Prop_None, "Include the original profiles");
    MirrorPlane.setScope(App::LinkScope::Global);
}

short Mirrored::mustExecute() const
{
    return MirrorPlane.isTouched() || IncludeOriginal.isTouched() || inherited::mustExecute();
}

std::list<gp_Trsf> Mirrored::getTransformations()
{
    std::list<gp_Trsf> transformations;
    if (IncludeOriginal.getValue()) {
        transformations.emplace_back();
    }
    gp_Trsf& mirror = transformations.emplace_back();
    const auto* object = MirrorPlane.getValue();
    if (!object) {
        mirror.SetMirror(gp_Ax2(gp::Origin(), gp::DX()));
    }
    else {
        const auto& names = MirrorPlane.getSubValues();
        if (names.size() > 1) {
            throw Base::ValueError("Select exactly one mirror reference");
        }
        const auto element = names.empty() ? std::string()
                                           : Data::oldElementName(names.front().c_str());
        if (freecad_cast<App::Line*>(object) || element.starts_with("Edge") || element == "H_Axis"
            || element == "V_Axis") {
            const auto axis = getPatternAxis(MirrorPlane);
            if (!axis || std::abs(axis->Direction().Z()) > Precision::Angular()
                || std::abs(axis->Location().Z()) > Precision::Confusion()) {
                throw Base::ValueError("The mirror axis must be a line in the sketch plane");
            }
            mirror.SetMirror(axis->Axis());
        }
        else {
            auto plane = getReferencePlane(MirrorPlane);
            plane.Transform(
                Base::convertTo<gp_Trsf>(App::GeoFeature::getGlobalPlacement(this).inverse())
            );
            mirror.SetMirror(plane.Position().Ax2());
        }
    }
    return transformations;
}
