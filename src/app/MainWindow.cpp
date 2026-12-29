#include "BuildRev.h"
#include "MainWindow.h"

#include <exception>
#include <new>

#include <QLocale>
#include "SplashScreen.h"
#include "Bidi.h"
#include "Plurals.h"

#include "ScriptFonts.h"
#include "DiagnosticLog.h"
#include "MultiSlot.h"
#include "SoftwareLists.h"
#include "GamesListDelegate.h"
#include "MachineFilterDialog.h"
#include "PreferencesDialog.h"
#include "TextFile.h"
#include "VclRuntime.h"
#include "ui_FormMain.h"
#include "ImageLayouts.h"
#include "Favorites.h"
#include "ImageFinder.h"
#include "ImageView.h"
#include "ProgressWindow.h"
#include "SettingsDialog.h"
#include "GamesIconView.h"
#include "ThumbnailSettingsDialog.h"
#include "NightMode.h"
#include "ImageDeleteRenameDialog.h"

#include <QThreadPool>
#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QGuiApplication>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMessageBox>
#include <QFileInfo>
#include <QScreen>
#include <QDialog>
#include <QScrollBar>
#include <QPainter>
#include <QProcess>
#include <QTimer>
#include <QTreeView>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace eld {


#ifndef EL_PRODUCT_NAME // set in CMakeLists.txt
#define EL_PRODUCT_NAME "EmuLoader ReLoaded"
#define EL_VERSION_LABEL ""
#endif

// Our own settings inside EmuLoader.ini ([EmuLoaderQt] in earlier builds: moved by Frontend::open).
static const char* kSection = "EmuLoaderRL";

MainWindow::MainWindow(Frontend& fe, QWidget* parent) : QWidget(parent), ui_(new Ui::FormMain), fe_(fe) {
    ui_->setupUi(this);
    vcl::apply(this);
    vcl::useQtDocking(this); // (its docking and anchors by Qt layouts)
    // Enable Diagnostic Log: main() opened it; a main window on another data folder opens its own
    if (DiagnosticLog::file() != fe_.userFile("diagnostic.log"))
        DiagnosticLog::open(fe_.userFile("diagnostic.log"), QStringLiteral(EL_PRODUCT_NAME " " EL_VERSION_LABEL " (build " EL_BUILD_REV ")"),
                            fe_.ini().readBool("Preferences", "DiagnosticLog", false), false);
    { // every window that opens goes in the log, by its title (the original logs its message boxes)
        struct DialogLog : QObject {
            using QObject::QObject;
            bool eventFilter(QObject* o, QEvent* e) override {
                if (e->type() == QEvent::Show && DiagnosticLog::enabled())
                    if (auto* d = qobject_cast<QDialog*>(o)) {
                        QString text = d->windowTitle();
                        if (auto* box = qobject_cast<QMessageBox*>(d)) text += "; " + box->text().left(300);
                        DiagnosticLog::write("dialog", QString("%1: %2").arg(QString::fromLatin1(d->metaObject()->className()), text));
                    }
                return false;
            }
        };
        static bool installed = false;
        if (!installed) {
            installed = true;
            qApp->installEventFilter(new DialogLog(qApp));
        }
    }
    // a name: the same in every language (while testing, with the version and build: which package it is)
#if defined(EL_TITLE_BUILD) && EL_TITLE_BUILD && defined(EL_BUILD_REV)
    setWindowTitle(QStringLiteral(EL_PRODUCT_NAME " " EL_VERSION_LABEL " (build " EL_BUILD_REV ")"));
#else
    setWindowTitle(QStringLiteral(EL_PRODUCT_NAME));
#endif
    setWindowIcon(QIcon(QDir(fe_.dataDir()).filePath("EmuLoader.ico")));
    if (fe_.emulatorFile(SystemId::MAME).isEmpty() && !fe_.emulatorFile(SystemId::HBMAME).isEmpty())
        emulator_ = SystemId::HBMAME;

    // The images panel is positioned in code in the original; here it simply fills the
    // area under the images tool bar (and the picture fills the panel).
    ui_->PanelImagesDocuments->setProperty("vclAlign", "alClient");
    ui_->Images->setProperty("vclAlign", "alClient");
    vcl::relayout(ui_->PanelScreenshotsArea);
    vcl::relayout(ui_->PanelImage);

    model_ = new GamesModel(db_, fe_.resourcesFolder() + "gameslist_icons", this);
    nightOn_ = fe_.ini().readBool("Preferences", "NightModeEnabled", false);
    {
        GameFonts f;
        f.setNight(nightOn_);
        f.load(gameFontsFile());
        model_->setFonts(f);
    }
    filter_ = new GamesFilter(model_, this);
    ProgressWindow::setLook(StartupSplash::imagesFolder(fe_), StartupSplash::settingsFile(fe_));
    setupList();
    setupMenus();
    setupMachinesPanel();
    setGameIconSize(gameIconSize_, false); // tick the menu item, now that the menus exist
    setupToolBar();
    setupImagePanel();
    setupGameDocs();
    docsReady_ = true;
    restoreState();
    applyToolBarPlacement(); // Show Tool Bar, Bound to Games Panel
    applyPreferences();
    if (nightOn_) applyNight(true, false); // [Preferences] NightModeEnabled
    loadGamesList();
    if (docsAtStartup_) { // (no games list to read them with)
        const QStringList folders = GameDocs::datFolders(fe_.dataDir(), fe_.mameFolder(emulator_));
        GameDocs fresh;
        try {
            StartupSplash::runWhileShowing([&] { fresh.load(folders); });
        } catch (const std::exception& e) { // (no memory left, most likely): no documents, and say so
            fresh = GameDocs();
            reportLoadFailure(tr("The game documents couldn't be read."), e);
        }
        docs_ = std::move(fresh);
        docsAtStartup_ = false;
        updateDocs();
    }
    // MAME in full screen can change the screen's resolution; when it's put back, draw afresh.
    for (QScreen* sc : QGuiApplication::screens())
        connect(sc, &QScreen::geometryChanged, this, [this] { QTimer::singleShot(200, this, [this] { fullRepaint(); }); });
    if (fe_.imported()) QTimer::singleShot(0, this, [this] { firstStartImported(); });
    else QTimer::singleShot(0, this, [this] { startupSetupCheck(); }); // no emulator, or no games list
    StartupSplash::status({}, tr("Ready."));
}

