// The main window's menus (TFormMain's), and Find a Setting.
#include "MainWindow.h"
#include "ColorFade.h"
#include "ToolBarIcons.h"
#include "GamesListDelegate.h"
#include "GamesIconView.h"

#include "AboutDialog.h"
#include "DiagnosticLog.h"
#include "ElWidgets.h"
#include "LanguageCheckDialog.h"
#include "MameSettingsDialog.h"
#include "PreferencesDialog.h"
#include "TextFile.h"
#include "VclRuntime.h"
#include "ui_FormMain.h"
#include "Favorites.h"
#include "ImageFinder.h"
#include "ImageView.h"
#include "MiscFiltersDialog.h"
#include "SettingsSearch.h"
#include "GameDetailsDialog.h"
#include "SettingsDialog.h"
#include "RomsFoldersDialog.h"
#include "FileVersionsDialog.h"
#include "ExportGamesDialog.h"
#include "ScanSamplesDialog.h"
#include "ColumnsEditorDialog.h"
#include "NightMode.h"
#include "NightModeDialog.h"
#include "SplashScreen.h"

#include <QMenu>
#include <QCryptographicHash>
#include <QElapsedTimer>
#include <QApplication>
#include <QDir>
#include <QHeaderView>
#include <QMessageBox>
#include <QFileInfo>
#include <QUrl>
#include <QDesktopServices>
#include <QScreen>
#include <QDialog>
#include <QRandomGenerator>
#include <QCursor>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace eld {

// ------------------------------------------------------------------ menus

