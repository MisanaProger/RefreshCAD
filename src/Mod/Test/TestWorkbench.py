# ***************************************************************************
# *   Copyright (c) 2006 Werner Mayer <werner.wm.mayer@gmx.de>              *
# *                                                                         *
# *   This file is part of the FreeCAD CAx development system.              *
# *                                                                         *
# *   This program is free software; you can redistribute it and/or modify  *
# *   it under the terms of the GNU Lesser General Public License (LGPL)    *
# *   as published by the Free Software Foundation; either version 2 of     *
# *   the License, or (at your option) any later version.                   *
# *   for detail see the LICENCE text file.                                 *
# *                                                                         *
# *   FreeCAD is distributed in the hope that it will be useful,            *
# *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
# *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
# *   GNU Library General Public License for more details.                  *
# *                                                                         *
# *   You should have received a copy of the GNU Library General Public     *
# *   License along with FreeCAD; if not, write to the Free Software        *
# *   Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  *
# *   USA                                                                   *
# *                                                                         *
# ***************************************************************************/

# Workbench test module

import FreeCAD, FreeCADGui, os, unittest
import tempfile
import importlib.util

from PySide import QtWidgets, QtCore, QtGui
from PySide.QtWidgets import QApplication


class CallableCheckWarning:
    def __call__(self):
        diag = QApplication.activeModalWidget()
        if diag:
            QtCore.QTimer.singleShot(0, diag, QtCore.SLOT("accept()"))


class WorkbenchTestCase(unittest.TestCase):
    def setUp(self):
        self.Active = FreeCADGui.activeWorkbench()
        FreeCAD.Console.PrintLog(FreeCADGui.activeWorkbench().name())

    def testActivate(self):
        wbs = FreeCADGui.listWorkbenches()
        # this gives workbenches a possibility to detect that we're under test environment
        FreeCAD.TestEnvironment = True
        self.addCleanup(delattr, FreeCAD, "TestEnvironment")
        for i in wbs:
            with self.subTest(workbench=i):
                if (
                    i == "FemWorkbench"
                    and "BUILD_FEM_VTK_PYTHON" in FreeCAD.__cmake__
                    and importlib.util.find_spec("vtkmodules") is None
                ):
                    continue
                try:
                    print("Activate workbench '{}'".format(i))
                    cobj = CallableCheckWarning()
                    QtCore.QTimer.singleShot(500, cobj)
                    if FreeCADGui.activeWorkbench().name() != i:
                        success = FreeCADGui.activateWorkbench(i)
                    else:
                        # Cannot test activation of an already-active workbench
                        success = True
                    FreeCAD.Console.PrintLog(
                        "Active: " + FreeCADGui.activeWorkbench().name() + " Expected: " + i + "\n"
                    )
                    self.assertTrue(success, "Test on activating workbench {0} failed".format(i))
                except Exception as e:
                    self.fail("Loading of workbench '{0}' failed: {1}".format(i, e))

    def testHandler(self):
        import __main__

        class UnitWorkbench(__main__.Workbench):
            MenuText = "Unittest"
            ToolTip = "Unittest"

            def Initialize(self):
                cmds = ["Test_Test"]
                self.appendToolbar("My Unittest", cmds)

            def GetClassName(self):
                return "Gui::PythonWorkbench"

        FreeCADGui.addWorkbench(UnitWorkbench())
        wbs = FreeCADGui.listWorkbenches()
        self.assertTrue("UnitWorkbench" in wbs, "Test on adding workbench handler failed")
        FreeCADGui.activateWorkbench("UnitWorkbench")
        FreeCADGui.updateGui()
        self.assertTrue(
            FreeCADGui.activeWorkbench().name() == "UnitWorkbench",
            "Test on loading workbench 'Unittest' failed",
        )
        FreeCADGui.removeWorkbench("UnitWorkbench")
        wbs = FreeCADGui.listWorkbenches()
        self.assertTrue(not "UnitWorkbench" in wbs, "Test on removing workbench handler failed")

    def testInvalidType(self):
        class MyExtWorkbench(FreeCADGui.Workbench):
            def Initialize(self):
                pass

            def GetClassName(self):
                return "App::Extension"

        FreeCADGui.addWorkbench(MyExtWorkbench())
        with self.assertRaises(TypeError):
            FreeCADGui.activateWorkbench("MyExtWorkbench")
        FreeCADGui.removeWorkbench("MyExtWorkbench")

    def tearDown(self):
        FreeCADGui.activateWorkbench(self.Active.name())
        FreeCAD.Console.PrintLog(self.Active.name())


