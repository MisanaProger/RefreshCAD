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

#include <algorithm>

#include <QAction>
#include <QApplication>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

#include <App/Application.h>

#include "WorkbenchChooser.h"
#include "ui_WorkbenchChooser.h"
#include "Action.h"
#include "Application.h"
#include "BitmapFactory.h"
#include "Command.h"
#include "Dialogs/DlgPreferencesImp.h"
#include "MainWindow.h"


using namespace Gui;

namespace
{

constexpr const char* defaultPinnedWorkbenches
    = "PartDesignWorkbench,PartWorkbench,AssemblyWorkbench,TechDrawWorkbench,FemWorkbench,"
      "CAMWorkbench";

ParameterGrp::handle workbenchParameters()
{
    return App::GetApplication().GetParameterGroupByPath(
        "User parameter:BaseApp/Preferences/Workbenches"
    );
}

QStringList pinnedWorkbenches()
{
    const auto names = workbenchParameters()->GetASCII("Pinned", defaultPinnedWorkbenches);
    return QString::fromStdString(names).split(QLatin1Char(','), Qt::SkipEmptyParts);
}

void savePinnedWorkbenches(const QStringList& names)
{
    workbenchParameters()->SetASCII("Pinned", names.join(QLatin1Char(',')).toStdString());
}

}  // namespace

namespace Gui
{

/// Button with the icon, name and description of a workbench and a nested button to pin it.
class WorkbenchTile: public QPushButton
{
public:
    WorkbenchTile(QAction* workbenchAction, bool enabled, QWidget* parent)
        : QPushButton(parent)
        , workbenchAction(workbenchAction)
        , enabled(enabled)
        , pinButton(new QToolButton(this))
    {
        const QString name = workbenchAction->text();
        const QString description = workbenchAction->toolTip().section(QLatin1Char('\n'), 0, 0);

        setObjectName(QStringLiteral("WorkbenchTile"));
        setAccessibleName(name);
        setAccessibleDescription(description);
        setToolTip(workbenchAction->toolTip());
        setAutoDefault(true);  // makes the Enter key work like the Space key

        auto iconLabel = new QLabel(this);
        iconLabel->setPixmap(workbenchAction->icon().pixmap(iconExtent, iconExtent));
        iconLabel->setAttribute(Qt::WA_TransparentForMouseEvents);

        auto nameLabel = new QLabel(this);
        //: %1 is the name of the workbench that is currently in use
        nameLabel->setText(
            workbenchAction->isChecked() ? WorkbenchChooser::tr("%1 (current)").arg(name) : name
        );
        nameLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
        QFont font = nameLabel->font();
        font.setBold(true);
        font.setPointSizeF(font.pointSizeF() * 1.2);  // NOLINT
        nameLabel->setFont(font);

        auto descriptionLabel = new QLabel(description, this);
        descriptionLabel->setWordWrap(true);
        descriptionLabel->setAlignment(Qt::AlignTop | Qt::AlignLeading);
        descriptionLabel->setAttribute(Qt::WA_TransparentForMouseEvents);

        const int lineHeight = fontMetrics().lineSpacing();
        descriptionLabel->setFixedHeight(descriptionLines * lineHeight);

        pinButton->setAutoRaise(true);
        pinButton->setCheckable(true);

        auto textLayout = new QVBoxLayout();
        textLayout->setSpacing(lineHeight / 4);
        textLayout->addStretch();
        textLayout->addWidget(nameLabel);
        textLayout->addWidget(descriptionLabel);
        textLayout->addStretch();

        const int margin = lineHeight / 2;
        auto tileLayout = new QHBoxLayout(this);
        tileLayout->setContentsMargins(margin, margin, margin, margin);
        tileLayout->setSpacing(margin);
        tileLayout->addWidget(iconLabel);
        tileLayout->addLayout(textLayout, 1);
        tileLayout->addWidget(pinButton, 0, Qt::AlignTop);

        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    QAction* action() const
    {
        return workbenchAction;
    }

    QToolButton* pin() const
    {
        return pinButton;
    }

    QString workbenchName() const
    {
        return workbenchAction->objectName();
    }

    void setPinned(bool pinned)
    {
        const QString text = pinned ? WorkbenchChooser::tr("Unpin %1").arg(workbenchAction->text())
                                    : WorkbenchChooser::tr("Pin %1").arg(workbenchAction->text());

        pinButton->setChecked(pinned);
        pinButton->setIcon(
            BitmapFactory().iconFromTheme(pinned ? "workbench-pinned" : "workbench-pin")
        );
        pinButton->setToolTip(text);
        pinButton->setAccessibleName(text);
    }

    bool nameMatches(const QString& filter) const
    {
        return workbenchAction->text().contains(filter, Qt::CaseInsensitive);
    }

    bool matches(const QString& filter) const
    {
        if (filter.isEmpty()) {
            return enabled;
        }

        return nameMatches(filter)
            || workbenchAction->toolTip().contains(filter, Qt::CaseInsensitive);
    }

    QSize sizeHint() const override
    {
        // QPushButton only considers its own text and icon
        return layout()->sizeHint();
    }

    QSize minimumSizeHint() const override
    {
        return {fontMetrics().averageCharWidth() * minimumCharacters + iconExtent, sizeHint().height()};
    }

private:
    static constexpr int iconExtent = 48;
    static constexpr int descriptionLines = 2;
    static constexpr int minimumCharacters = 44;

    QAction* workbenchAction;
    bool enabled;
    QToolButton* pinButton;
};

/// Arranges tiles in as many columns of equal width as fit into the available space.
class WorkbenchTileGrid: public QWidget
{
public:
    explicit WorkbenchTileGrid(QWidget* parent)
        : QWidget(parent)
        , gridLayout(new QGridLayout(this))
    {
        gridLayout->setContentsMargins(0, 0, 0, 0);
    }