void MainWindow::setupMenus() {
    menus_.load(":/forms/FormMain.menus.json", this);
    setupIconView(); // the view modes and the thumbnails' menus
    // Have/Miss and Parent/Clone filters: item order = filter value.
    const char* haveMissMenus[] = {"PopupShowHaveMiss", "PopupShowHave", "PopupShowMiss", "PopupShowMissROMs",
                        "PopupShowHaveAndMissROMs", "PopupShowMissAndMissROMs"};
    for (int i = 0; i < 6; ++i)
        menus_.on(haveMissMenus[i], [this, i] { rememberSelection(); filter_->clearSearch(); filter_->setHaveMiss(i); updateFilterIcons(); afterFilterChange(); });
    const char* parentCloneMenus[] = {"PopupShowParentClone", "PopupShowParent", "PopupShowClone"};
    for (int i = 0; i < 3; ++i)
        menus_.on(parentCloneMenus[i], [this, i] { rememberSelection(); filter_->clearSearch(); filter_->setParentClone(i); updateFilterIcons(); afterFilterChange(); });
    menus_.on("PopupEnableFavorites", [this] {
        rememberSelection();
        filter_->clearSearch();
        filter_->setFavoritesOnly(!filter_->favoritesOnly());
        if (QAction* a = menus_.action("PopupEnableFavorites")) a->setChecked(filter_->favoritesOnly());
        updateFilterIcons();
        afterFilterChange();
    });
    menus_.on("PopupFavoritesManager", [this] { openFavoritesManager(); });
    menus_.on("PopupSetCategory", [this] { openSetCategory(); });
    menus_.on("MenuCategoryManager", [this] { openCategoryManager(); });
    // Games list menu > Delete Selected Games Files, Copy/Move > ... (PopupDeleteSelectedGamesClick, tag 0/1/2)
    menus_.on("PopupDeleteSelectedGames", [this] { openGameFiles(FileAction::Delete); });
    menus_.on("PopupPlayGameExtraParametersMAME", [this] { runGameExtra(); });
    menus_.on("PopupEditGameCustomParameters", [this] { customParameters(ParamsGame, false); });
    menus_.on("PopupDeleteGameCustomParameters", [this] { customParameters(ParamsGame, true); });
    menus_.on("PopupEditParentGameCustomParameters", [this] { customParameters(ParamsParent, false); });
    menus_.on("PopupDeleteParentGameCustomParameters", [this] { customParameters(ParamsParent, true); });
    menus_.on("PopupEditSoftwareListCustomParameters", [this] { customParameters(ParamsSoftwareList, false); });
    menus_.on("PopupDeleteSoftwareListCustomParameters", [this] { customParameters(ParamsSoftwareList, true); });
    menus_.on("PopupEditMAMEMachineCustomParameters", [this] { customParameters(ParamsMachine, false); });
    menus_.on("PopupDeleteMAMEMachineCustomParameters", [this] { customParameters(ParamsMachine, true); });
    // MAME software list games
    menus_.on("PopupMachineToRunGame", [this] {
        if (const MameGame* g = currentGame(); g && g->isSoftware()) selectMachine(*g, true);
    });
    menus_.on("MenuCreateMAMESoftwareListGames", [this] { createSoftwareListGames(); });
    menus_.on("MenuCreateHBMAMESoftwareListGames", [this] { createSoftwareListGames(); });
    menus_.on("PopupCopySelectedGames", [this] { openGameFiles(FileAction::Copy); });
    menus_.on("PopupMoveSelectedGames", [this] { openGameFiles(FileAction::Move); });
    menus_.on("MenuExit", [this] { close(); });
    menus_.on("MenuPreferences", [this] { openSettings(); });
    if (QAction* a = menus_.action("MenuPreferences")) a->setMenuRole(QAction::PreferencesRole); // macOS: the app menu, Cmd+,
    for (int i = 0; i < GamesFilter::SearchFieldCount; ++i) menus_.on(kSearchItems[i], [this, i] { setSearchField(i); });
    menus_.on("FilterTextBarIncludeToolBarFilters", [] {}); // a check box, read when searching
    {
        const char* items[5] = {"PopupIconSizeMegaLarge", "PopupIconSizeExtraLarge", "PopupIconSizeLarge",
                                "PopupIconSizeStandard", "PopupIconSizeSmall"};
        for (int i = 0; i < 5; ++i) menus_.on(items[i], [this, i] { setGameIconSize(i, true); });
    }
    menus_.on("MenuFontSettings", [this] { openFontSettings(); });
    menus_.on("PopupFontSettings", [this] { openFontSettings(); });
    // Either can change the image folders (MAME's folder, snapshot_directory).
    // Games list menu > Game Details (PopupGameDetailsClick)
    menus_.on("PopupGameDetails", [this] {
        const MameGame* g = currentGame();
        if (!g) return;
        GameDetailsDialog::Input in;
        in.game = *g;
        in.nameLine = gameNameLine(currentGame());
        in.gameIcon = model_->icon(*g);
        in.players = model_->playersText(*g);
        in.emuIcon = fe_.mainIcon(emulator_ == SystemId::HBMAME ? "emu_hbmame.ico" : "emu_mame.ico");
        // FillGameDetails: "Nx  01:02:03"
        in.game.driver = g->driverText(model_->options().driverPath);
        in.lastPlayed = PlayedGames::dateText(g->lastPlayed, model_->options().hideSecondsPlayed);
        if (g->played > 0 || g->playtime > 0)
            in.playtime = QString("%1x  ").arg(g->played) +
                          PlayedGames::playtimeText(g->playtime, model_->options().hideSecondsPlaytime);
        GameDetailsDialog dlg(fe_, emulator_, in, this);
        dlg.exec();
    });
    // Games list menu > Reset Selected Games Info (PopupResetSelectedGamesInfo_AllClick: the tag)
    menus_.on("PopupResetSelectedGamesInfo_Playtime", [this] { resetPlayInfo(PlayReset::Playtime); });
    menus_.on("PopupResetSelectedGamesInfo_LastPlayed", [this] { resetPlayInfo(PlayReset::LastPlayed); });
    menus_.on("PopupResetSelectedGamesInfo_TimesPlayed", [this] { resetPlayInfo(PlayReset::TimesPlayed); });
    menus_.on("PopupResetSelectedGamesInfo_All", [this] { resetPlayInfo(PlayReset::All); });
    // Tool Bar Buttons > Customize, or a right-click on the tool bar (ToolBarButtonsMouseDown)
    menus_.on("MenuCustomizeToolBar", [this] { openSettings("Tool Bar"); });
    ui_->ToolBarButtons->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui_->ToolBarButtons, &QWidget::customContextMenuRequested, this, [this] { openSettings("Tool Bar"); });
    menus_.on("MenuArcadeEmulatorSetup", [this] { openSettings("Emulators"); });
    menus_.on("MenuArcadeEmulatorDefaultSettings", [this] { openEmulatorSettings(); refreshImageFolders(); });
    menus_.on("MenuCreateArcadeGamesList", [this] { createGamesList(); });
    menus_.on("MenuEmulatorReloadROMsFolders", [this] { rescanRoms(); });
    // Help: web links. The URL is the item's hint in the original; sites that have moved get their
    // current address here, and sites that are gone (checked December 2026) are left out.
    static const std::pair<const char*, const char*> links[] = {
        {"MenuVisitEmuLoaderHomepage", nullptr}, {"MenuVisitEmuLoaderForum", nullptr},
        {"MenuVisitMAMEHomepage", "https://www.mamedev.org/"},
        {"MenuVisitHBMAMEHomepage", nullptr},
        {"MenuVisitClrMAMEProHomepage", nullptr},
        {"MenuVisitXArcadeHomepage", nullptr},
        {"MenuVisitMashMameInfo", "https://mashinfo.github.io/mameinfo/"},
        {"MenuHelpMAMEDocsWiki", "https://wiki.mamedev.org/"},
        {"HelpMAMEDocumentation", "https://docs.mamedev.org/"},
    };
    for (const auto& [name, url] : links)
        if (QAction* a = menus_.action(name)) {
            QString u = url ? QString(url) : a->property("hint").toString();
            a->setToolTip(u);
            menus_.on(name, [u] { QDesktopServices::openUrl(QUrl(u)); });
        }
    // Left out: Supermodel and DICE (this version runs MAME and HBMAME), and sites that are gone (Mr.
    // Do's Arcade: progetto-SNAPS, below, has the artwork now; EasyEmu, ZiNc's emuhype.com, Daphne, Progetto EMMA and its Catlist, MAWS,
    // Hanaho's Hot Rod and SlikStik shops), Catlist (not updated since 2007), and the ones that
    // couldn't be confirmed (Treyonics' Devastator II, MAMu_ icons, Demul, Model 2).
    for (const char* n : {"MenuVisitZiNcHomepage", "MenuVisitDaphneHomepage", "MenuVisitDemulHomepage",
                          "MenuVisitSEGAModel2Homepage", "MenuVisitProgettoEMMAHomepage", "MenuVisitCatlistEMMA",
                          "MenuVisitMAWSHomepage", "MenuVisitHotRodHomepage", "MenuVisitSlikStikHomepage",
                          "MenuVisitDevastator2Homepage", "MenuVisitMAMu_Homepage", "MenuVisitCatlistHomepage",
                          "MenuVisitSupermodelHomepage", "MenuVisitDICEHomepage", "MenuVisitMrDoArcadeHomepage",
                          "MenuVisitEasyEmu"})
        if (QAction* a = menus_.action(n)) a->setVisible(false);
    // AntoPISA's progetto-SNAPS: the files to go with MAME (in Mr. Do's place)
    if (QAction* before = menus_.action("MenuVisitMrDoArcadeHomepage"))
        if (auto* m = qobject_cast<QMenu*>(before->parent())) {
            auto* sub = new QMenu("progetto-SNAPS", m);
            sub->setObjectName("MenuVisitProgettoSnaps");
            sub->setToolTipsVisible(true);
            const std::pair<QString, const char*> pages[] = {
                {tr("Artwork"), "https://www.progettosnaps.net/artworks/"},
                {tr("Audio Samples"), "https://www.progettosnaps.net/samples/"},
                {tr("Catver.ini and Genre.ini"), "https://www.progettosnaps.net/catver/"},
                {tr("Snapshots, Titles and More"), "https://www.progettosnaps.net/index.php"}};
            for (const auto& [text, url] : pages) {
                const QString u = QString::fromLatin1(url);
                sub->addAction(text, this, [u] { QDesktopServices::openUrl(QUrl(u)); })->setToolTip(u);
            }
            m->insertMenu(before, sub);
            // Extras and Arcade Controllers have one site left each: with the others instead
            QAction* extras = menus_.action("Extras1");
            for (const char* n : {"MenuVisitMashMameInfo", "MenuVisitXArcadeHomepage"})
                if (QAction* a = menus_.action(n)) {
                    if (auto* from = qobject_cast<QMenu*>(a->parent())) {
                        from->removeAction(a);
                        from->menuAction()->setVisible(false);
                    }
                    m->insertAction(extras, a);
                }
        }
    auto openDoc = [this](const QString& file) {
        // the program's own copy first: the data folder's was made at the first start, and an update
        // doesn't change it
        QString path = QDir(programFolder()).filePath("data_template/docs/" + file);
        if (!QFileInfo::exists(path)) path = QDir(fe_.dataDir()).filePath("docs/" + file);
        if (QFileInfo::exists(path)) QDesktopServices::openUrl(QUrl::fromLocalFile(path));
        else QMessageBox::information(this, tr("Help"), tr("File not found:\n%1").arg(QDir::toNativeSeparators(path)));
    };
    menus_.on("MenuHelpViewQuickSetupGuide", [openDoc] { openDoc("el-quick-setup-guide.txt"); });
    menus_.on("MenuHelpViewReadme", [openDoc] { openDoc("el-readme.txt"); });
    menus_.on("MenuHelpViewFAQ", [openDoc] { openDoc("el-faq.txt"); });
    if (QAction* before = menus_.action("MenuHelpViewQuickSetupGuide")) {
        auto* guide = new QAction(tr("EmuLoader ReLoaded User Guide"), before->parent());
        guide->setToolTip(tr("Features, operation and differences from the original EmuLoader"));
        guide->setShortcut(QKeySequence::HelpContents);
        guide->setShortcutContext(Qt::ApplicationShortcut);
        addAction(guide); // F1 works anywhere in the window
        connect(guide, &QAction::triggered, this, [this] { openGuide(); });
        if (auto* m = qobject_cast<QMenu*>(before->parent())) m->insertAction(before, guide);
    }
    // for translators: which texts of a language file are too long (LanguageCheckDialog)
    if (QAction* about = menus_.action("MenuAbout")) {
        auto* check = new QAction(tr("Check a Language File..."), about->parent());
        check->setObjectName("MenuCheckLanguageFile");
        connect(check, &QAction::triggered, this, [this] {
            LanguageCheckDialog d(LanguageFile::available(langFolders()), fe_.ini().readString("EmuLoaderRL", "Language"),
                                  QDir(fe_.userDir()).filePath("language-check"), this);
            d.exec();
        });
        if (auto* m = qobject_cast<QMenu*>(about->parent())) {
            m->insertAction(about, check);
            m->insertSeparator(about);
        }
    }
    setupAppMenu();     // Help > Show in the Applications Menu (the AppImage)
    setupUpdateCheck(); // Help > Check for Updates, and the weekly check
    menus_.on("MenuAbout", [this] {
        AboutDialog::Input in;
        in.icon = QDir(fe_.dataDir()).filePath("EmuLoader.ico");
        auto emulator = [this](SystemId id) {
            if (fe_.emulatorFile(id).isEmpty()) return QString();
            const QString v = fe_.emulatorVersion(id);
            return v.isEmpty() ? Frontend::section(id) : v;
        };
        in.mame = emulator(SystemId::MAME);
        in.hbmame = emulator(SystemId::HBMAME);
        in.dataFolder = fe_.dataDir();
        in.settingsFolder = fe_.userDir();
        in.licensesFolder = QDir(programFolder()).filePath("licenses");
        in.openGuide = [this] { openGuide(); };
        in.checkForUpdates = [this] { checkForUpdates(true); };
        AboutDialog dlg(in, this);
        dlg.exec();
    });

    // Games list popup
    menus_.on("PopupPlayGameStandard", [this] { runGame(); });
    menus_.on("PopupSelectaRandomGame", [this] {
        int n = filter_->rowCount();
        if (n == 0) return;
        QModelIndex i = filter_->index(QRandomGenerator::global()->bounded(n), 0);
        list_->setCurrentIndex(i);
        gamesView()->scrollTo(i, QAbstractItemView::PositionAtCenter);
    });
    menus_.on("PopupAddToFavorites", [this] { changeFavorite(true); });
    menus_.on("PopupDeleteFromFavorites", [this] { changeFavorite(false); });
    // Select Game at Startup: the game selected when EmuLoader starts, instead of the last one
    menus_.on("PopupStartupGameSelectionUseCurrentSelection", [this] {
        const MameGame* g = currentGame();
        if (!g) return;
        WinIni& ini = fe_.ini();
        ini.writeInteger(kStartupSection, "SystemID", int(emulator_));
        ini.writeInteger(kStartupSection, "ROMIdentification", -1); // the original's icon index: not used
        ini.writeInteger(kStartupSection, "MediaType", -1);
        ini.writeInteger(kStartupSection, "MachineType", g->isSoftware() ? 1 : 0); // 0 = MAME, 1 = a console/computer game
        ini.writeString(kStartupSection, "GameTitle", g->title);
        ini.writeString(kStartupSection, "GameName", g->name);
        ini.writeString(kStartupSection, "SoftwareName", g->softwareList);
        ini.writeString(kStartupSection, "GameNameDetails", Frontend::section(emulator_) + ": " + g->key());
    });
    menus_.on("PopupStartupGameSelectionClear", [this] { fe_.ini().eraseSection(kStartupSection); });
    menus_.on("PopupStartupGameSelectionGameSelected", [this] {
        if (fe_.ini().readInteger(kStartupSection, "SystemID", -1) == int(emulator_))
            selectGameByName(startupGame());
    });
    if (QMenu* m = menus_.menu("PopupMenuGamesList"))
        if (auto* sub = m->findChild<QMenu*>("PopupSelectGameStartup"))
            connect(sub, &QMenu::aboutToShow, this, [this] {
                WinIni& ini = fe_.ini();
                const bool set = ini.readInteger(kStartupSection, "SystemID", -1) != -1;
                if (QAction* a = menus_.action("PopupStartupGameSelectionGameSelected")) {
                    a->setText(set ? ini.readString(kStartupSection, "GameTitle").replace('&', "&&") : tr("(none)"));
                    a->setToolTip(set ? ini.readString(kStartupSection, "GameNameDetails") : tr("Use last selected game"));
                    a->setEnabled(set);
                }
                if (QAction* a = menus_.action("PopupStartupGameSelectionUseCurrentSelection")) {
                    const MameGame* g = currentGame();
                    a->setText(tr("Use Current: %1").arg(g ? QString(g->title).replace('&', "&&") : QString()));
                    a->setToolTip(g ? Frontend::section(emulator_) + ": " + g->key() : QString());
                    a->setEnabled(g);
                }
                if (QAction* a = menus_.action("PopupStartupGameSelectionClear")) a->setEnabled(set);
            });
    // Games List > Alternate Title Format [Game, The] and Game Title Extra Info: how titles are shown
    if (QAction* a = menus_.action("NewTitleFormat")) a->setChecked(fe_.ini().readBool("Preferences", "NewTitleFormat", false));
    menus_.on("NewTitleFormat", [this] {
        QAction* a = menus_.action("NewTitleFormat");
        fe_.ini().writeInteger("Preferences", "NewTitleFormat", a && a->isChecked() ? 1 : 0);
        applyPreferences();
        afterFilterChange();
    });
    {
        const char* extra[] = {"MenuGameTitleExtraInfo_FullTitle", "MenuGameTitleExtraInfo_RemoveFromParentSets",
                               "MenuGameTitleExtraInfo_RemoveFromCloneSets", "MenuGameTitleExtraInfo_RemoveFromAllSets"};
        const int now = std::clamp(fe_.ini().readInteger("Preferences", "TitleRemoveExtraText", 0), 0, 3);
        for (int i = 0; i < 4; ++i) {
            if (QAction* a = menus_.action(extra[i])) a->setChecked(i == now);
            menus_.on(extra[i], [this, i] {
                if (fe_.ini().readInteger("Preferences", "TitleRemoveExtraText", 0) == i) return;
                fe_.ini().writeInteger("Preferences", "TitleRemoveExtraText", i);
                applyPreferences();
                afterFilterChange();
            });
        }
    }
    // Games List > Incremental Search: by title (0) or by set name (1)
    {
        const int now = fe_.ini().readInteger("Preferences", "IncrementalSearch", 0);
        const char* items[] = {"MenuIncrementalSearchGameTitle", "MenuIncrementalSearchGameName"};
        for (int i = 0; i < 2; ++i) {
            if (QAction* a = menus_.action(items[i])) a->setChecked(i == now);
            menus_.on(items[i], [this, i] { fe_.ini().writeInteger("Preferences", "IncrementalSearch", i); });
        }
    }
    // Games List > Tool Bar Buttons > Show Tool Bar (Ctrl+T) and Bound to Games Panel; Show Games
    // Status Bar. Without the tool bar, the games list's menu has Main Menu and Show Tool Bar.
    {
        WinIni& ini = fe_.ini();
        auto setChecked = [this](const char* n, bool on) { if (QAction* a = menus_.action(n)) a->setChecked(on); };
        setChecked("MenuEnableToolBar", ini.readBool("ToolBar", "GamesFilters_Visible", true));
        setChecked("MenuBoundToGamesPanel", ini.readBool("ToolBar", "GamesFilters_BoundToGamesPanel", false));
        setChecked("MenuShowGamesStatusBar", ini.readBool("Preferences", "ShowGamesStatusBar", true));
        if (QAction* a = menus_.action("MenuBoundToGamesPanel")) a->setCheckable(true);
        menus_.on("MenuEnableToolBar", [this] { applyToolBarPlacement(); });
        menus_.on("PopupShowToolBar", [this] {
            if (QAction* a = menus_.action("MenuEnableToolBar")) a->setChecked(true);
            applyToolBarPlacement();
        });
        menus_.on("PopupMainMenu", [this] {
            if (QMenu* m = menus_.menu("MainMenuOptions")) m->exec(list_->mapToGlobal(QPoint(2, 2)));
        });
        menus_.on("MenuBoundToGamesPanel", [this] { applyToolBarPlacement(); });
        menus_.on("MenuShowGamesStatusBar", [this] {
            QAction* a = menus_.action("MenuShowGamesStatusBar");
            ui_->StatusBarPanel->setVisible(!a || a->isChecked());
            fe_.ini().writeInteger("Preferences", "ShowGamesStatusBar", !a || a->isChecked() ? 1 : 0);
            vcl::relayout(ui_->StatusBarPanel->parentWidget());
            updateStatus();
        });
        ui_->StatusBarPanel->setVisible(ini.readBool("Preferences", "ShowGamesStatusBar", true));
    }
    // Restore Default Screen Size/Position, Restore Default Screenshots Panel Size, and the columns'
    // Reset to Default Size/Position (all columns shown, at their default widths, in their order)
    menus_.on("MenuRestoreMainScreenDefaultScreenSizePosition", [this] {
        if (windowState() & (Qt::WindowMaximized | Qt::WindowFullScreen | Qt::WindowMinimized)) return;
        resize(1130, 570);
        setScreenshotsWidth(415);
        if (QScreen* s = screen()) move(s->availableGeometry().center() - rect().center());
    });
    menus_.on("MenuRestoreDefaultScreenshotsPanelSize", [this] { setScreenshotsWidth(370); });
    // Customize Columns (PopupCustomizeColumnsClick), and the header's font
    for (const char* n : {"MenuCustomizeColumns", "PopupCustomizeColumns"})
        menus_.on(n, [this] {
            ColumnsEditorDialog::Input in;
            in.header = list_->header();
            in.customizeFont = [this] { customizeHeaderFont(false); };
            in.defaultFont = [this] { customizeHeaderFont(true); };
            ColumnsEditorDialog dlg(in, this);
            if (dlg.exec() == QDialog::Accepted) saveColumns();
        });
    for (const char* n : {"MenuCustomizeColumnsHeaderFont", "PopupCustomizeColumnsHeaderFont"})
        menus_.on(n, [this] { customizeHeaderFont(false); });
    for (const char* n : {"MenuDefaultColumnsHeaderFont", "PopupDefaultHeaderFont"})
        menus_.on(n, [this] { customizeHeaderFont(true); });
    for (const char* n : {"MenuResetColumnstoDefaultSizePosition", "PopupResetColumnsToDefault"})
        menus_.on(n, [this] {
            QHeaderView* h = list_->header();
            for (int c = 0; c < GamesModel::ColumnCount; ++c) {
                h->setSectionHidden(c, false);
                h->resizeSection(c, GamesModel::defaultWidth(c));
                h->moveSection(h->visualIndex(c), c);
            }
        });
    // Run Game Confirmation Dialog (checked by default in the menu's design, off until it's chosen,
    // as the original reads it: [Preferences] ShowEmulatorFullCommandLine, 0)
    if (QAction* a = menus_.action("MenuViewEmulatorFullCommandLine")) {
        a->setCheckable(true);
        a->setChecked(fe_.ini().readBool("Preferences", "ShowEmulatorFullCommandLine", false));
    }
    menus_.on("MenuViewEmulatorFullCommandLine", [this] {
        QAction* a = menus_.action("MenuViewEmulatorFullCommandLine");
        fe_.ini().writeInteger("Preferences", "ShowEmulatorFullCommandLine", a && a->isChecked() ? 1 : 0);
    });
    // Show Favorite Icon in Games (Favorites button menu): a star before favorites in the list
    if (QAction* a = menus_.action("MenuShowFavoriteIconInGamesList")) {
        a->setCheckable(true);
        a->setChecked(fe_.ini().readBool("Preferences", "ShowFavIconInGame", false));
    }
    menus_.on("MenuShowFavoriteIconInGamesList", [this] {
        QAction* a = menus_.action("MenuShowFavoriteIconInGamesList");
        fe_.ini().writeInteger("Preferences", "ShowFavIconInGame", a && a->isChecked() ? 1 : 0);
        applyPreferences();
        afterFilterChange();
    });
    // Delete Selected Games From Games List: in the original, for console/computer/handheld games
    // only (their lists are EmuLoader's own); MAME's games are always listed, as there.
    menus_.on("PopupDeleteSelectedGamesFromGamesList", [this] {
        QMessageBox::information(this, tr("Delete Selected Games From Games List"),
                                 tr("No valid games were found. MAME and arcade games are not supported, only "
                                    "console/computer/handheld games.\nAborting..."));
    });
    // Customize Splash Screen (MenuCustomizeSplashScreenClick)
    menus_.on("MenuCustomizeSplashScreen", [this] {
        openSettings("Splash Screen");
    });
    // Arcade ROMs Folders (MenuROMsFoldersClick)
    menus_.on("MenuROMsFolders", [this] {
        RomsFoldersDialog dlg(fe_, emulator_, this);
        dlg.exec();
    });
    // Arcade Files Versions (MenuViewFilesVersionsClick)
    menus_.on("MenuViewFilesVersions", [this] {
        FileVersionsDialog dlg(fe_, this);
        dlg.exec();
    });
    // Export MAME and Arcade Games List (MenuExportGamesListTextFileClick)
    menus_.on("MenuExportGamesListTextFile", [this] {
        ExportGamesDialog dlg({model_, filter_, list_, emulator_}, extrasIni(), this);
        dlg.exec();
    });
    // Scan MAME/HBMAME Missing Audio Samples (MenuScanMAMEAudioSamplesClick)
    menus_.on("MenuScanMAMEAudioSamples", [this] {
        ScanSamplesDialog::Input in;
        in.fe = &fe_;
        in.model = model_;
        in.system = emulator_;
        in.play = [this](const QString& name) { // PopupPlayGameClick
            if (!selectGameByName(name)) {
                QMessageBox::warning(QApplication::activeWindow(), tr("Play"),
                                     tr("The game isn't shown in the main games list, because of the filters or the "
                                        "search. Show it there first."));
                return;
            }
            runGame();
        };
        ScanSamplesDialog dlg(in, this);
        if (dlg.scan()) dlg.exec();
    });
    // Use Alternate Frontend Icons ([Preferences] UseAlternateFrontendIcons): the main_icons\alternate folder
    if (QAction* a = menus_.action("MenuUseAlternateFrontendIcons")) {
        a->setCheckable(true);
        a->setChecked(fe_.ini().readBool("Preferences", "UseAlternateFrontendIcons", false));
    }
    menus_.on("MenuUseAlternateFrontendIcons", [this] {
        QAction* a = menus_.action("MenuUseAlternateFrontendIcons");
        fe_.ini().writeInteger("Preferences", "UseAlternateFrontendIcons", a && a->isChecked() ? 1 : 0);
        setToolBarIconSize(fe_.ini().readInteger("ToolBar", "GamesFilters_IconSize", MediumToolBarIcons)); // the tool bar's pictures again
        listDelegate_->setFavoriteIcon(QIcon(fe_.mainIcon("favorite_game.ico")));
        list_->viewport()->update();
        iconView_->setFavoriteIcon(QIcon(fe_.mainIcon("favorite_game.ico")));
        iconView_->setSpecialIcon(QIcon(fe_.mainIcon("special.ico")));
    });
    // Framed Tool Bar Icons ([ToolBar] FramedIcons): the pictures in the shared frame or as the
    // original shows them, beside Use Alternate Frontend Icons in its menu
    if (QAction* alt = menus_.action("MenuUseAlternateFrontendIcons")) {
        auto* framedAct = new QAction(tr("Framed Tool Bar Icons"), this);
        framedAct->setObjectName("MenuFramedToolBarIcons");
        framedAct->setCheckable(true);
        framedAct->setChecked(fe_.ini().readBool("ToolBar", "FramedIcons", true));
        for (QObject* o : alt->associatedObjects())
            if (auto* menu = qobject_cast<QMenu*>(o)) {
                const QList<QAction*> all = menu->actions();
                const int at = all.indexOf(alt);
                menu->insertAction(at + 1 < all.size() ? all[at + 1] : nullptr, framedAct);
                break;
            }
        connect(framedAct, &QAction::toggled, this, [this](bool on) {
            fe_.ini().writeInteger("ToolBar", "FramedIcons", on ? 1 : 0);
            ToolBarIcons::setFramed(on);
            setToolBarIconSize(fe_.ini().readInteger("ToolBar", "GamesFilters_IconSize", MediumToolBarIcons)); // the pictures again
        });
    }
    // MAMu_ icons (PopupEnableMAMu_IconsClick and the options under it), EmuLoaderRL.ini [MAMu_]
    {
        MamuIcons::Options o;
        o.load(fe_.ini());
        mamu_.setOptions(o);
        if (o.enabled) mamu_.setFolders(fe_.iconFolders());
        // MAMu_ icons are the machines' (a software list game of the same name isn't the machine)
        model_->customIcon = [this](const MameGame& g) { return g.isSoftware() ? QIcon() : mamu_.icon(g); };
        struct Opt { const char* item; bool MamuIcons::Options::*member; };
        static const Opt opts[] = {{"PopupEnableMAMu_Icons", &MamuIcons::Options::enabled},
                                   {"PopupShowParentIcons", &MamuIcons::Options::parent},
                                   {"PopupShowCloneIcons", &MamuIcons::Options::clone},
                                   {"PopupEnableDeviceSetCustomIcon", &MamuIcons::Options::deviceSet},
                                   {"PopupShowGameBiosIcons", &MamuIcons::Options::bios},
                                   {"PopupShowGameDriverIcons", &MamuIcons::Options::driver},
                                   {"PopupForceGameBiosIcons", &MamuIcons::Options::forceBios},
                                   {"PopupForceGameDriverIcons", &MamuIcons::Options::forceDriver}};
        for (const Opt& op : opts) {
            if (QAction* a = menus_.action(op.item)) {
                a->setCheckable(true);
                a->setChecked(o.*(op.member));
            }
            menus_.on(op.item, [this, op] {
                QAction* a = menus_.action(op.item);
                MamuIcons::Options n = mamu_.options();
                n.*(op.member) = a && a->isChecked();
                const bool turnedOn = n.enabled && !mamu_.options().enabled;
                mamu_.setOptions(n);
                if (turnedOn) mamu_.setFolders(fe_.iconFolders());
                n.save(fe_.ini());
                ui_->ButtonMAMu_Icons->setChecked(n.enabled);
                refreshIcons();
            });
        }
        ui_->ButtonMAMu_Icons->setChecked(o.enabled);
        menus_.on("PopupReloadMAMu_Icons", [this] {
            mamu_.setFolders(fe_.iconFolders());
            refreshIcons();
        });
        menus_.on("PopupSetFoldersMAMu_", [this] { openSettings({}, "MAMu_IconsFolderBox"); });
        menus_.on("PopupMAMu_IconsManager", [this] { openImagesManager(ImageFinder::Icons); }); // the Icons category
    }
    // Night Mode (MenuEnableNightModeClick) and its colors
    if (QAction* a = menus_.action("MenuEnableNightMode")) {
        a->setCheckable(true);
        a->setChecked(nightOn_);
    }
    menus_.on("MenuEnableNightMode", [this] {
        QAction* a = menus_.action("MenuEnableNightMode");
        const bool on = a && a->isChecked();
        ColorFade::run(this, [this, on] { applyNight(on); });
    });
    menus_.on("MenuCustomizeNightModeColors", [this] { openSettings("Night Mode"); });
    // Games List Appearance: the light mode colors (the original's Preferences page 2)
    menus_.on("MenuCustomizeGamesListAppearance", [this] { openSettings("Colors"); });
    // Show Players Info From nplayers.ini Only ([Preferences] PlayersInfoFromIniOnly)
    if (QAction* a = menus_.action("MenuShowPlayersInfoFromNplayersIniOnly")) {
        a->setCheckable(true);
        a->setChecked(fe_.ini().readBool("Preferences", "PlayersInfoFromIniOnly", false));
    }
    menus_.on("MenuShowPlayersInfoFromNplayersIniOnly", [this] {
        QAction* a = menus_.action("MenuShowPlayersInfoFromNplayersIniOnly");
        fe_.ini().writeInteger("Preferences", "PlayersInfoFromIniOnly", a && a->isChecked() ? 1 : 0);
        applyPreferences();
    });
    menus_.on("PopupAddToSpecialList", [this] { changeSpecial(true); });
    menus_.on("PopupRemoveFromSpecialList", [this] { changeSpecial(false); });
    // Scan Games (Audit ROMs), Select Scan Mode, View Missing ROMs/CHDs (MainWindowAudit.cpp)
    // One item that opens the Scan Games window, in place of the original's Select Scan Mode and
    // the Scan Games submenu (whose items used the mode chosen before)
    if (QAction* a = menus_.action("PopupScanGames")) {
        if (QMenu* m = a->menu()) {
            for (QAction* c : m->actions()) c->setVisible(false);
            a->setMenu(static_cast<QMenu*>(nullptr));
        }
        a->setText(tr("Scan Games (Audit ROMs)..."));
        a->setToolTip(tr("Check which games you have: all of them, the available or missing ones, or the selected ones"));
    }
    menus_.on("PopupScanGames", [this] { openScanGames(); });
    menus_.on("PopupScanResultsAllGames", [this] { viewScanResults(false); });
    menus_.on("PopupScanResultsSelectedGame", [this] { viewScanResults(true); });

    // Custom settings: one file of MAME's ini chain (TFormMain.SetCustomOptions).
    menus_.on("PopupSetCustomOptions", [this] { openCustomSettings(12, false); });
    menus_.on("PopupDeleteCustomOptions", [this] { openCustomSettings(12, true); });
    menus_.on("PopupSetGameDriverCustomOptions", [this] { openCustomSettings(9, false); });
    menus_.on("PopupDeleteGameDriverCustomOptions", [this] { openCustomSettings(9, true); });
    struct Extra { const char* set; const char* del; int level; std::function<void(MameGame&)> adjust; };
    const Extra extras[] = {
        {"PopupSetMAMEHorizontalGamesOptions", "PopupDeleteMAMEHorizontalGamesOptions", 3, [](MameGame& g) { g.orientation = 0; }},
        {"PopupSetMAMEVerticalGamesOptions", "PopupDeleteMAMEVerticalGamesOptions", 2, [](MameGame& g) { g.orientation = 1; }},
        {"PopupSetDebugCustomOptions", "PopupDeleteDebugCustomOptions", 1, {}},
        {"PopupSetMAMERasterGameOptions", "PopupDeleteMAMERasterGameOptions", 8, [](MameGame& g) { g.screenType = 0; }},
        {"PopupSetMAMEVectorGamesOptions", "PopupDeleteMAMEVectorGamesOptions", 8, [](MameGame& g) { g.screenType = 1; }},
        {"PopupSetMAMELCDGameOptions", "PopupDeleteMAMELCDGameOptions", 8, [](MameGame& g) { g.screenType = 2; }},
        {"PopupSetMAMESVGGameOptions", "PopupDeleteMAMESVGGameOptions", 8, [](MameGame& g) { g.screenType = 3; }},
        {"PopupSetArcadeIniCustomOptions", "PopupDeleteArcadeIniCustomOptions", 4, [](MameGame& g) { g.systemType = 0; }},
        {"PopupSetConsoleIniCustomOptions", "PopupDeleteConsoleIniCustomOptions", 5, [](MameGame& g) { g.systemType = 1; }},
        {"PopupSetComputerIniCustomOptions", "PopupDeleteComputerIniCustomOptions", 6, [](MameGame& g) { g.systemType = 1; }},
        {"PopupSetOtherSysIniCustomOptions", "PopupDeleteOtherSysIniCustomOptions", 7, [](MameGame& g) { g.systemType = 1; }},
    };
    for (const Extra& e : extras) {
        int level = e.level;
        auto adjust = e.adjust;
        menus_.on(e.set, [this, level, adjust] { openCustomSettings(level, false, adjust); });
        menus_.on(e.del, [this, level, adjust] { openCustomSettings(level, true, adjust); });
    }

    // Browse Games With: the keyboard and mouse only. The original's modes for arcade controllers
    // (Devastator II, Hot Rod SE, SlikStik, X-Arcade) and their layout pictures are left out: such
    // controllers are set up as a keyboard today.
    if (QAction* a = menus_.action("MenuArcadeControlKeyboardMouse")) a->setChecked(true);
    menus_.on("MenuArcadeControlKeyboardMouse", [this] {
        if (QAction* a = menus_.action("MenuArcadeControlKeyboardMouse")) a->setChecked(true);
    });
    if (QAction* sub = menus_.action("MenuArcadeBrowseGames"); sub && sub->menu())
        for (QAction* a : sub->menu()->actions())
            if (a->isSeparator()) a->setVisible(false);

    // night mode's color boxes show these and do the copying (NightModeDialog)
    menus_.on("PopupNightModeCopyColor", [] {});
    menus_.on("PopupNightModePasteColor", [] {});

    // Console/computer systems and other emulators are outside this port's scope.
    menus_.disableUnhandled({"MenuConsoleComputer", "PopupRunConsoleComputerGameWithMAME",
                             "PopupPlayGameWithCustomSystem",
                             "PopupEnableAutoRunCustomGamesWithMAME", "CreateSupermodelXMLdatFromSourceFile1",
                             "MenuArcadeControlDevastator2", "MenuArcadeControlHotRodSE", "MenuArcadeControlSlikStik",
                             "MenuArcadeControlXArcade", "MenuArcadeControlSlikStik_SwapStick",
                             "MenuArcadeControllersLayout",
                             // the tool bar's Parameters button opens the game's parameters instead
                             "MenuParametersCustomSystemTitle", "MenuParametersSystemSeparator",
                             "PopupUseCustomEmuParameter1", "PopupUseCustomEmuParameter2",
                             "getsnaps1", "MenuValidateMAMECHDTypes", "Menu4KModeDisable", "Menu4KModeReadMe",
                             // hidden in the original too
                             "PopupEditDriverCustomParameters", "PopupDeleteDriverCustomParameters",
                             // in the Scan Games window instead
                             "PopupSelectScanGamesMode", "PopupScanAllGames", "PopupScanAvailableGames", "PopupScanMissingGames",
                             "PopupScanMissingROMsCHDs", "PopupScanAllSelectedGames", "PopupScanForceSelectedGamesAvailable"});

    // Find a Setting (new): first item of Menu Options, and Ctrl+Shift+F.
    if (QMenu* m = menus_.menu("MainMenuOptions")) {
        auto* find = new QAction(tr("Find a Setting..."), m);
        find->setObjectName("MenuFindSetting");
        find->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F));
        find->setShortcutContext(Qt::WindowShortcut);
        find->setToolTip(tr("Search the settings of every window and menu by name, and go to the one you pick"));
        connect(find, &QAction::triggered, this, [this] { findSetting(); });
        QAction* first = m->actions().value(0);
        m->insertAction(first, find);
        m->insertSeparator(first);
        addAction(find); // the shortcut works without opening the menu
    }
}

