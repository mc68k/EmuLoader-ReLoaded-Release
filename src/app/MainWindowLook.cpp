// The main window's look: fonts, game icon size, Night Mode, light mode colors, the Settings
// window's settings applied, and the console/computer support.
#include "MainWindow.h"
#include "GamesListDelegate.h"
#include "GamesIconView.h"

#include "ScriptFonts.h"
#include "FileProblem.h"
#include "ElWidgets.h"
#include "GameFontsDialog.h"
#include "PreferencesDialog.h"
#include "TextFile.h"
#include "VclRuntime.h"
#include "ui_FormMain.h"
#include "ImageView.h"
#include "SettingsDialog.h"
#include "NightMode.h"
#include "NightModeDialog.h"

#include <QApplication>
#include <QGuiApplication>
#include <QFontDialog>
#include <QHeaderView>
#include <QFileInfo>
#include <QDialog>
#include <QPainter>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace eld {

void MainWindow::openFontSettings(QWidget* over) {
    GameFontsDialog dlg(model_->fonts(), over ? over : this);
    if (dlg.exec() != QDialog::Accepted) return;
    model_->setFonts(dlg.fonts());
    list_->setFont(ScriptFonts::shown(dlg.fonts().allSystems));
    if (!dlg.fonts().save(gameFontsFile()))
        FileProblem::cantSave(this, tr("Customize Game Fonts"), gameFontsFile());
}

// ---------------------------------------------------------------- list

// Game Icon Size (PopupGameIconSize): icon and row height as ELV_CellSize in uMain.pas.
void MainWindow::setGameIconSize(int idx, bool save) {
    static const int icon[5] = {68, 48, 32, 24, 16}, row[5] = {72, 52, 36, 28, 22};
    if (idx < 0 || idx > 4) idx = 3;
    gameIconSize_ = idx;
    QString name = currentGame() ? currentGame()->key() : QString();
    QByteArray layout = list_->header()->saveState();
    list_->setIconSize(QSize(icon[idx], icon[idx]));
    // (a larger font - a language's FontSize= - gets the room it needs)
    int need = 0;
    if (ScriptFonts::sizeDelta() > 0)
        for (const QFont& f : model_->fonts().font) need = std::max(need, QFontMetrics(ScriptFonts::shown(f)).height() + 6);
    model_->setRowHeight(std::max(row[idx], need));
    list_->header()->restoreState(layout);
    if (!name.isEmpty()) {
        int r = db_.indexOf(name);
        if (r >= 0) {
            QModelIndex i = filter_->mapFromSource(model_->index(r, 0));
            list_->setCurrentIndex(i);
            gamesView()->scrollTo(i, QAbstractItemView::PositionAtCenter);
        }
    }
    const char* items[5] = {"PopupIconSizeMegaLarge", "PopupIconSizeExtraLarge", "PopupIconSizeLarge",
                            "PopupIconSizeStandard", "PopupIconSizeSmall"};
    for (int i = 0; i < 5; ++i)
        if (QAction* a = menus_.action(items[i])) { a->setCheckable(true); a->setChecked(i == idx); }
    if (save) fe_.ini().writeInteger("Preferences", "GameIconSize", idx);
}

// ---------------------------------------------------------------- Night Mode

QString MainWindow::nightFile() const {
    QString profile = fe_.ini().readString("Preferences", "NightModeProfile", "Default").trimmed();
    if (profile.isEmpty()) profile = "Default";
    return fe_.userFile("nightmode/" + profile + ".ini");
}

QString MainWindow::gameFontsFile() const {
    return nightOn_ ? NightMode::fontsFile(fe_.iniFilesFolder()) : fe_.iniFilesFolder() + "sysgamecustomfont.ini";
}

// The colors in use: the night profile's (nightmode\<profile>.ini), or lightmode.ini's
LightMode MainWindow::loadLook() {
    if (nightOn_) {
        nightSettings_ = NightMode();
        nightSettings_.load(nightFile());
        return nightSettings_.look;
    }
    LightMode light;
    light.load(fe_.iniFilesFolder() + "lightmode.ini");
    return light;
}

