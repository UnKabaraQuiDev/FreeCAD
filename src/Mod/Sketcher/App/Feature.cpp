// SPDX-License-Identifier: LGPL-2.1-or-later

#include "Feature.h"

#include <algorithm>

#include <BRepAdaptor_Surface.hxx>
#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <Precision.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>

#include <App/Application.h>
#include <App/Datums.h>
#include <App/Document.h>
#include <App/ElementNamingUtils.h>
#include <App/GeoFeatureGroupExtension.h>
#include <Mod/Part/App/PartPyCXX.h>
#include <Mod/Part/App/Tools.h>
#include <Mod/Part/App/Converter.h>

#include "SketchObject.h"

using namespace Sketcher;

PROPERTY_SOURCE_ABSTRACT(Sketcher::Feature, Part::Part2DObject)

namespace
{

bool samePlane(const Base::Placement& relative)
{
    Base::Vector3d normal;
    relative.getRotation().multVec(Base::Vector3d(0, 0, 1), normal);
    return std::abs(relative.getPosition().z) <= Precision::Confusion()
        && gp_Dir(normal.x, normal.y, normal.z).IsParallel(gp::DZ(), Precision::Angular());
}

void checkPlanar(const Part::TopoShape& shape)
{
    if (shape.isNull()) {
        return;
    }
    Bnd_Box bounds;
    BRepBndLib::AddOptimal(shape.getShape(), bounds, false, false);
    if (!bounds.IsVoid()
        && (std::abs(bounds.CornerMin().Z()) > Precision::Confusion()
            || std::abs(bounds.CornerMax().Z()) > Precision::Confusion())) {
        throw Base::ValueError("Sketch modifier geometry must lie in its sketch plane");
    }
}

Part::TopoShape getProfileShape(
    const Part::Feature& profile,
    const std::vector<std::string>& names,
    bool keepFaces
)
{
    if (names.empty()) {
        const auto& shape = profile.Shape.getShape();
        return shape.isNull() ? shape : shape.located(TopLoc_Location());
    }

    std::vector<Part::TopoShape> components;
    std::vector<Part::TopoShape> edges;
    for (const auto& name : names) {
        const auto shape
            = Part::Feature::getTopoShape(&profile, Part::ShapeOption::NeedSubElement, name.c_str());
        if (shape.isNull()) {
            throw Base::ValueError("A selected sketch subelement is missing");
        }
        switch (shape.shapeType()) {
            case TopAbs_FACE: {
                if (keepFaces) {
                    components.push_back(shape);
                    break;
                }
                const auto wires = shape.getSubTopoShapes(TopAbs_WIRE);
                components.insert(components.end(), wires.begin(), wires.end());
                break;
            }
            case TopAbs_EDGE:
                edges.push_back(shape);
                break;
            case TopAbs_WIRE:
            case TopAbs_VERTEX:
                components.push_back(shape);
                break;
            default:
                throw Base::ValueError("Select sketch faces, wires, edges, or vertices");
        }
    }

    const auto hasher = profile.getDocument()->getStringHasher();
    if (!edges.empty()) {
        components.push_back(Part::TopoShape(profile.getID(), hasher).makeElementWires(edges));
    }
    Part::TopoShape result(profile.getID(), hasher);
    result.makeElementCompound(components);
    return result;
}

}  // namespace

Feature::Feature()
{
    ADD_PROPERTY_TYPE(Originals, (nullptr), "Modifier", App::Prop_None, "Input planar profiles");
    ADD_PROPERTY_TYPE(
        ProfileSubelements,
        (nullptr),
        "Modifier",
        App::Prop_None,
        "Selected faces, wires, edges, or vertices of the input profiles"
    );
    ADD_PROPERTY_TYPE(
        MakeInternals,
        (true),
        "Internal Geometry",
        App::Prop_None,
        "Enables selection of closed profiles as input for operations"
    );
    ADD_PROPERTY_TYPE(
        InternalShape,
        (Part::TopoShape()),
        "Internal Geometry",
        static_cast<App::PropertyType>(App::Prop_Output | App::Prop_ReadOnly | App::Prop_Hidden),
        "Closed faces and open wires of the profile"
    );
    registerElementCache(SketchObject::internalPrefix(), &InternalShape);
    Originals.setScope(App::LinkScope::Global);
    ProfileSubelements.setScope(App::LinkScope::Global);
    Placement.setStatus(App::Property::ReadOnly, true);
}

