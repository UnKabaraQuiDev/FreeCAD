// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <Mod/Part/App/Part2DObject.h>

#include <Mod/Sketcher/SketcherGlobal.h>

class gp_Pln;

namespace Sketcher
{

class SketcherExport Feature: public Part::Part2DObject
{
    using inherited = Part::Part2DObject;
    PROPERTY_HEADER_WITH_OVERRIDE(Sketcher::Feature);

public:
    Feature();

    App::PropertyLinkList Originals;
    App::PropertyLinkSubList ProfileSubelements;
    App::PropertyBool MakeInternals;
    Part::PropertyPartShape InternalShape;

    short mustExecute() const override;
    App::DocumentObjectExecReturn* execute() override;
    App::ElementNamePair getElementName(const char* name, ElementNameType type = Normal) const override;
    App::DocumentObject* getSubObject(
        const char* name,
        PyObject** pyObject,
        Base::Matrix4D* matrix,
        bool transform,
        int depth
    ) const override;
    const char* getViewProviderName() const override
    {
        return "SketcherGui::ViewProviderModifier";
    }

protected:
    void setupObject() override;
    virtual bool requiresCoplanarInputs() const;
    virtual Base::Placement getProfilePlacement(const Part::Feature& first) const;
    virtual Part::TopoShape makeProfile(const std::vector<Part::TopoShape>& profiles) = 0;
    static Base::Placement getParentPlacement(const App::DocumentObject* object);
    static gp_Pln getReferencePlane(const App::PropertyLinkSub& reference);
};

}  // namespace Sketcher
