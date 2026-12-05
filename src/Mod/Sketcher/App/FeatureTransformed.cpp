// SPDX-License-Identifier: LGPL-2.1-or-later

#include "FeatureTransformed.h"

#include <Precision.hxx>

#include <App/Document.h>
#include <Mod/Part/App/CircularPatternExtension.h>
#include <Mod/Part/App/Tools.h>
#include <Mod/Part/App/Converter.h>

using namespace Sketcher;

PROPERTY_SOURCE_ABSTRACT(Sketcher::Transformed, Sketcher::Feature)

bool Transformed::isSuppressed(int) const
{
    return false;
}

std::optional<gp_Ax2> Transformed::getPatternAxis(const App::PropertyLinkSub& property) const
{
    auto axis = Part::getAxis(property, nullptr);
    if (axis && property.getValue()) {
        const auto relative = App::GeoFeature::getGlobalPlacement(this).inverse()
            * getParentPlacement(property.getValue());
        axis->Transform(Base::convertTo<gp_Trsf>(relative));
    }
    return axis;
}

Part::TopoShape Transformed::makeProfile(const std::vector<Part::TopoShape>& profiles)
{
    const auto transformations = getTransformations();
    if (transformations.empty()) {
        throw Base::ValueError("The modifier requires a pattern reference");
    }

    const auto hasher = getDocument()->getStringHasher();
    std::vector<Part::TopoShape> instances;
    int index = 0;
    for (const auto& transformation : transformations) {
        const int occurrence = index++;
        if (isSuppressed(occurrence)) {
            continue;
        }
        gp_Dir normal = gp::DZ();
        normal.Transform(transformation);
        if (!normal.IsParallel(gp::DZ(), Precision::Angular())
            || std::abs(transformation.TranslationPart().Z()) > Precision::Confusion()) {
            throw Base::ValueError("The pattern transformation must preserve the sketch plane");
        }

        Base::Matrix4D matrix;
        Part::TopoShape::convertToMatrix(transformation, matrix);
        const auto operation = "SketchModifier" + std::to_string(occurrence);
        for (const auto& profile : profiles) {
            Part::TopoShape& instance = instances.emplace_back(getID(), hasher);
            instance.makeElementTransform(profile, matrix, operation.c_str());
        }
    }

    Part::TopoShape result(getID(), hasher);
    if (!instances.empty()) {
        result.makeElementCompound(instances);
    }
    return result;
}