// The menus Find a Setting can open, with what to call them and where they open.
QList<MainWindow::MenuPlace> MainWindow::menuPlaces() const {
    QList<MenuPlace> out;
    auto below = [](QWidget* w) { return w->mapToGlobal(QPoint(0, w->height())); };
    out.append({"MainMenuOptions", tr("Menu"), below(ui_->ButtonMainMenuOptions)});
    if (list_) out.append({"PopupMenuGamesList", tr("Games list right-click menu"), list_->viewport()->mapToGlobal(QPoint(60, 40))});
    if (ImageView* v = layouts_ ? layouts_->view(1) : nullptr)
        out.append({"PopupMenuImages", tr("Image right-click menu"), v->mapToGlobal(QPoint(40, 40))});
    out.append({"PopupFilterGameTitle", tr("Search box settings menu"), below(ui_->ButtonFilterTitleSettings_ToolBar)});
    ElButton* fav = ui_->ButtonGameFilterFavorites;
    out.append({"PopupFavorites", tr("%1 button, right-click menu").arg(fav->caption()), below(fav)});
    for (ElButton* b : ui_->ToolBarButtons->findChildren<ElButton*>()) {
        auto* m = qobject_cast<QMenu*>(b->property("elMenu").value<QObject*>());
        if (!m || m->objectName().isEmpty() || !menus_.menu(m->objectName())) continue;
        if (std::any_of(out.begin(), out.end(), [m](const MenuPlace& p) { return p.name == m->objectName(); })) continue;
        QWidget* at = b->property("elOverflow").toBool() || b->isHidden() ? static_cast<QWidget*>(toolBarOverflowButton_) : b;
        out.append({m->objectName(), tr("%1 button menu").arg(b->caption()), at ? below(at) : QCursor::pos()});
    }
    return out;
}

