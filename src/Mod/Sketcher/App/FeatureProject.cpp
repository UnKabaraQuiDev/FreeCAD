// SPDX-License-Identifier: LGPL-2.1-or-later

#include "FeatureProject.h"

#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeVertex.hxx>
#include <BRep_Tool.hxx>
#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>
#include <Precision.hxx>
#include <TopExp.hxx>
#include <GeomProjLib.hxx>
#include <Geom_Plane.hxx>
#include <Geom_TrimmedCurve.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Vertex.hxx>
#include <gp_Pln.hxx>

#include <App/Document.h>
#include <Mod/Part/App/Tools.h>
#include <Mod/Part/App/TopoShapeMapper.h>

using namespace Sketcher;

PROPERTY_SOURCE(Sketcher::Project, Sketcher::Feature)

Project::Project()
{
    ADD_PROPERTY_TYPE(ProjectPlane, (nullptr), "Projection", App::Prop_None, "Target plane or planar face");
    ProjectPlane.setScope(App::LinkScope::Global);
}

short Project::mustExecute() const
{
    return ProjectPlane.isTouched() || inherited::mustExecute();
}

bool Project::requiresCoplanarInputs() const
{
    return false;
}

Base::Placement Project::getProfilePlacement(const Part::Part2DObject&) const
{
    const gp_Ax3 target = getReferencePlane(ProjectPlane).Position();
    gp_Trsf toLocal;
    toLocal.SetTransformation(target);
    return Base::convertTo<Base::Placement>(toLocal.Inverted());
}

Part::TopoShape Project::makeProfile(const std::vector<Part::TopoShape>& profiles)
{
    const Handle(Geom_Plane) xy = new Geom_Plane(gp::XOY());
    const auto hasher = getDocument()->getStringHasher();
    std::vector<Part::TopoShape> edges;
    std::vector<Part::TopoShape> components;
    for (const auto& profile : profiles) {
        for (const auto& edge : profile.getSubTopoShapes(TopAbs_EDGE)) {
            double first;
            double last;
            auto curve = BRep_Tool::Curve(TopoDS::Edge(edge.getShape()), first, last);
            if (curve.IsNull()) {
                throw Base::ValueError("The input contains an edge without a curve");
            }
            const Handle(Geom_TrimmedCurve) trimmed = new Geom_TrimmedCurve(curve, first, last);
            auto projected = GeomProjLib::ProjectOnPlane(trimmed, xy, gp::DZ(), true);
            if (projected.IsNull()) {
                throw Base::ValueError("An input edge collapses on the projection plane");
            }
            BRepBuilderAPI_MakeEdge builder(projected, first, last);
            if (!builder.IsDone()) {
                throw Base::ValueError("An input edge collapses on the projection plane");
            }
            auto shape = builder.Edge();
            GProp_GProps properties;
            BRepGProp::LinearProperties(shape, properties);
            if (properties.Mass() <= Precision::Confusion()) {
                throw Base::ValueError("An input edge collapses on the projection plane");
            }

            shape.Orientation(edge.getShape().Orientation());
            Part::ShapeMapper mapper;
            mapper.insert(Part::MappingStatus::Modified, edge.getShape(), shape);
            TopoDS_Vertex sourceStart;
            TopoDS_Vertex sourceEnd;
            TopoDS_Vertex projectedStart;
            TopoDS_Vertex projectedEnd;
            TopExp::Vertices(TopoDS::Edge(edge.getShape()), sourceStart, sourceEnd, true);
            TopExp::Vertices(shape, projectedStart, projectedEnd, true);
            mapper.insert(Part::MappingStatus::Modified, sourceStart, projectedStart);
            mapper.insert(Part::MappingStatus::Modified, sourceEnd, projectedEnd);
            edges.emplace_back(getID(), hasher)
                .makeShapeWithElementMap(shape, mapper, {edge}, "SketchProject");
        }
        for (TopExp_Explorer vertices(profile.getShape(), TopAbs_VERTEX, TopAbs_EDGE);
             vertices.More();
             vertices.Next()) {
            const auto& vertex = TopoDS::Vertex(vertices.Current());
            auto point = BRep_Tool::Pnt(vertex);
            point.SetZ(0);
            const auto projected = BRepBuilderAPI_MakeVertex(point).Vertex();
            const auto source = profile.getSubTopoShape(TopAbs_VERTEX, profile.findShape(vertex));
            Part::ShapeMapper mapper;
            mapper.insert(Part::MappingStatus::Modified, vertex, projected);
            components.emplace_back(getID(), hasher)
                .makeShapeWithElementMap(projected, mapper, {source}, "SketchProject");
        }
    }
    if (!edges.empty()) {
        components.push_back(Part::TopoShape(getID(), hasher).makeElementWires(edges));
    }
    Part::TopoShape result(getID(), hasher);
    if (!components.empty()) {
        result.makeElementCompound(components);
    }
    return result;
}
