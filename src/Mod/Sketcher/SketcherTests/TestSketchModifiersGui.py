# SPDX-License-Identifier: LGPL-2.1-or-later

import FreeCAD as App
import FreeCADGui as Gui
import Part
from PySide import QtWidgets

from SketcherTests.GuiTestCase import SketcherGuiTestCase


class TestSketchModifiersGui(SketcherGuiTestCase):
    def setUp(self):
        super().setUp()
        self.doc = App.newDocument("SketchModifiersGui")
        Gui.activateWorkbench("SketcherWorkbench")
        self.addCleanup(Gui.Selection.clearSelection)

    def test_project_command_claims_profiles_and_target(self):
        first = self.doc.addObject("Sketcher::SketchObject", "First")
        second = self.doc.addObject("Sketcher::SketchObject", "Second")
        first.addGeometry(Part.Circle(App.Vector(3, 0, 0), App.Vector(0, 0, 1), 1))
        second.addGeometry(Part.Circle(App.Vector(8, 0, 0), App.Vector(0, 0, 1), 1))
        target = self.doc.addObject("Part::DatumPlane", "Target")
        target.Placement.Base.z = 5
        self.doc.recompute()
        Gui.Selection.addSelection(first)
        Gui.Selection.addSelection(second)
        Gui.Selection.addSelection(target)

        Gui.runCommand("Sketcher_FeatureProject", 0)

        modifier = self.doc.getObject("Project")
        self.assertIsNotNone(modifier)
        self.assertEqual(modifier.Originals, [first, second])
        self.assertEqual(set(modifier.ViewObject.claimChildren()), {first, second, target})
        self.assertFalse(first.Visibility)
        self.assertFalse(second.Visibility)
        self.assertEqual(len(modifier.Shape.Edges), 2)
        self.assertAlmostEqual(modifier.Shape.BoundBox.ZMin, 5)

    def test_mirror_command_uses_selected_edge_only(self):
        source = self.doc.addObject("Sketcher::SketchObject", "Source")
        source.addGeometry(Part.Circle(App.Vector(3, 0, 0), App.Vector(0, 0, 1), 1))
        source.addGeometry(Part.Circle(App.Vector(10, 0, 0), App.Vector(0, 0, 1), 1))
        self.doc.recompute()
        Gui.Selection.addSelection(source, "Edge1")

        Gui.runCommand("Sketcher_FeatureMirror", 0)

        modifier = self.doc.getObject("Mirrored")
        self.assertIsNotNone(modifier)
        self.assertEqual(modifier.Originals, [source])
        self.assertEqual(modifier.ViewObject.claimChildren(), [source])
        self.assertEqual(len(modifier.Shape.Edges), 1)
        self.assertTrue(source.Visibility)
        self.assertAlmostEqual(modifier.Shape.BoundBox.XMin, -4)

    def test_part_design_toolbar_uses_selected_internal_face(self):
        Gui.activateWorkbench("PartDesignWorkbench")
        toolbar = Gui.getMainWindow().findChild(QtWidgets.QToolBar, "Sketch Modifiers")
        self.assertIsNotNone(toolbar)
        self.assertEqual(len(toolbar.actions()), 7)
        mirror = next(action for action in toolbar.actions() if action.text() == "Mirror")
        self.assertTrue(mirror.icon().isNull())

        body = self.doc.addObject("PartDesign::Body", "Body")
        source = body.newObject("Sketcher::SketchObject", "Source")
        for x in (4, 10):
            source.addGeometry(Part.Circle(App.Vector(x, 0, 0), App.Vector(0, 0, 1), 1))
        source.MakeInternals = True
        self.doc.recompute()
        Gui.Selection.addSelection(source, "InternalFace1")

        self.assertTrue(self.wait_until(mirror.isEnabled))
        toolbar.widgetForAction(mirror).click()

        modifier = self.doc.getObject("Mirrored")
        self.assertIsNotNone(modifier)
        self.assertIn(modifier, body.Group)
        self.assertEqual(len(modifier.Shape.Wires), 1)
        self.assertEqual(len(modifier.InternalShape.Faces), 1)
        self.assertTrue(source.Visibility)

        Gui.activateWorkbench("SketcherWorkbench")
        toolbar = Gui.getMainWindow().findChild(QtWidgets.QToolBar, "Sketch Modifiers")
        self.assertIsNotNone(toolbar)
        self.assertEqual(len(toolbar.actions()), 7)

    def test_edit_modifier_replaces_profile_and_can_cancel(self):
        source = self.doc.addObject("Sketcher::SketchObject", "Source")
        for x in (4, 10):
            source.addGeometry(Part.Circle(App.Vector(x, 0, 0), App.Vector(0, 0, 1), 1))
        mirror = self.doc.addObject("Sketcher::Mirrored", "Mirrored")
        mirror.Originals = [source]
        self.doc.recompute()
        gui_doc = Gui.activeDocument()
        self.assertTrue(gui_doc.setEdit(mirror.Name))
        self.flush_gui()
        window = Gui.getMainWindow()
        profiles = window.findChild(QtWidgets.QWidget, "ModifierProfiles")
        self.assertIsNotNone(profiles)
        Gui.Selection.addSelection(source, "Edge1")
        profiles.findChild(QtWidgets.QPushButton, "useSelection").click()
        self.assertEqual(len(mirror.Shape.Edges), 1)
        gui_doc.resetEdit()
        self.flush_gui()
        self.assertEqual(mirror.ProfileSubelements, [])
        self.assertEqual(len(mirror.Shape.Edges), 2)

    def test_all_pattern_editors_open(self):
        for kind in (
            "LinearPattern",
            "PolarPattern",
            "CircularPattern",
            "PathPattern",
            "PointPattern",
        ):
            with self.subTest(kind=kind):
                pattern = self.doc.addObject("Sketcher::" + kind, kind)
                self.assertTrue(Gui.activeDocument().setEdit(pattern.Name))
                self.assertTrue(Gui.Control.activeDialog())
                Gui.activeDocument().resetEdit()
                self.flush_gui()

    def test_project_editor_accepts_curved_face_source(self):
        cylinder = self.doc.addObject("Part::Cylinder", "Cylinder")
        plane = self.doc.addObject("Part::DatumPlane", "Target")
        plane.Placement.Base.z = 8
        self.doc.recompute()
        face = next(
            i
            for i, face in enumerate(cylinder.Shape.Faces, 1)
            if isinstance(face.Surface, Part.Cylinder)
        )
        Gui.Selection.addSelection(cylinder, f"Face{face}")
        Gui.runCommand("Sketcher_FeatureProject", 0)

        modifier = self.doc.getObject("Project")
        self.assertIsNotNone(modifier)
        self.assertTrue(Gui.Control.activeDialog())
        Gui.Selection.clearSelection()
        Gui.Selection.addSelection(plane)
        window = Gui.getMainWindow()
        panel = window.findChild(QtWidgets.QWidget, "ModifierParameters")
        panel.findChild(QtWidgets.QPushButton, "useReference").click()

        Gui.Control.activeTaskDialog().accept()
        self.flush_gui()
        self.assertFalse(Gui.Control.activeDialog())
        self.assertTrue(modifier.Shape.isValid())
        self.assertAlmostEqual(modifier.Shape.BoundBox.ZMin, 8)