// Menu Options > Find a Setting: searches the Settings window's General, Games List, Game Info
// and Documents and Colors tabs, MAME settings and the menus.
struct MainWindow::KeptSettings {
    QByteArray fingerprint;
    QList<SettingEntry> entries;
};

// What the Settings and MAME Settings windows' settings (and which are grayed out) come from:
// the settings in memory, the settings files and MAME's, by date and size, and the emulator. The
// same fingerprint: the settings Find a Setting found last time are still right.
QByteArray MainWindow::settingsFingerprint() const {
    QCryptographicHash h(QCryptographicHash::Sha1);
    const WinIni& ini = fe_.ini();
    for (const QString& sect : ini.sections())
        for (const QString& key : ini.keys(sect)) h.addData((sect + '\x1f' + key + '=' + ini.readString(sect, key) + '\n').toUtf8());
    h.addData(QByteArray::number(int(emulator_)) + fe_.emulatorFile(emulator_).toUtf8() + fe_.emulatorVersion(emulator_).toUtf8());
    auto files = [&](const QString& folder) {
        const QFileInfoList list = QDir(folder).entryInfoList({"*.ini", "*.txt"}, QDir::Files, QDir::Name);
        for (const QFileInfo& f : list)
            h.addData(f.absoluteFilePath().toUtf8() + QByteArray::number(f.size()) + QByteArray::number(f.lastModified().toMSecsSinceEpoch()));
    };
    files(fe_.userFile({}));
    files(fe_.iniFilesFolder());
    const QFileInfo mameIni(fe_.mameIniPath(emulator_));
    files(mameIni.absolutePath());
    files(QDir(fe_.mameFolder(emulator_)).filePath("ini"));
    return h.result();
}