    void setTiles(const QList<WorkbenchTile*>& newTiles)
    {
        tiles = newTiles;
        for (auto tile : tiles) {
            tile->setParent(this);
            tile->show();
        }
        arrange(fittingColumns());
    }

    WorkbenchTile* firstTile() const
    {
        return tiles.isEmpty() ? nullptr : tiles.first();
    }

    QSize minimumSizeHint() const override
    {
        // The current number of columns must not keep the grid from getting narrower
        const int tileWidth = tiles.isEmpty() ? 0 : tiles.first()->minimumSizeHint().width();
        return {tileWidth, QWidget::minimumSizeHint().height()};
    }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QWidget::resizeEvent(event);
        if (const int columns = fittingColumns(); columns != columnCount) {
            arrange(columns);
        }
    }

private:
    int fittingColumns() const
    {
        if (tiles.isEmpty()) {
            return 1;
        }

        const int spacing = std::max(gridLayout->horizontalSpacing(), 0);
        const int tileWidth = tiles.first()->minimumSizeHint().width();
        return std::max(1, (width() + spacing) / (tileWidth + spacing));
    }

    void arrange(int columns)
    {
        while (auto item = gridLayout->takeAt(0)) {
            delete item;
        }
        for (int column = 0; column < columnCount; ++column) {
            gridLayout->setColumnStretch(column, 0);
        }

        columnCount = columns;
        for (int column = 0; column < columnCount; ++column) {
            gridLayout->setColumnStretch(column, 1);
        }
        for (int index = 0; index < tiles.size(); ++index) {
            gridLayout->addWidget(tiles[index], index / columnCount, index % columnCount);
        }
    }

    QGridLayout* gridLayout;
    QList<WorkbenchTile*> tiles;
    int columnCount = 0;
};

}  // namespace Gui

void WorkbenchChooser::open(WorkbenchGroup* group)
{
    auto mainWindow = getMainWindow();

    // The button that opens the chooser can stay reachable in a floating toolbar
    if (mainWindow->findChild<WorkbenchChooser*>(Qt::FindDirectChildrenOnly)) {
        return;
    }

    auto chooser = new WorkbenchChooser(group, mainWindow);
    chooser->show();
    chooser->raise();
    chooser->ui->searchEdit->setFocus();
}

WorkbenchChooser::WorkbenchChooser(WorkbenchGroup* group, QWidget* mainWindow)
    : QDialog(mainWindow, Qt::SubWindow)  // Qt keeps the Tab key inside of a sub-window
    , ui(std::make_unique<Ui_WorkbenchChooser>())
    , pinnedGrid(new WorkbenchTileGrid(this))
    , otherGrid(new WorkbenchTileGrid(this))
    , previousFocus(QApplication::focusWidget())
{
    setObjectName(QStringLiteral("WorkbenchChooser"));
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_NoMousePropagation);
    setAutoFillBackground(true);
    // An ignored event would open the toolbar menu of the main window
    setContextMenuPolicy(Qt::PreventContextMenu);

    ui->setupUi(this);
    ui->pinnedLayout->addWidget(pinnedGrid);
    ui->otherLayout->addWidget(otherGrid);
    // Show the background of the chooser instead
    ui->scrollArea->viewport()->setAutoFillBackground(false);
    ui->contents->setAutoFillBackground(false);

    QFont font = ui->titleLabel->font();
    font.setPointSizeF(font.pointSizeF() * 1.6);  // NOLINT
    font.setBold(true);
    ui->titleLabel->setFont(font);
    font = ui->pinnedLabel->font();
    font.setBold(true);
    ui->pinnedLabel->setFont(font);
    ui->otherLabel->setFont(font);

    createTiles(group->getEnabledWbActions(), true);
    createTiles(group->getDisabledWbActions(), false);
    arrangeTiles();

    ui->addonsButton->setVisible(
        Application::Instance->commandManager().getCommandByName("Std_AddonMgr") != nullptr
    );

    connect(ui->searchEdit, &QLineEdit::textChanged, this, &WorkbenchChooser::arrangeTiles);
    connect(ui->searchEdit, &QLineEdit::returnPressed, this, &WorkbenchChooser::activateFirstMatch);
    connect(ui->addonsButton, &QPushButton::clicked, this, &WorkbenchChooser::openAddonManager);
    connect(ui->preferencesButton, &QPushButton::clicked, this, &WorkbenchChooser::openPreferences);
    connect(ui->closeButton, &QPushButton::clicked, this, &WorkbenchChooser::dismiss);
    // A script or macro can switch the workbench as well
    connect(getMainWindow(), &MainWindow::workbenchActivated, this, &QDialog::close);

    mainWindow->installEventFilter(this);
    setGeometry(mainWindow->rect());
}