void MainWindow::saveLook(const std::function<void(LightMode&)>& change) {
    if (nightOn_) {
        NightMode nm;
        nm.load(nightFile());
        change(nm.look);
        nm.save(nightFile());
        nightSettings_ = nm;
        return;
    }
    LightMode light;
    light.load(fe_.iniFilesFolder() + "lightmode.ini");
    change(light);
    light.save(fe_.iniFilesFolder() + "lightmode.ini");
}

// The whole program dark, or light again (ToggleNightMode): the controls' palette (Fusion's, so the
// colors show on Windows too), the forms' own colors, the night profile's colors for the games
// list, tool bar, status bar, splitters, header and menus, and the night game fonts.
void MainWindow::applyNight(bool on, bool save) {
    nightOn_ = on;
    if (save) fe_.ini().writeInteger("Preferences", "NightModeEnabled", on ? 1 : 0);
    if (QAction* a = menus_.action("MenuEnableNightMode")) {
        const QSignalBlocker b(a);
        a->setChecked(on);
    }
    const LightMode look = loadLook();
    showNight(on, look);
}

// Night Mode's colors on everything (also for Customize Night Mode Colors, before they're saved)
void MainWindow::showNight(bool on, const LightMode& look) {
    vcl::NightLook n;
    n.on = on;
    if (on) {
        n.panelTop = LightMode::qc(nightSettings_.panelsGradient ? nightSettings_.panelsTop : nightSettings_.panelsBottom);
        n.panelBottom = LightMode::qc(nightSettings_.panelsBottom);
        n.panelFrame = LightMode::qc(nightSettings_.panelsOuterFrame);
    }
    vcl::setNight(n);
    if (on) {
        vcl::setColorScheme(true);
        QApplication::setPalette(nightPalette());
        QApplication::setStyle("Fusion");
        const QColor frame = LightMode::qc(nightSettings_.menuFrame);
        qApp->setStyleSheet(QString("QMenu { border: 1px solid %1; }"
                                    "QToolTip { color: %2; background-color: %3; border: 1px solid %4; }")
                                .arg(frame.lighter(250).name(), LightMode::qc(nightSettings_.buttonFont).name(),
                                     QColor(32, 32, 32).name(), frame.lighter(250).name()));
    } else {
#ifdef Q_OS_WIN
        // Windows' own controls; drawn off screen they can't be (no window handles:
        // empty pictures, QPainter warnings, wrong sizes), so Fusion there, as on other systems
        QApplication::setStyle(QGuiApplication::platformName() == QLatin1String("offscreen") ? "Fusion" : "windowsvista");
#else
        QApplication::setStyle("Fusion");
#endif
        vcl::setColorScheme(false);
        qApp->setStyleSheet(QString());
    }
    for (QWidget* w : QApplication::topLevelWidgets()) vcl::recolor(w);
    GameFonts f;
    f.setNight(on);
    f.load(gameFontsFile());
    f.keepReadable(LightMode::qc(look.listBack));
    model_->setFonts(f);
    list_->setFont(ScriptFonts::shown(f.allSystems));
    if (iconView_) iconView_->setFont(ScriptFonts::shown(f.allSystems));
    if (listDelegate_) listDelegate_->setGroupColors(on ? QColor(0xff, 0xac, 0x00) : QColor(0x1e, 0x39, 0x87),
                                                     on ? QColor(0x50, 0x50, 0x50) : QColor(0xa0, 0xb8, 0xdc));
    applyLightMode(look);
    updateTileIcons(); // (their frames: dark or light)
    list_->viewport()->update();
}

// Customize Night Mode Colors (MenuCustomizeNightModeColorsClick)
void MainWindow::addNightModePage(SettingsDialog& s, QVector<std::function<void()>>&) {
    NightModeDialog::Input in;
    in.folder = fe_.userFile("nightmode");
    in.profile = QFileInfo(nightFile()).completeBaseName();
    in.apply = [this](const QString& profile) {
        fe_.ini().writeString("Preferences", "NightModeProfile", profile);
        if (nightOn_) applyNight(true, false);
    };
    in.preview = [this](const NightMode& nm) {
        if (!nightOn_) return;
        nightSettings_ = nm;
        showNight(true, nm.look);
    };
    in.colorMenu = menus_.menu("PopupNightModeCopyPasteColor");
    auto* dlg = new NightModeDialog(in, &s);
    s.addDialog(tr("Night Mode"), dlg, "", "");
}

