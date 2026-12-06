# SPDX-License-Identifier: LGPL-2.1-or-later

import math
import os
import tempfile
import unittest

import FreeCAD as App
import Part
import Sketcher

V = App.Vector


class TestSketchModifiers(unittest.TestCase):
    def setUp(self):
        self.doc = App.newDocument("SketchModifiers")
        self.addCleanup(self.close_documents)

    def close_documents(self):
        if self.doc.Name in App.listDocuments():
            App.closeDocument(self.doc.Name)

    def rectangle(self, x=2, y=3, width=2, height=1, body=None):
        sketch = (body.newObject if body else self.doc.addObject)(
            "Sketcher::SketchObject", "Profile"
        )
        points = [V(x, y, 0), V(x + width, y, 0), V(x + width, y + height, 0), V(x, y + height, 0)]
        sketch.addGeometry(
            [
                Part.LineSegment(point, points[(index + 1) % 4])
                for index, point in enumerate(points)
            ],
            False,
        )
        return sketch

    def modifier(self, operation, *sources, body=None):
        create = body.newObject if body else self.doc.addObject
        modifier = create("Sketcher::" + operation, operation)
        modifier.Originals = list(sources)
        modifier.MakeInternals = True
        return modifier

    def assert_profile(self, modifier, edges):
        self.doc.recompute()
        self.assertNotIn("Invalid", modifier.State, modifier.getStatusString())
        self.assertTrue(modifier.isDerivedFrom("Part::Part2DObject"))
        self.assertEqual(len(modifier.Shape.Edges), edges)
        inverse = modifier.Placement.inverse()
        for edge in modifier.Shape.Edges:
            for point in edge.discretize(Number=7):
                self.assertAlmostEqual(inverse.multVec(point).z, 0.0, places=7)

    def test_mirror_multi_input_and_recompute(self):
        first = self.rectangle()
        first.addGeometry(Part.LineSegment(V(0, 0, 0), V(20, 0, 0)), True)
        second = self.rectangle()
        second.Placement.Base.x = 10
        mirror = self.modifier("Mirrored", first, second)
        self.assert_profile(mirror, 8)
        self.assertAlmostEqual(mirror.Shape.BoundBox.XMin, -14)
        self.assertAlmostEqual(mirror.Shape.BoundBox.XMax, -2)
        mirror.IncludeOriginal = True
        self.assert_profile(mirror, 16)

        second.Placement.Base.x = 20
        self.assert_profile(mirror, 16)
        self.assertAlmostEqual(mirror.Shape.BoundBox.XMin, -24)

        second.Placement.Base.z = 1
        self.doc.recompute()
        self.assertIn("Invalid", mirror.State)
        second.Placement.Base.z = 0
        self.assert_profile(mirror, 16)

    def test_mirror_plane_and_wrong_input_type(self):
        source = self.rectangle()
        plane = self.doc.addObject("Part::DatumPlane", "MirrorPlane")
        plane.Placement = App.Placement(V(10, 0, 0), App.Rotation(V(0, 1, 0), 90))
        mirror = self.modifier("Mirrored", source)
        mirror.MirrorPlane = plane
        self.assert_profile(mirror, 4)
        self.assertAlmostEqual(mirror.Shape.BoundBox.XMin, 16)

        mirror.MirrorPlane = (source, ["H_Axis"])
        self.assert_profile(mirror, 4)
        self.assertAlmostEqual(mirror.Shape.BoundBox.YMax, -3)

        mirror.MirrorPlane = plane
        plane.Placement.Rotation = App.Rotation(V(0, 1, 0), 45)
        self.doc.recompute()
        self.assertIn("Invalid", mirror.State)

        box = self.doc.addObject("Part::Box", "Box")
        mirror.Originals = [box]
        self.doc.recompute()
        self.assertIn("Invalid", mirror.State)

    def test_linear_pattern_and_chaining(self):
        source = self.doc.addObject("Part::Part2DObjectPython", "Profile")
        source.Shape = Part.makePolygon([V(1, 1, 0), V(3, 1, 0), V(3, 2, 0)])
        linear = self.modifier("LinearPattern", source)
        linear.Length = 12
        linear.Occurrences = 3
        self.assert_profile(linear, 6)
        self.assertAlmostEqual(linear.Shape.BoundBox.XMax, 15)

        linear.SuppressedPositions = [(1, 0)]
        self.assert_profile(linear, 4)
        self.assertAlmostEqual(linear.Shape.BoundBox.XMax, 15)
        linear.SuppressedPositions = []

        mirror = self.modifier("Mirrored", linear)
        self.assert_profile(mirror, 6)
        self.assertAlmostEqual(mirror.Shape.BoundBox.XMin, -15)

        linear.Occurrences = 1
        self.assert_profile(linear, 2)
        self.assert_profile(mirror, 2)

        axis = self.doc.addObject("Part::Feature", "Axis")
        axis.Shape = Part.makeLine(V(), V(0, 0, 4))
        linear.Direction = (axis, ["Edge1"])
        linear.Occurrences = 2
        self.doc.recompute()
        self.assertIn("Invalid", linear.State)

    def test_polar_pattern_full_rotation(self):
        source = self.rectangle(8, 1)
        polar = self.modifier("PolarPattern", source)
        polar.Angle = 360
        polar.Occurrences = 4
        self.assert_profile(polar, 16)
        self.assertAlmostEqual(polar.Shape.BoundBox.XMin, -10)
        self.assertAlmostEqual(polar.Shape.BoundBox.XMax, 10)
        self.assertEqual(len(polar.InternalShape.Faces), 4)

        polar.Angle = 0
        self.doc.recompute()
        self.assertIn("Invalid", polar.State)

    def test_circular_pattern(self):
        source = self.rectangle()
        circular = self.modifier("CircularPattern", source)
        circular.NumberCircles = 1
        circular.RadialDistance = 10
        circular.TangentialDistance = 15
        circular.StartAtShape = False
        self.assert_profile(circular, 20)

        circular.StartAtShape = True
        self.assert_profile(circular, 16)

        circular.RadialDistance = 0
        self.doc.recompute()
        self.assertIn("Invalid", circular.State)

    def test_path_pattern(self):
        source = self.rectangle()
        path = self.doc.addObject("Sketcher::SketchObject", "Path")
        path.addGeometry(Part.LineSegment(V(0, 0, 0), V(20, 0, 0)), False)
        pattern = self.modifier("PathPattern", source)
        pattern.Path = (path, ["Edge1"])
        pattern.Align = False
        pattern.RelativeToFirst = True
        pattern.Count = 3
        self.assert_profile(pattern, 12)
        self.assertAlmostEqual(pattern.Shape.BoundBox.XMax, 24)

        path.Placement.Rotation = App.Rotation(V(0, 1, 0), 90)
        self.doc.recompute()
        self.assertIn("Invalid", pattern.State)

        pattern.Path = None
        self.doc.recompute()
        self.assertIn("Invalid", pattern.State)

    def test_point_pattern_ignores_duplicate_points(self):
        source = self.rectangle()
        points = self.doc.addObject("Part::Feature", "Points")
        points.Shape = Part.makeCompound([Part.Vertex(x, 0, 0) for x in (0, 7, 7, 14)])
        pattern = self.modifier("PointPattern", source)
        pattern.PointObject = (points, [])
        self.assert_profile(pattern, 12)
        self.assertAlmostEqual(pattern.Shape.BoundBox.XMax, 18)

        points.Shape = Part.makeCompound([Part.Vertex(0, 0, 0), Part.Vertex(7, 0, 1)])
        self.doc.recompute()
        self.assertIn("Invalid", pattern.State)

    def test_project_onto_datum_with_multiple_source_planes(self):
        source = self.rectangle()
        source.Placement = App.Placement(V(0, 0, 3), App.Rotation())
        second = self.rectangle(8, 3)
        second.Placement.Base.z = -4
        datum = self.doc.addObject("Part::DatumPlane", "Target")
        datum.Placement = App.Placement(V(0, 0, 6), App.Rotation(V(1, 0, 0), 30))
        projection = self.modifier("Project", source, second)
        projection.ProjectPlane = datum
        self.assert_profile(projection, 8)
        self.assertAlmostEqual(projection.Placement.Base.z, 6)
        self.assertEqual(len(projection.InternalShape.Faces), 2)
        self.assertAlmostEqual(projection.InternalShape.Faces[0].Area, 3**0.5)

    def test_project_onto_body_origin_plane_and_reject_collapsed_edge(self):
        body = self.doc.addObject("PartDesign::Body", "Body")
        body.Placement = App.Placement(V(0, 0, 20), App.Rotation(V(0, 1, 0), 30))
        source = self.rectangle(body=body)
        source.Placement.Base.z = 3
        projection = self.modifier("Project", source, body=body)
        projection.ProjectPlane = body.Origin.OriginFeatures[3]
        self.assert_profile(projection, 4)
        self.assertAlmostEqual(projection.Shape.BoundBox.ZMin, 0)

        source.Placement.Rotation = App.Rotation(V(0, 1, 0), 90)
        self.doc.recompute()
        self.assertIn("Invalid", projection.State)

    def test_project_onto_face_and_reject_curved_face(self):
        source = self.rectangle()
        box = self.doc.addObject("Part::Box", "Box")
        box.Height = 15
        projection = self.modifier("Project", source)
        self.doc.recompute()
        top = next(i for i, face in enumerate(box.Shape.Faces, 1) if face.CenterOfMass.z == 15)
        projection.ProjectPlane = (box, [f"Face{top}"])
        self.assert_profile(projection, 4)
        self.assertAlmostEqual(projection.Shape.BoundBox.ZMin, 15)

        cylinder = self.doc.addObject("Part::Cylinder", "Cylinder")
        self.doc.recompute()
        curved = next(
            i
            for i, face in enumerate(cylinder.Shape.Faces, 1)
            if isinstance(face.Surface, Part.Cylinder)
        )
        projection.ProjectPlane = (cylinder, [f"Face{curved}"])
        self.doc.recompute()
        self.assertIn("Invalid", projection.State)

    def test_internals_and_part_design_pad_in_placed_body(self):
        body = self.doc.addObject("PartDesign::Body", "Body")
        body.Placement = App.Placement(V(0, 0, 50), App.Rotation(V(1, 0, 0), 30))
        source = self.rectangle(body=body)
        source.Placement.Base.z = 4
        mirror = self.modifier("Mirrored", source, body=body)
        self.assert_profile(mirror, 4)
        self.assertEqual(len(mirror.InternalShape.Faces), 1)
        self.assertAlmostEqual(mirror.getSubObject("InternalFace1").Area, 2)
        mirror.MakeInternals = False
        self.assert_profile(mirror, 4)
        self.assertTrue(mirror.InternalShape.isNull())
        mirror.MakeInternals = True

        pad = body.newObject("PartDesign::Pad", "Pad")
        pad.Profile = mirror
        pad.Length = 5
        self.doc.recompute()
        self.assertTrue(pad.Shape.isValid(), pad.getStatusString())
        self.assertAlmostEqual(pad.Shape.Volume, 10)

        pad.Profile = (mirror, ["InternalFace1"])
        self.doc.recompute()
        self.assertTrue(pad.Shape.isValid(), pad.getStatusString())
        self.assertAlmostEqual(pad.Shape.Volume, 10)

    def test_project_curved_face_from_subelements_only(self):
        cylinder = self.doc.addObject("Part::Cylinder", "Cylinder")
        cylinder.Height = 5
        target = self.doc.addObject("Part::DatumPlane", "Target")
        target.Placement.Base.z = 8
        self.doc.recompute()
        face = next(
            i
            for i, face in enumerate(cylinder.Shape.Faces, 1)
            if isinstance(face.Surface, Part.Cylinder)
        )
        projection = self.modifier("Project")
        projection.ProjectPlane = target
        projection.ProfileSubelements = [(cylinder, [f"Face{face}"])]
        self.doc.recompute()
        self.assertNotIn("Invalid", projection.State, projection.getStatusString())
        self.assertEqual(len(projection.Shape.Edges), 1)
        self.assertAlmostEqual(projection.Shape.BoundBox.ZMin, 8)
        self.assertAlmostEqual(projection.Shape.BoundBox.ZMax, 8)

    def test_project_selected_vertical_edge_as_point(self):
        shape = self.doc.addObject("Part::Feature", "Edge")
        shape.Shape = Part.makeLine(V(4, 3, 0), V(4, 3, 5))
        plane = self.doc.addObject("Part::DatumPlane", "Target")
        projection = self.modifier("Project")
        projection.ProfileSubelements = [(shape, ["Edge1"])]
        projection.ProjectPlane = plane
        self.assert_profile(projection, 0)
        self.assertEqual(len(projection.Shape.Vertexes), 1)
        self.assertEqual(projection.Shape.Vertexes[0].Point, V(4, 3, 0))

    def test_selected_face_preserves_hole_and_placement_for_pad(self):
        body = self.doc.addObject("PartDesign::Body", "Body")
        source = body.newObject("Sketcher::SketchObject", "Profile")
        for radius in (3, 1):
            source.addGeometry(Part.Circle(V(5, 0, 0), V(0, 0, 1), radius))
        source.MakeInternals = True
        source.Placement.Base.z = 4
        self.doc.recompute()
        ring = next(
            i for i, face in enumerate(source.InternalShape.Faces, 1) if len(face.Wires) == 2
        )

        mirror = self.modifier("Mirrored", source, body=body)
        mirror.ProfileSubelements = [(source, [f"InternalFace{ring}"])]
        self.assert_profile(mirror, 2)
        self.assertAlmostEqual(mirror.Shape.BoundBox.ZMin, 4)

        pad = body.newObject("PartDesign::Pad", "Pad")
        pad.Profile = mirror
        pad.Length = 2
        self.doc.recompute()
        self.assertTrue(pad.Shape.isValid(), pad.getStatusString())
        self.assertAlmostEqual(pad.Shape.Volume, 16 * math.pi)

    def test_restore_and_recompute(self):
        source = self.rectangle()
        modifier = self.modifier("LinearPattern", source)
        modifier.Occurrences = 2
        self.assert_profile(modifier, 8)
        with tempfile.TemporaryDirectory() as folder:
            filename = os.path.join(folder, "Modifier.FCStd")
            self.doc.saveAs(filename)
            App.closeDocument(self.doc.Name)
            self.doc = App.openDocument(filename)
            modifier = self.doc.getObject("LinearPattern")
            self.assertEqual(modifier.Originals, [self.doc.getObject("Profile")])
            modifier.Occurrences = 3
            self.assert_profile(modifier, 12)