// The first start in an EmuLoader folder: the user's data was copied from the original EmuLoader
// (Frontend::importOriginal). Says so, then makes the games list from MAME, as the original's
// isn't copied.
void MainWindow::firstStartImported() {
    if (StartupSplash::active() || !isVisible()) { // after the splash screen, over the main window
        QTimer::singleShot(100, this, [this] { firstStartImported(); });
        return;
    }
    setupPending_ = false;
    SetupAsking asking(this);
    QString text = fe_.importedFromCopy()
                       ? tr("<p>%1 keeps its settings in:<br><b>%2</b></p>"
                            "<p>Your settings, games lists, favorites, play history, custom parameters and image and video "
                            "settings were copied from your earlier copy of %1. Its files are not changed.</p>")
                             .arg(QStringLiteral(EL_PRODUCT_NAME), QDir::toNativeSeparators(fe_.userDir()))
                       : tr("<p>%1 now keeps its own settings, in:<br><b>%2</b></p>"
                            "<p>Your settings, favorites, play history, custom parameters and image and video settings were "
                            "copied from EmuLoader. EmuLoader's own files are not changed, now or later.</p>")
                             .arg(QStringLiteral(EL_PRODUCT_NAME), QDir::toNativeSeparators(fe_.userDir()));
    if (!fe_.importFailures().isEmpty()) {
        QStringList shown = fe_.importFailures().mid(0, 10);
        if (fe_.importFailures().size() > 10) shown << tr("... and %1 more").arg(fe_.importFailures().size() - 10);
        text += tr("<p>These files could not be copied, and were skipped:<br>%1</p>").arg(shown.join("<br>"));
    }
    bool canCreate = QFileInfo::exists(fe_.emulatorFile(emulator_)) && !QFileInfo::exists(fe_.databaseFile(emulator_));
    if (canCreate)
        text += tr("<p>The games list is made again from %1, so that it matches your version. Click OK to create it now.</p>")
                    .arg(Frontend::section(emulator_));
    QMessageBox box(QMessageBox::Information, QStringLiteral(EL_PRODUCT_NAME), text, QMessageBox::Ok, this);
    box.setTextFormat(Qt::RichText);
    box.exec();
    if (canCreate) createGamesList();
    else startupSetupCheck(); // MAME isn't set up (or its file isn't there)
}

MainWindow::~MainWindow() {
    QThreadPool::globalInstance()->waitForDone(); // images still being read in the background
}

bool MainWindow::startMaximized() const {
    return fe_.ini().readString("Configuration", "WindowState", "Maximized") == "Maximized"; // (maximized the first time)
}

void MainWindow::setupList() {
    list_ = ui_->GamesListView;
    list_->setModel(filter_);
    list_->setRootIsDecorated(false);
    list_->setUniformRowHeights(true);
    list_->setSortingEnabled(true);
    list_->setAllColumnsShowFocus(true);
    list_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    list_->setContextMenuPolicy(Qt::CustomContextMenu);
    list_->sortByColumn(GamesModel::Title, Qt::AscendingOrder);
    list_->header()->setSectionsMovable(true);
    list_->header()->setFirstSectionMovable(false);
    // Sorted by another column (its header clicked): the selected game stays selected but would
    // be left wherever the sort put it, out of sight; the list goes to it.
    connect(list_->header(), &QHeaderView::sortIndicatorChanged, this, [this] {
        QTimer::singleShot(0, this, [this] {
            const QModelIndex cur = list_->currentIndex();
            if (cur.isValid()) list_->scrollTo(cur, QAbstractItemView::PositionAtCenter);
        });
    });
    applyColumns();
    // Right-click the header to show/hide columns (PopupGamesColumns in the original).
    list_->header()->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(list_->header(), &QWidget::customContextMenuRequested, this, [this](const QPoint& p) {
        QMenu m(this);
        // PopupGamesColumns (Customize Columns, the header font, Reset), then each column to show or hide
        if (QMenu* cols = menus_.menu("PopupGamesColumns")) {
            m.addActions(cols->actions());
            m.addSeparator();
        }
        for (int c = 1; c < GamesModel::ColumnCount; ++c) {
            QAction* a = m.addAction(GamesModel::columnTitle(c));
            a->setCheckable(true);
            a->setChecked(!list_->header()->isSectionHidden(c));
            connect(a, &QAction::toggled, this, [this, c](bool on) { list_->header()->setSectionHidden(c, !on); });
        }
        m.exec(list_->header()->mapToGlobal(p));
    });
    // The original's column header: Segoe UI 9, 23 pixels high; the last column keeps its own
    // width instead of stretching to the edge, so it can be resized like the others.
    list_->header()->setStretchLastSection(false);
    applyHeaderFont();
    list_->header()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    setGameIconSize(fe_.ini().readInteger("Preferences", "GameIconSize", 3), false);
    list_->setFont(ScriptFonts::shown(model_->fonts().allSystems)); // GamesListView.Font: [All Systems] (else the parent font)
    list_->installEventFilter(this);
    listDelegate_ = new GamesListDelegate(list_, model_, filter_);
    listDelegate_->setFavoriteIcon(QIcon(fe_.mainIcon("favorite_game.ico")));
    list_->setItemDelegate(listDelegate_);
    list_->viewport()->installEventFilter(this);
    // With a background image the whole list is repainted on scroll, so the image stays put.
    for (QScrollBar* sb : {list_->verticalScrollBar(), list_->horizontalScrollBar()})
        connect(sb, &QScrollBar::valueChanged, this, [this] { if (!listBackground_.isNull()) list_->viewport()->update(); });
    connect(list_, &QTreeView::doubleClicked, this, [this] { runGameOnMouseRelease(); });
    connect(list_, &QWidget::customContextMenuRequested, this,
            [this](const QPoint& p) { showGamesMenu(list_->viewport()->mapToGlobal(p)); });
    connect(list_->selectionModel(), &QItemSelectionModel::currentChanged, this, [this] {
        updateStatus();
        findVideoPreview(true); // (first: a Video panel shows "No Video" when there's none)
        updateImage();
        findManual();
        if (docsReady_) updateDocs();
    });
}

