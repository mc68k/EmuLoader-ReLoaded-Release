// The search bar and the filters: the field searched, the controls filter, Miscellaneous,
// Games and Machine Type Filters.
#include "MainWindow.h"

#include "DiagnosticLog.h"
#include "MultiSlot.h"
#include "MachineFilterDialog.h"
#include "TextFile.h"
#include "VclRuntime.h"
#include "ui_FormMain.h"
#include "Favorites.h"
#include "MiscFiltersDialog.h"
#include "SettingsSearch.h"

#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QDialog>
#include <QTimer>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace eld {

void MainWindow::setSearchField(int field) {
    if (field < 0 || field >= GamesFilter::SearchFieldCount) field = GamesFilter::SearchTitle;
    searchField_ = field;
    for (int i = 0; i < GamesFilter::SearchFieldCount; ++i)
        if (QAction* a = menus_.action(kSearchItems[i])) {
            a->setCheckable(true);
            a->setChecked(i == field);
            if (i == field) {
                QLabel* l = ui_->LabelSearchGamesBy_ToolBar;
                l->setText(a->text().remove('&'));
                vcl::place(l, QRect(vcl::logical(l).topLeft(), QSize(l->sizeHint().width(), l->height())));
                layoutSearchPanel(); // the small tool bar puts the text box after the label
            }
        }
}

// FilterSearchBarHelpClick
void MainWindow::searchHelp() {
    QMessageBox box(this);
    box.setWindowTitle(tr("How to use the search bar"));
    box.setIcon(QMessageBox::Information);
    box.setTextFormat(Qt::RichText);
    box.setText(tr(
        "<p><b>1.</b> Type what you want to search for in the text box and press <b>Enter</b> or click the "
        "<b>Apply</b> button.</p>"
        "<p><b>2.</b> You can search by something else: click the settings button and choose it. Some need a file in "
        "<code>arcade\\filters</code>: <code>catver.ini</code> for the category and the version added, "
        "<code>languages.ini</code> for the language; <code>nplayers.ini</code> is optional for the number of "
        "players.</p>"
        "<p><b>3.</b> Click the <b>Reset</b> button to clear the search and go back to the tool bar filters.</p>"
        "<p><b>4.</b> Check <b>Include Tool Bar Filters</b> to search only the games the tool bar filters show "
        "(Parent/Clone, Have/Miss, Driver Status, Misc Filters...).</p>"
        "<p><b>Note</b>: if you change the tool bar filters, apply the search again.</p>"));
    box.exec();
}

// ApplyFilterSearchBar
void MainWindow::applySearch() {
    QLineEdit* ed = ui_->FilterGameTitle_ToolBar;
    if (ed->text().isEmpty()) { // BlinkBkEdit: flash the empty box
        ed->setStyleSheet("QLineEdit { background: #ffc8c8; }");
        QTimer::singleShot(250, ed, [ed] { ed->setStyleSheet({}); });
        return;
    }
    QAction* inc = menus_.action("FilterTextBarIncludeToolBarFilters");
    rememberSelection();
    filter_->setSearch(ed->text(), searchField_, !inc || inc->isChecked());
    afterFilterChange();
}