void MainWindow::refreshIcons() {
    model_->refreshIcons();
    list_->viewport()->update();
    if (iconView_) iconView_->viewport()->update();
}

QPalette MainWindow::nightPalette() const {
    const NightMode& nm = nightSettings_;
    const QColor text = LightMode::qc(nm.buttonFont);            // clCream
    const QColor window(30, 30, 30), base(LightMode::qc(nm.look.listBack).lighter(130));
    QPalette p;
    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, base);
    p.setColor(QPalette::AlternateBase, base.lighter(115));
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, LightMode::qc(nm.buttonBottom));
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::BrightText, QColor(250, 80, 80));
    p.setColor(QPalette::Highlight, LightMode::qc(nm.look.selTop));
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::ToolTipBase, QColor(32, 32, 32));
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::PlaceholderText, QColor(128, 128, 128));
    p.setColor(QPalette::Link, QColor(110, 170, 255));
    p.setColor(QPalette::LinkVisited, QColor(170, 140, 255));
    p.setColor(QPalette::Light, QColor(80, 80, 80));
    p.setColor(QPalette::Midlight, QColor(60, 60, 60));
    p.setColor(QPalette::Mid, QColor(45, 45, 45));
    p.setColor(QPalette::Dark, QColor(15, 15, 15));
    p.setColor(QPalette::Shadow, Qt::black);
    for (QPalette::ColorRole r : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, r, LightMode::qc(nm.buttonDisabledFont));
    p.setColor(QPalette::Disabled, QPalette::Button, LightMode::qc(nm.buttonDisabledBottom));
    p.setColor(QPalette::Disabled, QPalette::Base, window);
    return p;
}

// The column titles' font (UpdateHeaderFont): [GamesListHeader] ColumnsHeaderFont* of lightmode.ini,
// at least the original's 23 pixels high.
void MainWindow::applyHeaderFont() {
    QHeaderView* h = list_->header();
    const QFont f = ScriptFonts::shown(lightSettings_.headerFont()); // (+ the language's FontSize=)
    h->setFont(f);
    QPalette p = h->palette();
    p.setColor(QPalette::ButtonText, LightMode::qc(lightSettings_.headerFontColor));
    h->setPalette(p);
    h->setFixedHeight(std::max(23, QFontMetrics(f).height() + 8));
    if (nightOn_) { // the night header's background colors
        h->setStyleSheet(QString("QHeaderView::section { background-color: %1; color: %2; border: none;"
                                 " border-right: 1px solid %4; border-bottom: 1px solid %4; padding-left: 4px; }"
                                 "QHeaderView::section:hover { background-color: %3; }"
                                 "QHeaderView::section:pressed { background-color: %4; }")
                             .arg(LightMode::qc(nightSettings_.headerBack).name(), LightMode::qc(lightSettings_.headerFontColor).name(),
                                  LightMode::qc(nightSettings_.headerHover).name(), LightMode::qc(nightSettings_.headerDown).name()));
    } else {
        h->setStyleSheet(QString());
    }
}

// Customize Columns Header Font / Default Header Font (ELV_SetCustomHeaderFont)
void MainWindow::customizeHeaderFont(bool toDefault) {
    LightMode light = loadLook();
    if (toDefault) {
        light.defaultHeaderFont();
        if (nightOn_) light.headerFontColor = NightMode().look.headerFontColor; // clCream
    } else {
        bool ok = false;
        const QFont f = QFontDialog::getFont(&ok, light.headerFont(), QApplication::activeWindow(), tr("Columns Header Font"));
        if (!ok) return;
        light.setHeaderFont(f);
    }
    saveLook([&](LightMode& look) {
        look.headerFontName = light.headerFontName;
        look.headerFontSize = light.headerFontSize;
        look.headerFontStyle = light.headerFontStyle;
        look.headerFontColor = light.headerFontColor;
    });
    lightSettings_.headerFontName = light.headerFontName;
    lightSettings_.headerFontSize = light.headerFontSize;
    lightSettings_.headerFontStyle = light.headerFontStyle;
    lightSettings_.headerFontColor = light.headerFontColor;
    applyHeaderFont();
}