class CommandTestCase(unittest.TestCase):
    def testPR6889(self):
        # Fixes a crash
        TempPath = tempfile.gettempdir()
        macroName = TempPath + os.sep + "testmacro.py"
        macroFile = open(macroName, "w")
        macroFile.write("print ('Hello, World!')")
        macroFile.close()

        name = FreeCADGui.Command.createCustomCommand(macroName)
        cmd = FreeCADGui.Command.get(name)
        cmd.run()


class TestNavigationStyle(unittest.TestCase):
    def setUp(self):
        self.Doc = FreeCAD.newDocument("CreateTest")
        self.View = FreeCADGui.getDocument(self.Doc).ActiveView

    def testInvalidStyle(self):
        self.View.setNavigationType("App::Extension")
        self.assertNotEqual(self.View.getNavigationType(), "App::Extension")

    def testOrientationLockBlocksProgrammaticOrientationChanges(self):
        self.View.setAnimationEnabled(False)
        viewer = self.View.getViewer()
        navigation = viewer.getNavigationStyle()
        initial = self.View.getCameraOrientation()
        target = FreeCAD.Rotation(FreeCAD.Vector(0, 1, 0), 90) * initial

        navigation.setOrientationLocked(True)
        self.View.setViewDirection((1.0, 0.0, 0.0))
        self.assertTrue(self.View.getCameraOrientation().isSame(initial, 1e-6))
        self.View.setCameraOrientation(target.Q)
        self.assertTrue(self.View.getCameraOrientation().isSame(initial, 1e-6))

        navigation.setOrientationLocked(False)
        self.View.setCameraOrientation(target.Q)
        self.assertTrue(self.View.getCameraOrientation().isSame(target, 1e-6))

    def testOrientationLockAllowsTranslationOnlyViewPosition(self):
        navigation = self.View.getViewer().getNavigationStyle()
        initial = self.View.viewPosition()
        target = FreeCAD.Placement(
            FreeCAD.Vector(initial.Base.x + 10.0, initial.Base.y + 20.0, initial.Base.z + 30.0),
            initial.Rotation,
        )

        navigation.setOrientationLocked(True)
        self.View.viewPosition(target, 0, 0)
        moved = self.View.viewPosition()

        self.assertTrue(moved.Rotation.isSame(initial.Rotation, 1e-6))
        self.assertGreater((moved.Base - initial.Base).Length, 1e-6)

    def testOrientationLockDoesNotBlockCameraTypeChanges(self):
        navigation = self.View.getViewer().getNavigationStyle()
        current = self.View.getCameraType()
        target = "Orthographic" if current == "Perspective" else "Perspective"

        navigation.setOrientationLocked(True)
        self.View.setCameraType(target)

        self.assertEqual(self.View.getCameraType(), target)

    def testNavigationStyleSwitchPreservesRotationFlags(self):
        viewer = self.View.getViewer()
        navigation = viewer.getNavigationStyle()
        current = self.View.getNavigationType()
        styles = [style for style in self.View.listNavigationTypes() if style != current]

        self.assertTrue(styles)
        navigation.setRotationEnabled(False)
        navigation.setOrientationLocked(True)

        self.View.setNavigationType(styles[0])
        navigation = viewer.getNavigationStyle()

        self.assertFalse(navigation.isRotationEnabled())
        self.assertTrue(navigation.isOrientationLocked())

    def testRotationDisableStopsActiveSpinAnimation(self):
        viewer = self.View.getViewer()
        navigation = viewer.getNavigationStyle()
        self.View.setAnimationEnabled(True)

        with self.assertRaises(TypeError):
            viewer.isSpinning(True)

        self.View.startAnimating(0.0, 1.0, 0.0, 1.0)
        self.assertTrue(viewer.isSpinning())

        navigation.setRotationEnabled(False)

        self.assertFalse(viewer.isSpinning())

    def tearDown(self):
        FreeCAD.closeDocument("CreateTest")


