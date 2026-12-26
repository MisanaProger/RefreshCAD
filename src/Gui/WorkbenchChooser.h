// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileNotice: Part of the FreeCAD project.

/******************************************************************************
 *                                                                            *
 *   FreeCAD is free software: you can redistribute it and/or modify          *
 *   it under the terms of the GNU Lesser General Public License as           *
 *   published by the Free Software Foundation, either version 2.1 of the     *
 *   License, or (at your option) any later version.                          *
 *                                                                            *
 *   FreeCAD is distributed in the hope that it will be useful, but           *
 *   WITHOUT ANY WARRANTY; without even the implied warranty of               *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the            *
 *   GNU Lesser General Public License for more details.                      *
 *                                                                            *
 *   You should have received a copy of the GNU Lesser General Public         *
 *   License along with FreeCAD.  If not, see                                 *
 *   <https://www.gnu.org/licenses/>.                                         *
 *                                                                            *
 ******************************************************************************/

#pragma once

#include <memory>

#include <QDialog>
#include <QList>
#include <QPointer>

#include <FCGlobal.h>

class QAction;

namespace Gui
{
class Ui_WorkbenchChooser;
class WorkbenchGroup;
class WorkbenchTile;
class WorkbenchTileGrid;

/**
 * Covers the whole main window and lets the user pick a workbench.
 *
 * Pinned workbenches are shown first, the other enabled ones below them. Workbenches that are
 * disabled in the preferences only show up in search results.
 *
 * The chooser is embedded in the main window and deletes itself when it is closed. While it is
 * shown it keeps the keyboard focus and shortcuts of the main window don't trigger. It is a dialog
 * so that the style sheets of all themes give it a matching background.
 */
class GuiExport WorkbenchChooser: public QDialog
{
    Q_OBJECT

public:
    /// Shows the chooser on top of the main window unless it is already shown.
    static void open(WorkbenchGroup* group);

    ~WorkbenchChooser() override;

protected:
    bool event(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    WorkbenchChooser(WorkbenchGroup* group, QWidget* mainWindow);

    void createTiles(const QList<QAction*>& actions, bool enabled);
    void arrangeTiles();
    void activateFirstMatch();
    void activate(QAction* workbenchAction);
    void setPinned(WorkbenchTile* tile, bool pinned);
    void openAddonManager();
    void openPreferences();
    void dismiss();

    std::unique_ptr<Ui_WorkbenchChooser> ui;
    QList<WorkbenchTile*> tiles;
    WorkbenchTileGrid* pinnedGrid;
    WorkbenchTileGrid* otherGrid;
    QPointer<QWidget> previousFocus;
};

}  // namespace Gui