// Preferences page 2 (ini_files\lightmode.ini): PaintToolBarBk, SetColorsSearchPanel,
// SetColorsGamesListStatusBar, UpdateGamesListSplitterStyle, the selection bar and background.
void MainWindow::applyLightMode(const LightMode& light) {
    lightSettings_ = light;
    applyHeaderFont();
    if (imageView_) { // image hint box
        ImageView::Hint h;
        h.color = LightMode::qc(light.hintColor);
        h.frameColor = LightMode::qc(light.hintFrameColor);
        h.text = LightMode::qc(light.hintText);
        h.shadow = LightMode::qc(light.hintShadow);
        h.frame = light.hintFrame;
        h.textShadow = light.hintShadowOn;
        h.italic = light.hintItalic;
        h.opacity = light.hintOpacity;
        h.position = light.hintPosition;
        imageHint_ = h;
        forEachView([&h](ImageView* v) { v->setHint(h); });
    }
    if (layouts_) styleSplitters();
    auto panel = [](QWidget* w, const QString& style, const QColor& c1, const QColor& c2) {
        w->setProperty("vclStyle", style);
        w->setProperty("vclColor1", c1.name());
        w->setProperty("vclColor2", c2.name());
        w->update();
    };
    // Tool bars: the Windows theme (white rebar), or the gradient / solid colors.
    QColor top = LightMode::qc(light.toolBarTop), bottom = LightMode::qc(light.toolBarBottom);
    QString style = light.toolBarWindowsTheme ? "vgSolid" : (light.toolBarGradient ? "vgSimple" : "vgSolid");
    QColor c1 = light.toolBarWindowsTheme ? QColor(Qt::white) : top, c2 = light.toolBarWindowsTheme ? QColor(Qt::white) : bottom;
    for (QWidget* w : {static_cast<QWidget*>(ui_->PanelToolBar), static_cast<QWidget*>(ui_->PanelSearchGames_ToolBar),
                       static_cast<QWidget*>(ui_->PanelToolBarImages)})
        panel(w, style, c1, c2);
    // Search panel
    QPalette ep = ui_->FilterGameTitle_ToolBar->palette();
    ep.setColor(QPalette::Text, LightMode::qc(light.searchTextFont));
    ep.setColor(QPalette::Base, LightMode::qc(light.searchTextBack));
    ui_->FilterGameTitle_ToolBar->setPalette(ep);
    QPalette lp = ui_->LabelSearchGamesBy_ToolBar->palette();
    lp.setColor(QPalette::WindowText, LightMode::qc(light.searchFieldFont));
    ui_->LabelSearchGamesBy_ToolBar->setPalette(lp);
    // Status bar
    panel(ui_->StatusBarPanel, light.statusGradient ? "vgSimple" : "vgSolid", LightMode::qc(light.statusTop), LightMode::qc(light.statusBottom));
    for (QWidget* w : {static_cast<QWidget*>(ui_->StatusBar_GamesTotal), static_cast<QWidget*>(ui_->StatusBar_GamesGameName)}) {
        QPalette sp = w->palette();
        sp.setColor(QPalette::WindowText, LightMode::qc(light.statusFont));
        w->setPalette(sp);
    }
    // Splitter between the games list and the images
    ui_->Splitter->setTmsStyle(light.splitterStyle, LightMode::qc(light.splitterSingle), LightMode::qc(light.splitterSingleHot));
    ui_->Splitter->setGrip(light.splitterGrip);
    // Image panel border ("Image 7 Pixels Border Color")
    ui_->PanelImage->setProperty("vclColor", LightMode::qc(light.imageBorder).name());
    ui_->PanelImage->update();
    // Games list: selection bar, background color / image
    if (listDelegate_) listDelegate_->setLook(light);
    if (iconView_) iconView_->setLook(light);
    listBackground_ = QPixmap();
    if (light.listImageEnabled) listBackground_.load(resolvePath(fe_.dataDir(), light.listImage));
    QPalette pal = list_->palette();
    pal.setColor(QPalette::Base, LightMode::qc(light.listBack));
    pal.setColor(QPalette::Highlight, Qt::transparent);  // the delegate draws the selection
    pal.setColor(QPalette::HighlightedText, LightMode::qc(light.selFont));
    list_->setPalette(pal);
    list_->viewport()->setAutoFillBackground(listBackground_.isNull());
    list_->viewport()->update();
    if (docsReady_) applyDocsLook();
    styleImageToolBar(); // its boxes and arrows suit the tool bar's colors
}