void Feature::setupObject()
{
    inherited::setupObject();
    const auto preferences = App::GetApplication().GetParameterGroupByPath(
        "User parameter:BaseApp/Preferences/Mod/Sketcher"
    );
    MakeInternals.setValue(preferences->GetBool("MakeInternals", true));
}

short Feature::mustExecute() const
{
    return Originals.isTouched() || ProfileSubelements.isTouched() || MakeInternals.isTouched()
        || inherited::mustExecute();
}

bool Feature::requiresCoplanarInputs() const
{
    return true;
}

Base::Placement Feature::getProfilePlacement(const Part::Feature& first) const
{
    return App::GeoFeature::getGlobalPlacement(&first);
}

App::DocumentObjectExecReturn* Feature::execute()
{
    const auto previousPlacement = Placement.getValue();
    try {
        auto originals = Originals.getValues();
        const auto& sectionObjects = ProfileSubelements.getValues();
        const auto sectionNames = ProfileSubelements.getSubValues(true);
        for (auto* object : sectionObjects) {
            if (!std::ranges::contains(originals, object)) {
                originals.push_back(object);
            }
        }
        if (originals.empty()) {
            throw Base::ValueError("A sketch modifier requires at least one input profile");
        }

        const auto* first = freecad_cast<Part::Feature*>(originals.front());
        if (!first) {
            throw Base::TypeError("Sketch modifier inputs must be Sketches or Part2DObjects");
        }

        const auto parentPlacement = getParentPlacement(this);
        auto placement = getProfilePlacement(*first);
        if (positionBySupport()) {
            const auto attached = parentPlacement * Placement.getValue();
            if (!samePlane(placement.inverse() * attached)) {
                throw Base::ValueError("The attachment must lie in the modifier's plane");
            }
            placement = attached;
        }
        else {
            Placement.setValueIfChanged(parentPlacement.inverse() * placement);
        }
        const auto inverse = placement.inverse();

        std::vector<Part::TopoShape> profiles;
        for (const auto* object : originals) {
            const auto* profile = freecad_cast<Part::Feature*>(object);
            if (!profile) {
                throw Base::TypeError("Sketch modifier inputs must be Sketches or Part2DObjects");
            }
            const auto global = App::GeoFeature::getGlobalPlacement(profile);
            const auto relative = inverse * global;
            if (requiresCoplanarInputs() && !samePlane(relative)) {
                throw Base::ValueError("Sketch modifier inputs must be coplanar");
            }

            std::vector<std::string> names;
            for (std::size_t i = 0; i < sectionObjects.size(); ++i) {
                if (sectionObjects[i] == object && !sectionNames[i].empty()) {
                    names.push_back(sectionNames[i]);
                }
            }
            if (!profile->isDerivedFrom<Part::Part2DObject>()
                && (requiresCoplanarInputs() || names.empty())) {
                throw Base::TypeError("Select planar profiles or, for projection, shape subelements");
            }
            Part::TopoShape shape = getProfileShape(*profile, names, !requiresCoplanarInputs());
            if (shape.isNull()) {
                continue;
            }
            if (requiresCoplanarInputs() || names.empty()) {
                checkPlanar(shape);
            }
            shape.move(Base::convertTo<gp_Trsf>(relative));
            profiles.push_back(std::move(shape));
        }

        auto extensionResult = executeExtensions();
        if (extensionResult != StdReturn) {
            Placement.setValueIfChanged(previousPlacement);
            return extensionResult;
        }

        auto result = makeProfile(profiles);
        checkPlanar(result);
        result.Tag = getID();
        Part::TopoShape internals;
        if (MakeInternals.getValue() && !result.isNull()) {
            internals = SketchObject::buildProfileInternals(
                result,
                getID(),
                getDocument()->getStringHasher(),
                false
            );
            if (!internals.isNull()) {
                std::vector<Part::TopoShape> elements {internals};
                for (TopExp_Explorer vertices(result.getShape(), TopAbs_VERTEX, TopAbs_EDGE);
                     vertices.More();
                     vertices.Next()) {
                    elements.emplace_back(vertices.Current(), getID(), result.Hasher);
                }
                if (elements.size() > 1) {
                    internals.makeElementCompound(elements);
                }
            }
        }
        InternalShape.setValue(internals);
        Shape.setValue(result);
        return StdReturn;
    }
    catch (const Base::Exception& error) {
        Placement.setValueIfChanged(previousPlacement);
        return new App::DocumentObjectExecReturn(error.what(), this);
    }
    catch (const Standard_Failure& error) {
        Placement.setValueIfChanged(previousPlacement);
        return new App::DocumentObjectExecReturn(error.GetMessageString(), this);
    }
}