// The games list's menu (PopupMenuGamesList), for whichever view shows the games.
void MainWindow::showGamesMenu(const QPoint& global) {
    {
        QMenu* m = menus_.menu("PopupMenuGamesList");
        if (!m || !currentGame()) return;
        // Show the real names in captions, as EmuLoader does ("Set [gamename] Custom Game Options").
        const MameGame* g = currentGame();
        for (QAction* a : m->findChildren<QAction*>()) {
            if (!a->property("origText").isValid()) a->setProperty("origText", a->text());
            QString t = a->property("origText").toString();
            t.replace("[gamename]", "[" + g->name + "]").replace("[drivername]", "[" + QFileInfo(g->driver).completeBaseName() + "]");
            t.replace("[parentset]", "[" + (g->cloneOf.isEmpty() ? g->name : g->cloneOf) + "]");
            a->setText(t);
        }
        prepareCustomParamsMenu(*g);
        // A software list game: the machine it runs with; no custom settings of its own (the
        // machine's are used), as the original.
        const bool soft = g->isSoftware(), oneGame = list_->selectionModel()->selectedRows().size() <= 1;
        if (QAction* a = menus_.action("PopupMachineToRunGame")) a->setVisible(soft && oneGame && !filter_->machinePanel());
        if (QAction* a = menus_.action("PopupCustomSettings")) a->setVisible(!soft);
        // Add to / Remove from: only the one that applies for one game, both for several (PopupMenuGamesListPopup)
        const bool several = list_->selectionModel()->selectedRows().size() > 1;
        QList<QPair<QAction*, bool>> shown{
            {menus_.action("PopupAddToFavorites"), !filter_->favoritesOnly() && (several || !favorites_.contains(g->key()))},
            {menus_.action("PopupDeleteFromFavorites"), several || favorites_.contains(g->key())},
            {menus_.action("PopupSetCategory"), !soft || several},
            {menus_.action("PopupAddToSpecialList"), several || !special_.contains(g->key())},
            {menus_.action("PopupRemoveFromSpecialList"), several || special_.contains(g->key())}};
        for (auto& [a, on] : shown)
            if (a) a->setVisible(on);
        m->exec(global);
        for (auto& [a, on] : shown)
            if (a) a->setVisible(true); // their shortcut keys work whatever the game
    }
}

// The views other than Details and Grouped: the same games and the same selection, drawn as
// icons, tiles or thumbnails, in the list's place.
void MainWindow::setupIconView() {
    iconView_ = new GamesIconView(model_, filter_, list_->parentWidget());
    iconView_->setSelectionModel(list_->selectionModel());
    iconView_->setContextMenuPolicy(Qt::CustomContextMenu);
    iconView_->setFont(list_->font());
    iconView_->hide();
    iconView_->installEventFilter(this);
    iconView_->setFavoriteIcon(QIcon(fe_.mainIcon("favorite_game.ico")));
    iconView_->setSpecialIcon(QIcon(fe_.mainIcon("special.ico")));
    iconView_->findSnapshot = [this](const QString& name, const QString& parent) {
        return imageFinder_.find(1, name, parent, 1); // the in-game snapshot (category 1)
    };
    iconView_->pictureShape = [this](const MameGame& g) { return pictureShape(g); };
    iconView_->viewport()->installEventFilter(this);
    connect(iconView_, &QListView::doubleClicked, this, [this] { runGameOnMouseRelease(); });
    connect(iconView_, &QWidget::customContextMenuRequested, this,
            [this](const QPoint& p) { showGamesMenu(iconView_->viewport()->mapToGlobal(p)); });
    ThumbnailSettings ts;
    ts.load(fe_.gamesFiltersFile());
    iconView_->setThumbnails(ts);
    iconView_->setTileSize(fe_.ini().readInteger("Preferences", "TilesViewCellSize", 3));
    // View mode (ButtonViewModeDetailsClick): [Configuration] ViewMode
    const char* modes[] = {"ButtonViewModeDetails", "ButtonViewModeGrouped", "ButtonViewModeSmallIcons",
                           "ButtonViewModeLargeIcons", "ButtonViewModeTiles", "ButtonViewModeThumbnails"};
    for (int i = 0; i < 6; ++i) {
        if (QAction* a = menus_.action(modes[i])) a->setCheckable(true);
        menus_.on(modes[i], [this, i] { setViewMode(i); });
    }
    const char* tiles[] = {"PopupTilesViewCellSizeUltraLarge", "PopupTilesViewCellSizeMegaLarge",
                           "PopupTilesViewCellSizeExtraLarge", "PopupTilesViewCellSizeStandard"};
    for (int i = 0; i < 4; ++i) {
        if (QAction* a = menus_.action(tiles[i])) {
            a->setCheckable(true);
            a->setChecked(i == iconView_->tileSize());
        }
        menus_.on(tiles[i], [this, i, tiles] {
            iconView_->setTileSize(i);
            for (int k = 0; k < 4; ++k)
                if (QAction* a = menus_.action(tiles[k])) a->setChecked(k == i);
            fe_.ini().writeInteger("Preferences", "TilesViewCellSize", i);
            gamesView()->scrollTo(list_->currentIndex(), QAbstractItemView::PositionAtCenter);
        });
    }
    // Thumbnails: Customize, Show Parent Thumbnails, Show Images, Reload, Delete Selected Game Snapshot
    for (const char* n : {"MenuThumbnailSettings", "PopupThumbnailSettings"}) menus_.on(n, [this] { openSettings("Thumbnails"); });
    for (const char* n : {"MenuThumbnailShowParentThumbs", "PopupThumbnailShowParentThumbs"}) {
        if (QAction* a = menus_.action(n)) { a->setCheckable(true); a->setChecked(ts.showParent); }
        menus_.on(n, [this, n] {
            ThumbnailSettings t = iconView_->thumbnails();
            QAction* a = menus_.action(n);
            t.showParent = a && a->isChecked();
            for (const char* m : {"MenuThumbnailShowParentThumbs", "PopupThumbnailShowParentThumbs"})
                if (QAction* b = menus_.action(m)) b->setChecked(t.showParent);
            iconView_->setThumbnails(t);
            t.save(fe_.gamesFiltersFile());
        });
    }
    // Show Images: the image panel's Show Images (MenuShowImages), from here too
    for (const char* n : {"MenuThumbnailShowImages", "PopupThumbnailShowImages"}) {
        QAction* a = menus_.action(n);
        QAction* main = menus_.action("MenuShowImages");
        if (!a || !main) continue;
        a->setCheckable(true);
        a->setChecked(main->isChecked());
        connect(main, &QAction::toggled, a, &QAction::setChecked);
        menus_.on(n, [main, a] { if (main->isChecked() != a->isChecked()) main->trigger(); });
    }
    if (QAction* a = menus_.action("MenuThumbnailAlphaBlendedIcons")) a->setVisible(false); // drawn blended anyway
    menus_.on("PopupThumbnailReloadThumbnailsSelectedGames", [this] { iconView_->reloadThumbnails(true); });
    menus_.on("PopupThumbReloadAll", [this] { iconView_->reloadThumbnails(false); });
    menus_.on("PopupThumbDeleteSelectedGameSnapshot", [this] { // PopupThumbDeleteSelectedGameSnapshotClick
        const MameGame* g = currentGame();
        if (!g || list_->selectionModel()->selectedRows().size() > 1) return;
        const ThumbnailSettings& t = iconView_->thumbnails();
        const ImageFinder::Found f = imageFinder_.find(1, g->imageName(), t.showParent ? g->imageParent() : QString(), 1);
        if (!f.ok || f.zipped()) return; // not in a zip file
        ImageDeleteRenameDialog::Input in;
        in.file = f.file;
        in.game = *g;
        in.gameIcon = model_->icon(*g);
        in.nameLine = gameNameLine(currentGame());
        in.system = emulator_ == SystemId::HBMAME ? QStringLiteral("HBMAME") : QStringLiteral("MAME");
        in.categoryIcon = resourceIcon(QString(ImageFinder::category(1).icon) + ".ico", false);
        in.rename = false;
        if (ImageDeleteRenameDialog::run(in, this)) {
            iconView_->reloadThumbnails(true);
            forgetImageCount();
            updateImage();
        }
    });
    setViewMode(std::clamp(fe_.ini().readInteger("Configuration", "ViewMode", GamesIconView::Details), int(GamesIconView::Details),
                           int(GamesIconView::Thumbnails)),
                false);
}