// After the list was filtered again: keep the selected game if it is still listed, else select the first.
void MainWindow::afterFilterChange() {
    DiagnosticLog::write("filters", QString("ApplyFilters completed; filter=%1; visible=%2").arg(filter_->arcadeFilter()).arg(filter_->rowCount()));
    updateStatus();
    QModelIndex sel;
    if (!selectedBeforeFilter_.isEmpty()) {
        int r = db_.indexOf(selectedBeforeFilter_);
        if (r >= 0) sel = filter_->mapFromSource(model_->index(r, 0));
    }
    if (!sel.isValid() && filter_->rowCount() > 0) sel = filter_->index(0, 0);
    if (sel.isValid()) {
        list_->selectionModel()->setCurrentIndex(sel, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
        gamesView()->scrollTo(sel, QAbstractItemView::PositionAtCenter);
    }
    updateStatus();
}

// Machines button (ButtonGameFilterMachineTypeSystemsMultiClick)
// Miscellaneous Filters (ButtonExtraFiltersClick): saved in ini_files\games_filters.ini
// [Miscellaneous]; the list is filtered again when they change.
// arcade\filters\mame_control_type.ini (LoadControlTypeList): name=title
QList<QPair<QString, QString>> MainWindow::controlTypes() const {
    QList<QPair<QString, QString>> controls;
    QString text;
    if (readTextFile(QDir(fe_.dataDir()).filePath("arcade/filters/mame_control_type.ini"), text))
        for (const QString& line : text.split('\n')) {
            int eq = line.indexOf('=');
            if (eq > 0 && !line.startsWith(';')) controls << qMakePair(line.left(eq).trimmed(), line.mid(eq + 1).trimmed());
        }
    return controls;
}

// The search bar's Controls menu (PopupSearchBarControlsFilter): Include Tool Bar Filters
// ([ListFilter] SearchBarControlsIncludeMainFilters), then the control types; one picked shows
// the games with it, its name in the search box (PopupSearchBarControlsFilterSelectionClick).
void MainWindow::showControlsFilterMenu() {
    const QList<QPair<QString, QString>> controls = controlTypes();
    QMenu menu(this);
    QAction* inc = menu.addAction(tr("Include Tool Bar Filters"));
    inc->setCheckable(true);
    inc->setChecked(fe_.ini().readInteger("ListFilter", "SearchBarControlsIncludeMainFilters", 1) != 0);
    connect(inc, &QAction::toggled, this, [this](bool on) {
        fe_.ini().writeInteger("ListFilter", "SearchBarControlsIncludeMainFilters", on ? 1 : 0);
        fe_.saveIni();
    });
    menu.addSection(tr("Filter games by..."));
    if (controls.isEmpty()) menu.addAction(tr("(mame_control_type.ini was not found)"))->setEnabled(false);
    for (const auto& [name, title] : controls) {
        QAction* a = menu.addAction(title);
        a->setCheckable(true);
        a->setChecked(filter_->controlSearch() == name);
        a->setData(name);
    }
    QWidget* b = ui_->ButtonFilterControls_ToolBar;
    QAction* picked = menu.exec(b->mapToGlobal(QPoint(0, b->height())));
    if (!picked || picked == inc || !picked->data().isValid()) return;
    filterByControl(picked->data().toString());
}

void MainWindow::filterByControl(const QString& control) {
    ui_->FilterGameTitle_ToolBar->setText(control);
    rememberSelection();
    filter_->setControlSearch(control, fe_.ini().readInteger("ListFilter", "SearchBarControlsIncludeMainFilters", 1) != 0);
    afterFilterChange();
}

void MainWindow::openMiscFilters(const QString& find) {
    const QList<QPair<QString, QString>> controls = controlTypes();
    bool romsKnown = false;
    for (const MameGame& g : db_.games())
        if (g.romFlag(MameGame::RomsKnown)) { romsKnown = true; break; }
    MiscFiltersDialog dlg(filter_->miscFilters(), controls, romsKnown || db_.games().isEmpty(), this);
    dlg.move(popupPos(ui_->ButtonExtraFilters, dlg.size()));
    if (!find.isEmpty())
        QTimer::singleShot(150, &dlg, [&dlg, find] { if (auto* w = dlg.findChild<QWidget*>(find)) SettingsSearch::highlight(w); });
    if (dlg.exec() != QDialog::Accepted) return;
    MiscFilters f = dlg.values();
    f.save(fe_.gamesFiltersFile());
    if (f.mainCpu != filter_->miscFilters().mainCpu) { // Filter MAME Games by Main CPU: the CPU row
        MiscFilters g = filter_->miscFilters();
        g.mainCpu = f.mainCpu;
        filter_->setMiscFilters(g, multiSlot_);
        showCpuFilter(f.mainCpu);
    }
    if (f == filter_->miscFilters()) return;
    rememberSelection();
    filter_->clearSearch();
    filter_->setMiscFilters(f, multiSlot_);
    updateFilterIcons();
    afterFilterChange();
}

// Games Filters - MAME and Arcade (ButtonArcadeGamesFiltersClick): arcade\filters\mame_filters.ini.
// Picking one while the favorites list is shown goes back to the whole list, as in the original.
void MainWindow::openGamesFilters() {
    QList<GamesFiltersDialog::Filter> filters;
    QString err;
    if (!GamesFiltersDialog::readFilters(QDir(fe_.dataDir()).filePath("arcade/filters/mame_filters.ini"), filters, &err)) {
        QMessageBox::warning(this, tr("Games Filters - MAME and Arcade"), err);
        return;
    }
    int size = fe_.ini().readInteger("ListFilter", "ArcadeGames_IconSize", 2);
    GamesFiltersDialog dlg(filters, filter_->arcadeFilter(), fe_.resourcesFolder() + "main_icons/arcade_filters/", size, this);
    dlg.move(popupPos(ui_->ButtonArcadeGamesFilters, dlg.size()));
    int r = dlg.exec();
    fe_.ini().writeInteger("ListFilter", "ArcadeGames_IconSize", dlg.iconSize());
    QString sel = dlg.selected();
    if (r != QDialog::Accepted || sel.isEmpty() || (sel == filter_->arcadeFilter() && !filter_->favoritesOnly())) return;
    rememberSelection();
    filter_->clearSearch();
    if (filter_->favoritesOnly()) {
        filter_->setFavoritesOnly(false);
        if (QAction* a = menus_.action("PopupEnableFavorites")) a->setChecked(false);
    }
    filter_->setArcadeFilter(sel);
    updateFilterIcons();
    afterFilterChange();
}

void MainWindow::loadGameFilters() {
    const QString base = Frontend::fileBase(emulator_);
    multiSlot_ = MiscFilters::loadMultiSlot(MultiSlot::cartFile(fe_.gamesFolder(), base, "neogeo"),
                                            MultiSlot::cartFile(fe_.gamesFolder(), base, "stv"));
    GamesFiltersDialog::readFilters(QDir(fe_.dataDir()).filePath("arcade/filters/mame_filters.ini"), arcadeFilters_, nullptr);
    filter_->setMiscFilters(MiscFilters::load(fe_.gamesFiltersFile()), multiSlot_);
}

QString MainWindow::arcadeFilterTitle(const QString& name) const {
    for (const auto& f : arcadeFilters_)
        if (f.name == name) return f.group.isEmpty() ? f.description : f.group + " -> " + f.description;
    return name;
}

void MainWindow::openMachineFilter() {
    MachineFilterDialog dlg(filter_->machineTypes(), fe_.resourcesFolder() + "main_icons", this);
    QPoint at = ui_->ButtonGameFilterMachineTypeSystemsMulti->mapToGlobal(QPoint(10, ui_->ButtonGameFilterMachineTypeSystemsMulti->height() + 1));
    dlg.move(at);
    if (dlg.exec() != QDialog::Accepted) return;
    rememberSelection();
    filter_->clearSearch();
    filter_->setMachineTypes(dlg.machineTypes());
    MachineFilterDialog::save(fe_.gamesFiltersFile(), dlg.machineTypes());
    afterFilterChange();
    showMachinesPanel(); // Enable MAME Machines Filter Panel
}

} // namespace eld