void MainWindow::findSetting(const QString& query, int row) {
    // The windows' settings: built once (each window made behind the scenes), then kept while
    // what they come from is unchanged
    const QByteArray fingerprint = settingsFingerprint();
    if (!keptSettings_ || keptSettings_->fingerprint != fingerprint) {
        QElapsedTimer took;
        took.start();
        auto kept = std::make_shared<KeptSettings>();
        kept->fingerprint = fingerprint;
        {
            PreferencesDialog prefs(fe_, this);
            prefs.takePages();
            prefs.addSettingsTo(kept->entries);
        }
        if (QFileInfo::exists(fe_.mameIniPath(emulator_))) {
            MameSettingsDialog mame(fe_, emulator_, this);
            mame.addSettingsTo(kept->entries);
        }
        {
            MiscFiltersDialog misc(filter_->miscFilters(), controlTypes(), true, this);
            SettingsSearch::addWindow(kept->entries, &misc, "misc", misc.windowTitle(), [&misc](QWidget* w) {
                const QString group = SettingsSearch::groupOf(w, &misc);
                return group.isEmpty() ? QStringList() : QStringList{group};
            });
        }
        keptSettings_ = kept;
        setProperty("elSettingsListed", property("elSettingsListed").toInt() + 1); // (counted: how often it was listed)
        DiagnosticLog::write("ui", QString("Find a Setting: the windows' settings listed (%1 ms)").arg(took.elapsed()));
    }
    QList<SettingEntry> entries = keptSettings_->entries;
    for (const MenuPlace& p : menuPlaces())
        if (QMenu* m = menus_.menu(p.name)) SettingsSearch::addMenu(entries, m, p.name, p.title);
    FindSettingDialog dlg(entries, query, this);
    if (row >= 0) dlg.selectRow(row);
    if (dlg.exec() != QDialog::Accepted) return;
    const SettingEntry e = dlg.chosen();
    if (e.window == "preferences") {
        openSettings({}, e.target);
    } else if (e.window == "mame") {
        openEmulatorSettings(e.target);
    } else if (e.window == "misc") {
        openMiscFilters(e.target);
    } else if (e.window == "menu") {
        QString menu = e.target.section('/', 0, 0), action = e.target.section('/', 1);
        for (const MenuPlace& p : menuPlaces())
            if (p.name == menu)
                if (QMenu* m = menus_.menu(menu))
                    if (QAction* a = m->findChild<QAction*>(action))
                        // a click elsewhere closed the menus: Find a Setting again, as it was
                        SettingsSearch::revealInMenu(m, a, p.at, [this, q = dlg.query(), r = dlg.chosenRow()] {
                            findSetting(q, r);
                        });
    }
}

} // namespace eld