// Thumbnail Settings > Customize (MenuThumbnailSettingsClick)
void MainWindow::addThumbnailsPage(SettingsDialog& s, QVector<std::function<void()>>& after) {
    ThumbnailSettingsDialog::Input in;
    in.settings = iconView_->thumbnails();
    in.model = model_;
    in.filter = filter_;
    in.look = lightSettings_;
    in.favoriteIcon = QIcon(fe_.mainIcon("favorite_game.ico"));
    in.specialIcon = QIcon(fe_.mainIcon("special.ico"));
    in.findSnapshot = iconView_->findSnapshot;
    in.pictureShape = iconView_->pictureShape;
    in.apply = [this](const ThumbnailSettings& settings) { iconView_->setThumbnails(settings); };
    auto* dlg = new ThumbnailSettingsDialog(in, &s);
    s.addDialog(tr("Thumbnails"), dlg, "ButtonConfirm", "ButtonAbort"); // (the preview as big as the window allows)
    after << [this, dlg] {
        if (dlg->result() != QDialog::Accepted) return;
        iconView_->thumbnails().save(fe_.gamesFiltersFile());
        for (const char* n : {"MenuThumbnailShowParentThumbs", "PopupThumbnailShowParentThumbs"})
            if (QAction* a = menus_.action(n)) a->setChecked(iconView_->thumbnails().showParent);
    };
}

QAbstractItemView* MainWindow::gamesView() const {
    return iconView_ && iconView_->isVisibleTo(iconView_->parentWidget()) ? static_cast<QAbstractItemView*>(iconView_)
                                                                          : static_cast<QAbstractItemView*>(list_);
}

// ButtonViewModeDetailsClick / ViewModeToggle
void MainWindow::setViewMode(int mode, bool save) {
    const char* modes[] = {"ButtonViewModeDetails", "ButtonViewModeGrouped", "ButtonViewModeSmallIcons",
                           "ButtonViewModeLargeIcons", "ButtonViewModeTiles", "ButtonViewModeThumbnails"};
    for (int i = 0; i < 6; ++i)
        if (QAction* a = menus_.action(modes[i])) a->setChecked(i == mode);
    const bool hadFocus = gamesView()->hasFocus();
    QHeaderView* h = list_->header();
    if (mode == GamesIconView::Grouped && !filter_->grouped()) { // the columns can't sort the groups: keep the sort for later
        sortBeforeGroups_ = {h->sortIndicatorSection(), h->sortIndicatorOrder()};
        filter_->setGrouped(true);
        filter_->sort(GamesModel::Title, Qt::AscendingOrder);
        h->setSortIndicatorShown(false);
        h->setSectionsClickable(false);
        list_->setUniformRowHeights(false);
    } else if (mode != GamesIconView::Grouped && filter_->grouped()) {
        filter_->setGrouped(false);
        h->setSortIndicatorShown(true);
        h->setSectionsClickable(true);
        list_->setUniformRowHeights(true);
        list_->sortByColumn(sortBeforeGroups_.first, sortBeforeGroups_.second);
    }
    const bool icons = mode >= GamesIconView::SmallIcons;
    if (icons) {
        iconView_->setGeometry(list_->geometry());
        iconView_->setMode(mode);
    }
    iconView_->setVisible(icons);
    list_->setVisible(!icons);
    if (icons) iconView_->raise();
    for (const char* n : {"MenuCustomizeColumns", "MenuCustomizeColumnsHeaderFont", "MenuDefaultColumnsHeaderFont"})
        if (QAction* a = menus_.action(n)) a->setVisible(!icons); // IsDetailsView or IsGroupedView
    if (QAction* a = menus_.action("PopupThumbnails")) a->setVisible(mode == GamesIconView::Thumbnails);
    const QModelIndex cur = list_->currentIndex(); // after the sort changed
    if (cur.isValid()) gamesView()->scrollTo(cur, QAbstractItemView::PositionAtCenter);
    if (hadFocus) gamesView()->setFocus();
    if (save) fe_.ini().writeInteger("Configuration", "ViewMode", mode);
}

// A double-click runs the game once the button is up: run at the second press, EmuLoader could
// be minimized before the release, which then went to MAME; back, the list still took the button
// as held and selected every game the mouse went over.
void MainWindow::runGameOnMouseRelease() {
    if (QGuiApplication::mouseButtons() == Qt::NoButton) {
        runGame();
        return;
    }
    runOnMouseRelease_ = true;
    QTimer::singleShot(1500, this, [this] { // (a release that never came)
        if (!runOnMouseRelease_) return;
        runOnMouseRelease_ = false;
        runGame();
    });
}

// Is the left button really down? (Windows' own state; elsewhere Qt's)
static bool leftButtonDown() {
#ifdef Q_OS_WIN
    return GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON) & 0x8000;
#else
    return QGuiApplication::mouseButtons() & Qt::LeftButton;
#endif
}

