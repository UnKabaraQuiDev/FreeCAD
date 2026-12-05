# SPDX-License-Identifier: LGPL-2.1-or-later

import FreeCAD as App
import FreeCADGui as Gui
import Part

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

    def test_mirror_command_uses_whole_profile_when_edge_is_selected(self):
        source = self.doc.addObject("Sketcher::SketchObject", "Source")
        source.addGeometry(Part.Circle(App.Vector(3, 0, 0), App.Vector(0, 0, 1), 1))
        self.doc.recompute()
        Gui.Selection.addSelection(source, "Edge1")

        Gui.runCommand("Sketcher_FeatureMirror", 0)

        modifier = self.doc.getObject("Mirrored")
        self.assertIsNotNone(modifier)
        self.assertEqual(modifier.Originals, [source])
        self.assertEqual(modifier.ViewObject.claimChildren(), [source])
        self.assertAlmostEqual(modifier.Shape.BoundBox.XMin, -4)