// Preferences that change the games list (TFormMain.MenuPreferencesClick applies them on close).
void MainWindow::applyPreferences() {
    WinIni& ini = fe_.ini();
    GamesModel::Options o;
    o.statusIcons = !ini.readBool("Preferences", "DisableStatusIcons", false);
    o.hideStatusTexts = ini.readBool("Preferences", "ShowHideStatusTexts", false);
    o.statusFirstLetter = ini.readBool("Preferences", "ShowStatusFirstLetterOnly", false);
    o.shortStatusTitles = ini.readBool("Preferences", "ShortDriverStatusColumnTitles", false);
    o.leadingZero = true; // (the Add Leading Zero setting is gone: versions always show as 0.xxx)
    o.grayscaleMissRoms = ini.readBool("Preferences", "ShowGrayscaleIconGamesMissROMsCHDs", false);
    o.hideSecondsPlayed = ini.readBool("Preferences", "HideSecondsLastPlayed", false);
    o.hideSecondsPlaytime = ini.readBool("Preferences", "HideSecondsTotalPlaytime", false);
    o.driverPath = ini.readBool("EmuLoaderRL", "ShowDriverPath", true);
    o.altTitleFormat = ini.readBool("Preferences", "NewTitleFormat", false);
    o.favoriteIcon = ini.readBool("Preferences", "ShowFavIconInGame", false);
    if (listDelegate_) listDelegate_->setCloneIndent(!ini.readBool("Preferences", "DisableCloneIndent", false));
    const bool multiline = ini.readBool("Preferences", "GameMultilineCaptions", false);
    if (listDelegate_) listDelegate_->setMultiline(multiline);
    if (machinesDelegate_) {
        machinesDelegate_->on = multiline;
        ui_->MachinesListSidePanel->viewport()->update();
    }
    // Protect Game Files (DisableDeleteSelectedGames): Delete, Copy and Move stay in the menu and say
    // why they do nothing (gameFiles); the original grayed out Delete only.
    o.playersIniOnly = ini.readBool("Preferences", "PlayersInfoFromIniOnly", false);
    o.titleExtra = std::clamp(ini.readInteger("Preferences", "TitleRemoveExtraText", 0), 0, 3);
    QByteArray header = list_->header()->saveState();
    QString keep = currentGame() ? currentGame()->key() : QString();
    model_->setStatusIconFolder(fe_.resourcesFolder() + "main_icons");
    applyCategories(db_.games(), userCategories_, categoryFromParent()); // (Clones Without a Category Use Their Parent's)
    model_->setOptions(o); // resets the model
    list_->header()->restoreState(header);
    filter_->setNaturalSorting(!ini.readBool("Preferences", "DisableNaturalSorting", false));
    selectedBeforeFilter_ = keep;
    applyLightMode(loadLook());
    applyConsoleComputer();
    if (docsReady_) { // Preferences: the documents' order and the display mode
        WinIni ex;
        ex.load(extrasIni());
        docsOrder_ = GameDocs::readOrder(ex);
        docsUseTabs_ = ex.readInteger("GameDocuments", "DisplayMode", 0) == 1;
        applyDocsLayout();
        updateDocs();
    }
}

// Preferences > Enable Console and Computer Support
void MainWindow::applyConsoleComputer() {
    bool on = PreferencesDialog::consoleComputerSupport(fe_);
    ElButton* b = ui_->ButtonGameFilterMachineTypeSystemsMulti;
    b->setProperty("elOverflow", false);
    b->setVisible(on && b->property("elShown").toBool());
    for (const char* m : {"PopupSetConsoleIniCustomOptions", "PopupDeleteConsoleIniCustomOptions",
                          "PopupSetComputerIniCustomOptions", "PopupDeleteComputerIniCustomOptions",
                          "PopupSetOtherSysIniCustomOptions", "PopupDeleteOtherSysIniCustomOptions"})
        if (QAction* a = menus_.action(m)) a->setVisible(on);
    layoutToolBar();
    if (list_ && filter_) {
        if (selectedBeforeFilter_.isEmpty()) rememberSelection();
        filter_->setConsoleComputer(on);
        afterFilterChange();
        showMachinesPanel();
    }
}

} // namespace eld