class WorkbenchChooserTestCase(unittest.TestCase):
    """Tests the workbench selector that covers the whole main window"""

    def setUp(self):
        self.mainWindow = FreeCADGui.getMainWindow()
        self.button = self.mainWindow.findChild(QtWidgets.QToolButton, "WorkbenchChooserButton")
        if self.button is None:
            self.skipTest("Another type of workbench selector is set in the preferences")

        self.params = FreeCAD.ParamGet("User parameter:BaseApp/Preferences/Workbenches")
        self.addCleanup(self.restorePinned, self.params.GetString("Pinned"))

        self.addCleanup(FreeCADGui.activateWorkbench, FreeCADGui.activeWorkbench().name())
        FreeCADGui.activateWorkbench("NoneWorkbench")

        self.button.click()
        self.chooser = self.findChooser()
        self.addCleanup(self.closeChooser)

    def restorePinned(self, value):
        if value:
            self.params.SetString("Pinned", value)
        else:
            self.params.RemString("Pinned")

    def findChooser(self):
        return self.mainWindow.findChild(QtWidgets.QWidget, "WorkbenchChooser")

    def closeChooser(self):
        if self.findChooser():
            self.findChooser().close()
        QApplication.sendPostedEvents(None, QtCore.QEvent.DeferredDelete)

    def search(self, text):
        self.chooser.findChild(QtWidgets.QLineEdit, "searchEdit").setText(text)

    def findTestTile(self):
        # The workbench is disabled by default and only listed when searching for it
        self.search("Test Framework")
        return self.visibleTiles()["Test Framework"]

    def visibleTiles(self):
        return {
            tile.accessibleName(): tile
            for tile in self.chooser.findChildren(QtWidgets.QPushButton, "WorkbenchTile")
            if tile.isVisible()
        }

    def pressKey(self, widget, key):
        event = QtGui.QKeyEvent(QtCore.QEvent.KeyPress, key, QtCore.Qt.NoModifier)
        QApplication.sendEvent(widget, event)

    def testCoversMainWindow(self):
        self.assertEqual(self.chooser.geometry(), self.mainWindow.rect())

    def testActivatesClickedWorkbench(self):
        self.findTestTile().click()

        self.assertEqual(FreeCADGui.activeWorkbench().name(), "TestWorkbench")
        self.assertEqual(self.button.text(), "Test Framework")
        self.closeChooser()
        self.assertIsNone(self.findChooser())

    def testEscapeKeepsWorkbench(self):
        self.pressKey(self.findTestTile(), QtCore.Qt.Key_Escape)

        self.assertFalse(self.chooser.isVisible())
        self.assertEqual(FreeCADGui.activeWorkbench().name(), "NoneWorkbench")

    def testBlocksShortcutsOfMainWindow(self):
        event = QtGui.QKeyEvent(
            QtCore.QEvent.ShortcutOverride, QtCore.Qt.Key_Delete, QtCore.Qt.NoModifier
        )
        event.ignore()
        QApplication.sendEvent(self.findTestTile(), event)

        self.assertTrue(event.isAccepted())

    def testSearch(self):
        self.search("test fram")
        self.assertEqual(list(self.visibleTiles()), ["Test Framework"])

        self.search("no such workbench")
        self.assertFalse(self.visibleTiles())
        self.assertTrue(self.chooser.findChild(QtWidgets.QLabel, "emptyLabel").isVisible())

    def testSearchPrefersNames(self):
        # The description of Part Design mentions sketches, and it is pinned by default
        self.search("sketch")
        searchEdit = self.chooser.findChild(QtWidgets.QLineEdit, "searchEdit")
        self.assertIn("Part Design", self.visibleTiles())
        self.pressKey(searchEdit, QtCore.Qt.Key_Return)

        self.assertEqual(FreeCADGui.activeWorkbench().name(), "SketcherWorkbench")

    def testPinIsSaved(self):
        self.params.SetString("Pinned", "PartWorkbench")
        tile = self.findTestTile()
        pin = tile.findChild(QtWidgets.QToolButton)

        pin.click()
        self.assertEqual(self.params.GetString("Pinned"), "PartWorkbench,TestWorkbench")

        pin.click()
        self.assertEqual(self.params.GetString("Pinned"), "PartWorkbench")