WorkbenchChooser::~WorkbenchChooser() = default;

void WorkbenchChooser::createTiles(const QList<QAction*>& actions, bool enabled)
{
    for (auto action : actions) {
        if (action->objectName() == QLatin1String("NoneWorkbench")) {
            continue;
        }

        auto tile = new WorkbenchTile(action, enabled, this);
        connect(tile, &QPushButton::clicked, this, [this, action]() { activate(action); });
        connect(tile->pin(), &QToolButton::clicked, this, [this, tile](bool checked) {
            setPinned(tile, checked);
        });
        tiles.append(tile);
    }
}

void WorkbenchChooser::arrangeTiles()
{
    const QStringList pinnedNames = pinnedWorkbenches();
    const QString filter = ui->searchEdit->text().trimmed();

    QList<WorkbenchTile*> pinnedTiles;
    QList<WorkbenchTile*> otherTiles;
    for (auto tile : tiles) {
        const bool pinned = pinnedNames.contains(tile->workbenchName());
        tile->setPinned(pinned);
        if (!tile->matches(filter)) {
            tile->hide();
        }
        else if (pinned) {
            pinnedTiles.append(tile);
        }
        else {
            otherTiles.append(tile);
        }
    }

    std::ranges::sort(pinnedTiles, {}, [&pinnedNames](const WorkbenchTile* tile) {
        return pinnedNames.indexOf(tile->workbenchName());
    });

    const bool isSearching = !filter.isEmpty();
    if (isSearching) {
        // A single list with the best matches first, which is also what the Enter key picks from
        otherTiles = pinnedTiles + otherTiles;
        pinnedTiles.clear();
        std::ranges::stable_partition(otherTiles, [&filter](const WorkbenchTile* tile) {
            return tile->nameMatches(filter);
        });
    }

    pinnedGrid->setTiles(pinnedTiles);
    otherGrid->setTiles(otherTiles);
    ui->pinnedLabel->setVisible(!pinnedTiles.isEmpty());
    ui->otherLabel->setVisible(!isSearching && !otherTiles.isEmpty());
    ui->emptyLabel->setVisible(pinnedTiles.isEmpty() && otherTiles.isEmpty());

    QWidget* previous = ui->searchEdit;
    for (auto tile : pinnedTiles + otherTiles) {
        setTabOrder(previous, tile);
        setTabOrder(tile, tile->pin());
        previous = tile->pin();
    }
}

void WorkbenchChooser::activateFirstMatch()
{
    for (auto grid : {pinnedGrid, otherGrid}) {
        if (auto tile = grid->firstTile()) {
            activate(tile->action());
            return;
        }
    }
}

void WorkbenchChooser::activate(QAction* workbenchAction)
{
    // Close first because loading a workbench can open dialogs of its own
    dismiss();
    workbenchAction->trigger();
}

void WorkbenchChooser::setPinned(WorkbenchTile* tile, bool pinned)
{
    QStringList names = pinnedWorkbenches();
    names.removeAll(tile->workbenchName());
    if (pinned) {
        names.append(tile->workbenchName());
    }
    savePinnedWorkbenches(names);

    arrangeTiles();
    tile->pin()->setFocus();  // moving the tile to the other group took the focus away
}

void WorkbenchChooser::openAddonManager()
{
    dismiss();
    Application::Instance->commandManager().runCommandByName("Std_AddonMgr");
}

void WorkbenchChooser::openPreferences()
{
    dismiss();
    Dialog::DlgPreferencesImp dialog(getMainWindow());
    dialog.activateGroupPage(QStringLiteral("Workbenches"), 0);
    dialog.exec();
}

void WorkbenchChooser::dismiss()
{
    close();
    if (previousFocus) {
        previousFocus->setFocus();
    }
}

bool WorkbenchChooser::event(QEvent* event)
{
    if (event->type() == QEvent::ShortcutOverride) {
        // Shortcuts would act on the document that is hidden behind the chooser
        event->accept();
        return true;
    }

    return QDialog::event(event);
}

bool WorkbenchChooser::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize) {
        setGeometry(parentWidget()->rect());
    }

    return QDialog::eventFilter(watched, event);
}

void WorkbenchChooser::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape) {
        dismiss();
    }

    event->accept();
}

#include "moc_WorkbenchChooser.cpp"