bool MainWindow::eventFilter(QObject* o, QEvent* e) {
    if (o == ui_->ImagesToolBarButtons && e->type() == QEvent::Resize) layoutImageToolBar(); // (what fits)
    const bool gamesViewport = (list_ && o == list_->viewport()) || (iconView_ && o == iconView_->viewport());
    if (gamesViewport && e->type() == QEvent::MouseButtonRelease && runOnMouseRelease_) {
        runOnMouseRelease_ = false;
        QTimer::singleShot(0, this, [this] { runGame(); });
    }
    if (gamesViewport && e->type() == QEvent::MouseMove) {
        // a release missed (it went to another window): the button is taken as held, and moving
        // the mouse would select games; the list's drag is ended instead
        auto* me = static_cast<QMouseEvent*>(e);
        if ((me->buttons() & Qt::LeftButton) && !leftButtonDown()) {
            QMouseEvent up(QEvent::MouseButtonRelease, me->position(), me->globalPosition(), Qt::LeftButton, Qt::NoButton,
                           me->modifiers());
            QCoreApplication::sendEvent(o, &up);
            return true;
        }
    }
    if (o == ui_->MachinesListSidePanel && e->type() == QEvent::KeyPress) { // Enter: the machine's games
        const int k = static_cast<QKeyEvent*>(e)->key();
        if (k == Qt::Key_Return || k == Qt::Key_Enter) {
            const QModelIndex i = ui_->MachinesListSidePanel->currentIndex();
            if (i.isValid()) useMachine(i.siblingAtColumn(0).data(Qt::UserRole + 1).toString());
            return true;
        }
    }
    if (dimensionsPanel_) {
        if (e->type() == QEvent::Resize && (qobject_cast<ImageView*>(o) || o == list_))
            QTimer::singleShot(0, this, [this] { updateLayoutDimensions(); });
    }
    if (iconView_ && o == list_ && (e->type() == QEvent::Resize || e->type() == QEvent::Move)) {
        iconView_->setGeometry(list_->geometry()); // the other views take the list's place
    }
    if (dimensionsPanel_) {
        if (e->type() == QEvent::MouseButtonRelease && o->objectName() == "PanelImageLayoutDimensButtonClose") {
            if (QAction* a = menus_.action("PopupImageShowLayoutDimensions")) a->trigger(); // unchecks it
            return true;
        }
    }
    if (o == ui_->ToolBarButtons && e->type() == QEvent::Resize && toolButtonHeight_) placeToolBarButtons();
    if (list_ && o == list_->viewport() && e->type() == QEvent::Paint && !listBackground_.isNull()) {
        // GamesListView.BackGround: the image tiled, or once at the top left, over the color.
        QPainter p(list_->viewport());
        p.fillRect(list_->viewport()->rect(), LightMode::qc(lightSettings_.listBack));
        // In night mode the picture is drawn faint: the tiled logo at full strength made the
        // games' titles harder to pick out.
        if (nightOn_) p.setOpacity(0.45);
        if (lightSettings_.listTile) p.drawTiledPixmap(list_->viewport()->rect(), listBackground_);
        else p.drawPixmap(0, 0, listBackground_);
        return false; // the list draws its rows on top
    }
    if (list_ && o == list_ && (e->type() == QEvent::FocusIn || e->type() == QEvent::FocusOut))
        list_->viewport()->update(); // the selection bar has an "inactive" look
    if (iconView_ && o == iconView_ && (e->type() == QEvent::FocusIn || e->type() == QEvent::FocusOut))
        iconView_->viewport()->update();
    if ((o == list_ || (iconView_ && o == iconView_)) && e->type() == QEvent::KeyPress) {
        auto* k = static_cast<QKeyEvent*>(e);
        if (k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) {
            runGame();
            return true;
        }
        const QString t = k->text();
        if (!t.isEmpty() && t.at(0).isPrint() && !(k->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) {
            incrementalSearch(t);
            return true;
        }
    }
    if (o == ui_->FilterGameTitle_ToolBar && e->type() == QEvent::KeyPress &&
        static_cast<QKeyEvent*>(e)->key() == Qt::Key_Escape) {
        ui_->FilterGameTitle_ToolBar->clear(); // Esc clears the text (the list stays as it is)
        return true;
    }
    return QWidget::eventFilter(o, e);
}

// Typing in the games list selects the next game whose title (or set name: Menu Options > Games
// List > Incremental Search) starts with what was typed (GamesListViewIncrementalSearch).
void MainWindow::incrementalSearch(const QString& typed) {
    if (!typedSearchTimer_.isValid() || typedSearchTimer_.elapsed() > QApplication::keyboardInputInterval()) typedSearchText_.clear();
    typedSearchTimer_.start();
    // the same letter again: the next game with it (as Windows lists do)
    const bool again = typedSearchText_.size() == 1 && typed.compare(typedSearchText_, Qt::CaseInsensitive) == 0;
    if (!again) typedSearchText_ += typed;
    const bool byName = fe_.ini().readInteger("Preferences", "IncrementalSearch", 0) == 1;
    const int rows = filter_->rowCount();
    if (!rows) return;
    const int cur = list_->currentIndex().isValid() ? list_->currentIndex().row() : -1;
    const int first = typedSearchText_.size() == 1 ? cur + 1 : std::max(cur, 0); // a longer text may still fit this one
    for (int n = 0; n < rows; ++n) {
        const int r = (first + n) % rows;
        const MameGame& g = model_->game(filter_->mapToSource(filter_->index(r, 0)).row());
        if ((byName ? g.name : model_->title(g)).startsWith(typedSearchText_, Qt::CaseInsensitive)) {
            QModelIndex i = filter_->index(r, 0);
            list_->selectionModel()->setCurrentIndex(i, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
            gamesView()->scrollTo(i);
            return;
        }
    }
}

// The games tool bar: shown or not, across the window or over the games list only (Bound to
// Games Panel: PanelToolBar's parent is PanelGamesArea, as in the original).
void MainWindow::applyToolBarPlacement() {
    QAction* show = menus_.action("MenuEnableToolBar");
    QAction* bound = menus_.action("MenuBoundToGamesPanel");
    const bool on = !show || show->isChecked(), inGames = bound && bound->isChecked();
    QWidget* bar = ui_->PanelToolBar;
    QWidget* old = bar->parentWidget();
    QWidget* want = inGames ? static_cast<QWidget*>(ui_->PanelGamesArea) : static_cast<QWidget*>(this);
    if (old != want) {
        const int h = bar->height();
        bar->setParent(want);
        vcl::put(bar, QRect(0, -1, want->width(), h)); // first of the top-aligned panels
    }
    bar->setVisible(on);
    if (QAction* a = menus_.action("PopupShowToolBar")) a->setVisible(!on);
    if (QAction* a = menus_.action("PopupMainMenu")) a->setVisible(!on);
    WinIni& ini = fe_.ini();
    ini.writeInteger("ToolBar", "GamesFilters_Visible", on ? 1 : 0);
    ini.writeInteger("ToolBar", "GamesFilters_BoundToGamesPanel", inGames ? 1 : 0);
    vcl::relayout(this);
    vcl::relayout(ui_->PanelGamesArea);
    if (on) {
        vcl::relayout(bar);
        placeToolBarButtons();
    }
}

void MainWindow::setScreenshotsWidth(int w) {
    vcl::place(ui_->PanelScreenshotsArea, QRect(vcl::logical(ui_->PanelScreenshotsArea).topLeft(), QSize(w, ui_->PanelScreenshotsArea->height())));
    vcl::relayout(this);
    updateImage();
}

const MameGame* MainWindow::currentGame() const {
    QModelIndex i = list_->currentIndex();
    if (!i.isValid()) return nullptr;
    return &model_->game(filter_->mapToSource(i).row());
}

void MainWindow::loadGamesList() {
    QString err;
    filter_->setHbmame(emulator_ == SystemId::HBMAME);
    imageFinder_.setSoftwareLists(SoftwareLists::made(softwareFolder())); // (the system's: their games' pictures)
    { // the multi-slot Neo-Geo MVS / ST-V games of this system (Misc Filters, made with the games list)
        const QString base = Frontend::fileBase(emulator_);
        multiSlot_ = MiscFilters::loadMultiSlot(MultiSlot::cartFile(fe_.gamesFolder(), base, "neogeo"),
                                                MultiSlot::cartFile(fe_.gamesFolder(), base, "stv"));
        filter_->setMiscFilters(filter_->miscFilters(), multiSlot_);
    }
    // Create MAME / HBMAME Software Games List: the system shown
    if (QAction* a = menus_.action("MenuCreateMAMESoftwareListGames")) a->setVisible(emulator_ == SystemId::MAME);
    if (QAction* a = menus_.action("MenuCreateHBMAMESoftwareListGames")) a->setVisible(emulator_ == SystemId::HBMAME);
    if (QFileInfo::exists(fe_.databaseFile(emulator_))) {
        StartupSplash::status(tr("Load Games List"), tr("Loading games list."));
        // read on another thread while the splash screen's effect plays (at startup)
        ElDatabase fresh;
        const bool withDocs = docsAtStartup_; // (the game documents too, at startup)
        const QStringList docsFolders = withDocs ? GameDocs::datFolders(fe_.dataDir(), fe_.mameFolder(emulator_)) : QStringList();
        GameDocs freshDocs;
        UserCategories mine;
        bool mineRead = true;
        const bool fromParent = categoryFromParent();
        try {
            StartupSplash::runWhileShowing([&] {
                if (withDocs) freshDocs.load(docsFolders);
                fresh.load(fe_.databaseFile(emulator_), fe_.statusFile(emulator_), &err);
                fresh.loadCatver(catverFile()); // Category / Version Added
                mineRead = mine.load(userCategoriesFile()); // the user's own, and clones' from their parents
                applyCategories(fresh.games(), mine, fromParent);
                fresh.loadSoftwareLists(fe_.softwareListsFile(emulator_));                      // machines with software lists
                fresh.loadMessIni(QDir(fe_.dataDir()).filePath("arcade/filters/mess.ini"));  // other non-arcade machines
                fresh.loadNPlayers(QDir(fe_.dataDir()).filePath("arcade/filters/nplayers.ini")); // Number of Players
                fresh.loadLanguages(QDir(fe_.dataDir()).filePath("arcade/filters/languages.ini")); // Language
                // the software list games (arcade\mame_softwarelist_games), after the machines
                fresh.setSoftware(SoftwareLists::loadAll(softwareFolder(), SoftwareLists::excluded(softwareExcludeFile())));
            });
        } catch (const std::exception& e) { // (no memory left, most likely): an empty list, and say so
            fresh = ElDatabase();
            freshDocs = GameDocs();
            reportLoadFailure(tr("The games list couldn't be read."), e);
        }
        db_ = std::move(fresh);
        userCategories_ = mine;
        categoriesRead_ = mineRead;
        if (withDocs) {
            docs_ = std::move(freshDocs);
            docsAtStartup_ = false;
        }
        loadPlayStats();
        model_->reload();
        applyColumns(); // a model reset clears the header layout
        // At startup, the game of Select Game at Startup when there's one (ReselectItem), else the
        // last selected game.
        QStringList names{fe_.ini().readString("Selected", "LastSelected")};
        if (!startedUp_ && fe_.ini().readInteger(kStartupSection, "SystemID", -1) == int(emulator_))
            names.prepend(startupGame());
        startedUp_ = true;
        for (const QString& name : names) {
            QModelIndex sel;
            for (int r = 0; r < filter_->rowCount() && !sel.isValid(); ++r)
                if (model_->game(filter_->mapToSource(filter_->index(r, 0)).row()).key() == name) sel = filter_->index(r, 0);
            if (!sel.isValid()) continue;
            list_->setCurrentIndex(sel);
            gamesView()->scrollTo(sel, QAbstractItemView::PositionAtCenter);
            break;
        }
        if (!list_->currentIndex().isValid() && filter_->rowCount()) list_->setCurrentIndex(filter_->index(0, 0));
        gamesView()->setFocus(); // FocusGamesList: the selection bar starts in its active colors
    }
    if (filter_->machineTypes().machinesPanel) showMachinesPanel(); // its machines from the new list
    fillCpuList();
    showCpuFilter(filter_->miscFilters().mainCpu);
    if (!sevenZipAsked_) { // a slow .7z picture archive: offered once a session, when the window is up
        sevenZipAsked_ = true;
        QTimer::singleShot(400, this, [this] { offerSevenZipConversion(true); });
    }
    checkNewCatver();
    updateStatus();
    DiagnosticLog::write("games", QString("LoadGames completed; system=%1; items=%2 (software list games %3); shown=%4; file=%5")
                                      .arg(Frontend::section(emulator_)).arg(db_.games().size()).arg(db_.softwareCount())
                                      .arg(filter_->rowCount()).arg(QDir::toNativeSeparators(fe_.databaseFile(emulator_))));
}

// Something thrown while the games list or the documents were read: told once the window is up
// (the splash screen is in front until then), and the program carries on without them.
void MainWindow::reportLoadFailure(const QString& what, const std::exception& e) {
    const bool memory = dynamic_cast<const std::bad_alloc*>(&e) != nullptr;
    const QString why = memory ? tr("There wasn't enough memory.") : QString::fromLocal8Bit(e.what());
    QTimer::singleShot(0, this, [this, what, why] { QMessageBox::warning(this, QStringLiteral(EL_PRODUCT_NAME), what + '\n' + why); });
}

void MainWindow::updateStatus() {
    // StatusBar_GamesTotal: "14,838 Games", the number in the user's own digit grouping; the game
    // follows it after a wider gap, by its title then its MAME name: "Ms. Pac-Man  ·  mspacman [puckman]".
    const int rows = filter_->rowCount();
    ui_->StatusBar_GamesTotal->setText(trp("%1 Games", "%1 Game", rows).arg(QLocale().toString(rows)));
    updateEmptyListMessage(); // (why there are none, when there are none)
    const QPoint at = vcl::logical(ui_->StatusBar_GamesTotal).topLeft(); // (as designed: adjustSize keeps the left edge)
    ui_->StatusBar_GamesTotal->adjustSize();
    QRect t(at, ui_->StatusBar_GamesTotal->size());
    vcl::place(ui_->StatusBar_GamesTotal, QRect(t.x(), t.y(), t.width(), t.height()));
    QRect n = ui_->StatusBar_GamesGameName->geometry();
    vcl::place(ui_->StatusBar_GamesGameName, QRect(t.right() + 24, n.y(), std::max(100, ui_->StatusBarPanel->width() - t.right() - 28), n.height()));
    const MameGame* g = currentGame();
    if (!g) {
        ui_->StatusBar_GamesGameName->setText(db_.games().isEmpty()
                                                  ? tr("No games list yet")
                                                  : QString());
        return;
    }
    const QString title = model_->title(*g);
    const QString name = gameNameLine(g);
    ui_->StatusBar_GamesGameName->setText(ownDirection(title.isEmpty() ? name : title + (QStringLiteral("  ") + QChar(0x00B7) + QStringLiteral("  ")) + name));
}

QString MainWindow::gameNameLine(const MameGame* g) const {
    if (!g) return {};
    QString s = g->name;
    if (!g->cloneOf.isEmpty()) s += " [" + g->cloneOf + "]";
    if (!g->bios.isEmpty()) s += " [" + g->bios + "]";
    if (g->merged) s += " [merged]";
    if (g->isSoftware()) s += " [software " + g->softwareList + "]";
    return s;
}

// ------------------------------------------------------------ persistence

// Window, splitter and filters use EmuLoader's own keys, so both programs share them.
void MainWindow::restoreState() {
    WinIni& ini = fe_.ini();
    int w = ini.readInteger(kSection, "Width", width()), h = ini.readInteger(kSection, "Height", height());
    resize(w, h);
    filter_->setHaveMiss(ini.readInteger("ListFilter", "HaveMiss", GamesFilter::ListAll));
    filter_->setParentClone(ini.readInteger("ListFilter", "ParentClone", GamesFilter::Both));
    filter_->setDriver(ini.readInteger("ListFilter", "DriverStatus", GamesFilter::AllStatus));
    filter_->setDriverCategory(std::clamp(ini.readInteger("ListFilter", "DriverStatusCategory", 0), 0, 4));
    // [ListFilter] ArcadeGames is the original's selected filter; "favorites" = the favorites list.
    { // the favorites list takes the place of the games filter, which is kept in ArcadeGames_LastFilter
        QString sel = ini.readString("ListFilter", "ArcadeGames", "allgames");
        bool fav = sel.compare("favorites", Qt::CaseInsensitive) == 0;
        filter_->setFavoritesOnly(fav);
        filter_->setArcadeFilter(fav ? ini.readString("ListFilter", "ArcadeGames_LastFilter", "allgames") : sel);
    }
    loadGameFilters();
    if (QAction* a = menus_.action("PopupEnableFavorites")) a->setChecked(filter_->favoritesOnly());
    filter_->setMachineTypes(MachineFilterDialog::load(fe_.gamesFiltersFile()));
    filter_->setConsoleComputer(PreferencesDialog::consoleComputerSupport(fe_));
    setSearchField(ini.readInteger("ListFilter", "SearchBarFilterIndex", GamesFilter::SearchTitle));
    if (QAction* a = menus_.action("FilterTextBarIncludeToolBarFilters")) {
        a->setCheckable(true);
        a->setChecked(ini.readBool("ListFilter", "SearchBarFilterIncludeFilters", true));
    }
    loadFavorites();
    loadSpecial();
    int imgW = ini.readInteger("Configuration", "MainSplitterPos", -1); // = PanelScreenshotsArea.Width
    if (imgW > 50) vcl::place(ui_->PanelScreenshotsArea, QRect(vcl::logical(ui_->PanelScreenshotsArea).topLeft(), QSize(imgW, ui_->PanelScreenshotsArea->height())));
    vcl::relayout(this);
    updateFilterIcons();
    loadLayoutSettings();
    setImageLayout(ini.readInteger("Images", "LayoutIndex", 0), false);
}

void MainWindow::saveState() {
    WinIni& ini = fe_.ini();
    ini.writeInteger("Images", "Stretch", imageScale_.stretch ? 1 : 0);
    ini.writeInteger("Images", "StretchLargerImages", imageScale_.largerOnly ? 1 : 0);
    ini.writeInteger("Images", "DisableAspectRatio", imageScale_.ignoreAspect ? 1 : 0);
    ini.writeInteger("Images", "DisplayParent", showParentPicture_ ? 1 : 0);
    ini.writeInteger("Images", "ShowImages", showImages_ ? 1 : 0);
    ini.writeInteger("Images", "DisplayGameSnapWhenNoArtwork", snapWhenNoArtwork_ ? 1 : 0);
    ini.writeInteger("ToolBar", "ImagesBar_Visible", ui_->PanelToolBarImages->isVisible() ? 1 : 0);
    ini.writeInteger("Images", "LayoutIndex", layouts_->layout());
    saveDocsSettings();
    {
        WinIni lay;
        lay.load(fe_.iniFilesFolder() + "screenshot_layouts.ini");
        lay.writeInteger("Single", "image1_category", imageCategory_);
        lay.writeInteger("Single", "image1_video", imageVideo_ ? 1 : 0);
        layouts_->writeSizes(lay);
        lay.save(fe_.iniFilesFolder() + "screenshot_layouts.ini");
        WinIni cat;
        cat.load(fe_.iniFilesFolder() + "image_category.ini");
        if (oneBackground_ || cat.sectionExists("SingleBackground")) {
            cat.writeInteger("SingleBackground", "Enabled", oneBackground_ ? 1 : 0);
            cat.writeInteger("SingleBackground", "Color", oneBackgroundColor_);
            cat.save(fe_.iniFilesFolder() + "image_category.ini");
        }
    }
    if (!isMaximized()) {
        ini.writeInteger(kSection, "Width", width());
        ini.writeInteger(kSection, "Height", height());
    }
    ini.writeString("Configuration", "WindowState", isMaximized() ? "Maximized" : "Normal");
    ini.writeInteger("Configuration", "MainSplitterPos", ui_->PanelScreenshotsArea->width());
    ini.writeInteger("ListFilter", "HaveMiss", filter_->haveMiss());
    ini.writeInteger("ListFilter", "ParentClone", filter_->parentClone());
    ini.writeInteger("ListFilter", "DriverStatus", filter_->driver());
    ini.writeInteger("ListFilter", "DriverStatusCategory", filter_->driverCategory());
    // ToggleFavoriteLastFilter: the games filter in use under the favorites goes to ArcadeGames_LastFilter
    if (filter_->favoritesOnly()) {
        ini.writeString("ListFilter", "ArcadeGames", "favorites");
        ini.writeString("ListFilter", "ArcadeGames_LastFilter", filter_->arcadeFilter());
    } else {
        ini.writeString("ListFilter", "ArcadeGames", filter_->arcadeFilter());
        ini.writeString("ListFilter", "ArcadeGames_LastFilter", "");
    }
    ini.writeInteger("ListFilter", "SearchBarFilterIndex", searchField_);
    if (QAction* a = menus_.action("FilterTextBarIncludeToolBarFilters"))
        ini.writeInteger("ListFilter", "SearchBarFilterIncludeFilters", a->isChecked() ? 1 : 0);
    if (const MameGame* g = currentGame()) ini.writeString("Selected", "LastSelected", g->key());
    saveColumns();
    fe_.saveIni();
}

// ini_files\columns_profile.ini: [Width] [Visible] [Position] by column name, [Sort] ColumnIndex/Direction
// (TFormMain.LoadColumnsProfile / SaveColumnsProfile).
QString MainWindow::columnsFile() const { return fe_.iniFilesFolder() + "columns_profile.ini"; }

void MainWindow::applyColumns() {
    QHeaderView* h = list_->header();
    WinIni ini;
    bool have = ini.load(columnsFile());
    for (int c = 0; c < GamesModel::ColumnCount; ++c) {
        h->resizeSection(c, have ? ini.readInteger("Width", GamesModel::columnKey(c), GamesModel::fileDefaultWidth(c))
                                  : GamesModel::defaultWidth(c));
        if (c > 0) h->setSectionHidden(c, have ? !ini.readBool("Visible", GamesModel::columnKey(c), true) : false);
    }
    if (have) {
        QVector<int> byPos(GamesModel::ColumnCount, -1);
        bool ok = true;
        for (int c = 1; c < GamesModel::ColumnCount; ++c) {
            int p = ini.readInteger("Position", GamesModel::columnKey(c), c);
            if (p < 1 || p >= GamesModel::ColumnCount || byPos[p] != -1) { ok = false; break; }
            byPos[p] = c;
        }
        if (ok)
            for (int p = 1; p < GamesModel::ColumnCount; ++p)
                if (byPos[p] >= 0) h->moveSection(h->visualIndex(byPos[p]), p);
        int sc = ini.readInteger("Sort", "ColumnIndex", 0);
        list_->sortByColumn(sc >= 0 && sc < GamesModel::ColumnCount ? sc : 0,
                            ini.readInteger("Sort", "Direction", 0) == 1 ? Qt::DescendingOrder : Qt::AscendingOrder);
    }
}

void MainWindow::saveColumns() {
    // Same as TFormMain.UpdateColumnProfile: only what differs from the defaults is written.
    QHeaderView* h = list_->header();
    WinIni ini;
    ini.load(columnsFile()); // keep anything else in the file
    // A hidden column reports width 0 and can't be resized, so its width stays as it was.
    int widths[GamesModel::ColumnCount];
    for (int c = 0; c < GamesModel::ColumnCount; ++c)
        widths[c] = h->isSectionHidden(c) ? ini.readInteger("Width", GamesModel::columnKey(c), GamesModel::fileDefaultWidth(c))
                                          : h->sectionSize(c);
    for (const char* s : {"Position", "Width", "Visible", "Sort"}) ini.eraseSection(s);
    for (int c = 0; c < GamesModel::ColumnCount; ++c) {
        const char* key = GamesModel::columnKey(c);
        if (c > 0 && h->visualIndex(c) != c) ini.writeInteger("Position", key, h->visualIndex(c));
        // (a column whose default changed is always written, so a file read later means it)
        if (widths[c] != GamesModel::fileDefaultWidth(c) || GamesModel::defaultWidth(c) != GamesModel::fileDefaultWidth(c))
            ini.writeInteger("Width", key, widths[c]);
        if (h->isSectionHidden(c)) ini.writeInteger("Visible", key, 0);
    }
    int sc = h->sortIndicatorSection();
    bool desc = h->sortIndicatorOrder() == Qt::DescendingOrder;
    if (sc < 0 || sc >= GamesModel::ColumnCount) sc = 0;
    if (sc != 0 || desc) {
        ini.writeInteger("Sort", "ColumnIndex", sc);
        ini.writeInteger("Sort", "Direction", desc ? 1 : 0);
    }
    QDir().mkpath(fe_.iniFilesFolder());
    ini.save(columnsFile());
}

void MainWindow::showEvent(QShowEvent* e) {
    QWidget::showEvent(e);
    if (list_) gamesView()->setFocus();
    if (!layoutSetAfterShow_) {
        // The layout's default sizes come from the panel's size, final only once the window is shown.
        layoutSetAfterShow_ = true;
        QTimer::singleShot(0, this, [this] { setImageLayout(layouts_->layout(), false); });
    }
}

void MainWindow::changeEvent(QEvent* e) {
    QWidget::changeEvent(e);
    // The selection bar has active / inactive colors: redraw it when the window is (de)activated.
    if (e->type() == QEvent::ActivationChange && list_) list_->viewport()->update();
    // Back from another program (MAME may have taken snapshots, files may have been moved in
    // Explorer): the picture count is counted again.
    if (e->type() == QEvent::ActivationChange && isActiveWindow()) forgetImageCount();
    // Restored or maximized: the whole window afresh, once the new size has been applied.
    if (e->type() == QEvent::WindowStateChange && list_ && !(windowState() & Qt::WindowMinimized))
        QTimer::singleShot(0, this, [this] { fullRepaint(); });
}

void MainWindow::fullRepaint() {
    if (!isVisible() || isMinimized()) return;
#ifdef Q_OS_WIN
    RedrawWindow(reinterpret_cast<HWND>(winId()), nullptr, nullptr,
                 RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN | RDW_UPDATENOW);
#endif
    update(); // Qt's own drawing of every part of the window, the list included
    if (list_) list_->viewport()->update();
}

void MainWindow::closeEvent(QCloseEvent* e) {
    DiagnosticLog::write("lifecycle", "Main window close requested; saving settings");
    // A game still running (EmuLoader closed from the taskbar while it plays): closing now would end
    // it with the window, before MAME saves its NVRAM, high scores and settings. The window goes, and
    // EmuLoader closes once the game ends and its play is counted (MainWindowRun.cpp).
    if (runningGame_ && runningGame_->state() != QProcess::NotRunning) {
        DiagnosticLog::write("lifecycle", "Closed while a game runs: EmuLoader closes when it ends");
        saveState();
        closeAfterGame_ = true;
        hide();
        e->ignore();
        return;
    }
    stopVideo();
    playDummyVideo(true); // stops the video that's playing
    saveState();
    e->accept();
}

} // namespace eld