App::ElementNamePair Feature::getElementName(const char* name, ElementNameType type) const
{
    const auto& prefix = SketchObject::internalPrefix();
    if (!name || !Data::oldElementName(name).starts_with(prefix)) {
        return inherited::getElementName(name, type);
    }

    const auto& shape = InternalShape.getShape();
    const auto element = Data::isMappedElement(name) ? name : name + prefix.size();
    auto result = type == ElementNameType::Export
        ? getExportElementName(shape, element)
        : _getElementName(element, shape.getElementName(element));
    if (!result.oldName.empty()) {
        result.oldName.insert(0, prefix);
        if (const auto dot = result.newName.rfind('.'); dot != std::string::npos) {
            result.newName.replace(dot + 1, std::string::npos, result.oldName);
        }
    }
    return result;
}

App::DocumentObject* Feature::getSubObject(
    const char* name,
    PyObject** pyObject,
    Base::Matrix4D* matrix,
    bool transform,
    int depth
) const
{
    const auto& prefix = SketchObject::internalPrefix();
    if (!name || !Data::oldElementName(name).starts_with(prefix)) {
        return inherited::getSubObject(name, pyObject, matrix, transform, depth);
    }

    Base::Matrix4D local;
    auto& accumulated = matrix ? *matrix : local;
    if (transform) {
        accumulated *= Placement.getValue().toMatrix();
    }

    if (pyObject) {
        const auto& internal = InternalShape.getShape();
        const auto element = Data::isMappedElement(name) ? name : name + prefix.size();
        auto shape = internal.getSubTopoShape(element, true);
        if (shape.isNull()) {
            return nullptr;
        }
        shape.transformShape(accumulated, false, true);
        *pyObject = Py::new_reference_to(Part::shape2pyshape(shape));
    }
    return const_cast<Feature*>(this);
}

Base::Placement Feature::getParentPlacement(const App::DocumentObject* object)
{
    if (const auto* parent = App::GeoFeatureGroupExtension::getGroupOfObject(object)) {
        return parent->getExtensionByType<App::GeoFeatureGroupExtension>()->globalGroupPlacement();
    }
    return {};
}

gp_Pln Feature::getReferencePlane(const App::PropertyLinkSub& reference)
{
    auto* object = reference.getValue();
    if (!object) {
        throw Base::ValueError("Select a plane or planar face");
    }

    const auto toGlobal = Base::convertTo<gp_Trsf>(getParentPlacement(object));
    if (const auto* datum = freecad_cast<App::Plane*>(object)) {
        gp_Pln plane(
            Base::convertTo<gp_Pnt>(datum->getBasePoint()),
            Base::convertTo<gp_Dir>(datum->getDirection())
        );
        plane.Transform(toGlobal);
        return plane;
    }

    const auto& names = reference.getSubValues();
    if (names.size() > 1) {
        throw Base::ValueError("Select exactly one plane or planar face");
    }
    const auto shape = Part::Feature::getTopoShape(
        object,
        Part::ShapeOption::NeedSubElement | Part::ShapeOption::Transform,
        names.empty() ? nullptr : names.front().c_str()
    );
    if (!shape.isNull() && shape.shapeType() == TopAbs_FACE) {
        BRepAdaptor_Surface surface(TopoDS::Face(shape.getShape()));
        if (surface.GetType() == GeomAbs_Plane) {
            auto plane = surface.Plane();
            plane.Transform(toGlobal);
            return plane;
        }
    }
    throw Base::ValueError("The reference must be a plane or planar face");
}
