// MainWindow: the tool bar's order and the Guide button. The tool bar shows the buttons in the
// order of [EmuLoaderRL] ToolBarOrder (button names, "|" for a separator, "space" for a space
// that pushes what follows to the right end); a button left out of it is hidden. [ToolBar]
// GamesFilters_Buttons (the original's: a 0/1 per button in its own order, then the search box)
// is kept in step, so the original still finds the buttons it knows shown or hidden.
#include "MainWindow.h"

#include <QPainter>
#include <iterator>
#include "ui_FormMain.h"

#include "DiagnosticLog.h"
#include "ElWidgets.h"
#include "PreferencesDialog.h"
#include "SettingsDialog.h"
#include "ToolBarCustomizer.h"
#include "VclRuntime.h"

#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QToolButton>
#include <QMap>
#include <QMenu>
#include <QSet>
#include <QApplication>
#include <QKeyEvent>
#include <QTabWidget>
#include "ImageLayouts.h"
#include "Favorites.h"
#include "ToolBarIcons.h"
#include "DriverStatusDialog.h"
#include <QShortcut>
#include <QFileInfo>
#include <QDialog>
#include <QTimer>
#include <QActionGroup>
#include <QCursor>

namespace eld {

// The original's buttons for console and computer games run by other emulators (outside this
// version): never shown or offered. Their GamesFilters_Buttons flags are kept for the original.
bool MainWindow::removedToolButton(const QString& name) {
    return name == QLatin1String("ButtonImageCUE") || name == QLatin1String("ButtonCustomSelectDefaultEmulators");
}

QStringList MainWindow::toolOriginalOrder() const {
    QStringList out;
    for (ElButton* b : toolBarButtons())
        if (!removedToolButton(b->objectName())) out << b->objectName();
    return out;
}

QStringList MainWindow::toolDefaultOrder() const {
    return toolOriginalOrder() << QStringLiteral("space") << QStringLiteral("ButtonMameProblems") << QStringLiteral("ButtonGuide");
}

void MainWindow::loadToolOrder() {
    const QString saved = fe_.ini().readString("EmuLoaderRL", "ToolBarOrder");
    QStringList order;
    if (!saved.isEmpty()) {
        order = saved.split(',', Qt::SkipEmptyParts);
        // MAME Problems came later: added once, left of the Guide (then it's the user's to move)
        if (!order.contains("ButtonMameProblems") && !fe_.ini().readBool("EmuLoaderRL", "ToolBarProblemsAdded", false)) {
            const int guide = order.indexOf("ButtonGuide");
            order.insert(guide < 0 ? order.size() : guide, "ButtonMameProblems");
            fe_.ini().writeString("EmuLoaderRL", "ToolBarOrder", order.join(','));
        }
    } else { // first start: the original's buttons as GamesFilters_Buttons shows them, then the guide
        for (ElButton* b : toolBarButtons())
            if (b->property("elShown").toBool() && !removedToolButton(b->objectName())) order << b->objectName();
        order << "space" << "ButtonMameProblems" << "ButtonGuide";
    }
    fe_.ini().writeBool("EmuLoaderRL", "ToolBarProblemsAdded", true);
    setToolOrder(order, false);
}

void MainWindow::setToolOrder(const QStringList& order, bool save) {
    QHash<QString, ElButton*> byName;
    for (ElButton* b : ui_->ToolBarButtons->findChildren<ElButton*>())
        if (b->objectName() != "ToolBarOverflow") byName.insert(b->objectName(), b);
    QStringList clean;
    QSet<QString> on;
    for (const QString& t : order) {
        if (t == "|" || t == "space") {
            clean << t;
            continue;
        }
        if (!byName.contains(t) || on.contains(t) || removedToolButton(t)) continue;
        on.insert(t);
        clean << t;
    }
    toolOrder_ = clean;
    for (auto it = byName.cbegin(); it != byName.cend(); ++it) {
        ElButton* b = it.value();
        if (removedToolButton(it.key())) { // (elShown stays as the original has it)
            b->setVisible(false);
            continue;
        }
        const bool shown = on.contains(it.key());
        b->setProperty("elShown", shown);
        b->setProperty("elOverflow", false);
        const bool can = (b != ui_->ButtonGameFilterMachineTypeSystemsMulti || PreferencesDialog::consoleComputerSupport(fe_)) &&
                         (b->objectName() != "ButtonMameProblems" || b->property("elActive").toBool()); // (only with problems to show)
        b->setVisible(shown && can);
    }
    qDeleteAll(toolSeparators_);
    toolSeparators_.clear();
    for (const QString& t : clean)
        if (t == "|") {
            auto* f = new QFrame(ui_->ToolBarButtons);
            f->setObjectName("ToolBarSeparator");
            f->setFrameShape(QFrame::VLine);
            f->setFrameShadow(QFrame::Sunken);
            toolSeparators_ << f;
        }
    if (save) {
        fe_.ini().writeString("EmuLoaderRL", "ToolBarOrder", clean.join(','));
        QString vis;
        for (ElButton* b : toolBarButtons()) vis += b->property("elShown").toBool() ? '1' : '0';
        vis += ui_->PanelSearchGames_ToolBar->isVisibleTo(ui_->PanelToolBar) ? '1' : '0';
        fe_.ini().writeString("ToolBar", "GamesFilters_Buttons", vis);
        fe_.saveIni();
    }
    layoutToolBar();
}

// The Guide button: a click opens the guide, a right-click its sections and its language (as the
// Favorites and MAMu_ buttons' menus); F1 opens it too.
void MainWindow::setupGuideButton() {
    auto* b = new ElButton(ui_->ToolBarButtons);
    b->setObjectName("ButtonGuide");
    b->setProperty("elDesignText", tr("Guide-What's different, and how to use EmuLoader ReLoaded"));
    b->setFlat(true);
    b->setFocusPolicy(Qt::NoFocus);
    b->setStyleSheet("QPushButton { border: none; background: transparent; }"
                     "QPushButton:hover { background: rgba(0, 120, 215, 30); }"
                     "QPushButton:pressed { background: rgba(0, 120, 215, 60); }");
    setToolBarIcon(b, "information.ico", false, -1);
    b->setToolTip(tr("Open the guide (F1)\nRight-click for its sections"));
    connect(b, &QPushButton::clicked, this, [this] { openGuide(); });
    auto* menu = new QMenu(b);
    menu->setObjectName("GuideMenu");
    QAction* open = menu->addAction(tr("Open the Guide"), this, [this] { openGuide(); });
    QFont bold = open->font();
    bold.setBold(true);
    open->setFont(bold);
    menu->addSeparator();
    const std::pair<const char*, const char*> sections[] = {
        {QT_TR_NOOP("What's Different"), "differences"}, {QT_TR_NOOP("Getting Started"), "start"},
        {QT_TR_NOOP("Keyboard and Mouse"), "keys"}, {QT_TR_NOOP("Troubleshooting"), "trouble"}};
    for (const auto& [title, anchor] : sections) {
        const QString a = QString::fromLatin1(anchor);
        menu->addAction(tr(title), this, [this, a] { openGuide(a); });
    }
    menu->addSeparator();
    menu->addAction(tr("Guide Language") + "...", this, [this] { chooseGuideLanguage(); })->setObjectName("GuideLanguageItem");
    b->setProperty("elMenu", QVariant::fromValue<QObject*>(menu)); // (the » menu: the sections)
    b->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(b, &QWidget::customContextMenuRequested, this, [b, menu] { menu->exec(b->mapToGlobal(QPoint(8, b->height()))); });
    // F1 in any of EmuLoader's windows: the guide, at that window's section
    qApp->installEventFilter(new GuideKey(this));
}

// The guide's section for a window: the Settings tab shown, or the window's own
QString MainWindow::guideAnchor(QWidget* window) {
    if (!window) return {};
    if (window->objectName() == "FormSettings")
        if (auto* tabs = window->findChild<QTabWidget*>("SettingsTabs"))
            if (QWidget* page = tabs->currentWidget()) return page->property("helpAnchor").toString();
    static const std::pair<const char*, const char*> forms[] = {
        {"FormArcadeScanGames", "scan"},          {"FormMAMESettings", "settings"},     {"FormFavoritesManager", "favorites"},
        {"FormGameDetails", "details"},           {"FormLastPlayedGames", "played"},    {"FormArcadeExportGamesList", "export"},
        {"FormImagesManager", "imagesmanager"},   {"FormArcadeROMsFolders", "romsfolders"}, {"FormArcadeFileVersions", "fileversions"},
        {"FormArcadeMultiSlotGames", "multislot"}, {"FormArcadeSoftwareList", "softlists"}, {"FormArcadeMAMEMachinesCustomize", "machinespanel"},
        {"FormCustomParameters", "params"},       {"FormArcadeRunGameExtraMAME", "extra"}, {"FormArcadeScanAudioSamples", "samples"},
        {"FormArcadeGamesFilter", "search"},      {"FormArcadeFiltersExtra", "search"}, {"FormArcadeFiltersDriverStatus", "search"},
        {"FormCopyMoveGameFiles", "gamefiles"},   {"FormDeleteGameFiles", "gamefiles"}, {"FormArcadeMAMu_", "mamu"},
        {"FormColumnsEditor", "list"},            {"FormGamesListFontSettings", "list"}};
    for (QWidget* w = window; w; w = w->parentWidget())
        for (const auto& [prefix, anchor] : forms)
            if (w->objectName().startsWith(QLatin1String(prefix))) return QString::fromLatin1(anchor);
    return {};
}

bool GuideKey::eventFilter(QObject* o, QEvent* e) {
    if (e->type() != QEvent::KeyPress || !o->isWidgetType()) return false;
    auto* k = static_cast<QKeyEvent*>(e);
    if (k->key() != Qt::Key_F1 || k->modifiers() != Qt::NoModifier || k->isAutoRepeat()) return false;
    QWidget* w = static_cast<QWidget*>(o)->window();
    if (!w || w->isHidden()) return false;
    const QString anchor = MainWindow::guideAnchor(w);
    DiagnosticLog::write("guide", "F1 in " + w->objectName() + (anchor.isEmpty() ? QString() : " -> #" + anchor));
    main_->openGuide(anchor);
    return true;
}

// The main CPU filter (PanelFilterCPU; Misc Filters > Filter MAME Games by Main CPU): a row under
// the tool bar with every main CPU (and how many games have it), or part of a CPU's name; the
// games list shows MAME's machines with that CPU, with the other filters. Close hides the row and
// turns the Misc filter off, as the original.
void MainWindow::setupCpuFilter() {
    QWidget* row = ui_->PanelFilterCPU;
    row->setProperty("vclAlign", "alBottom");
    row->setFixedHeight(40);
    for (QWidget* w : row->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) w->hide();
    // the controls in a container of their own, laid out (the panel places its own children where the
    // original's form had them)
    auto* inner = new QWidget(row);
    inner->setObjectName("FilterCPURow");
    inner->setProperty("vclAlign", "alClient");
    vcl::put(inner, QRect(0, 0, row->width(), 40));
    inner->show();
    auto* close = new QToolButton(row);
    close->setObjectName("FilterCPUClose");
    close->setText(QStringLiteral("\u2715"));
    close->setAutoRaise(true);
    close->setToolTip(tr("Close the CPU filter (and turn it off in Misc Filters)"));
    auto* label = new QLabel(tr("Main CPU"), row); // (plain labels: the form's draw at their original size)
    label->setObjectName("FilterCPULabel");
    QComboBox* list = ui_->FilterCPUList;
    list->setMinimumWidth(240);
    list->setMaxVisibleItems(25);
    list->setToolTip(tr("The games whose main CPU is this one"));
    auto* or_ = new QLabel(tr("or a Name Containing"), row);
    or_->setObjectName("FilterCPUNameLabel");
    QLineEdit* ed = ui_->FilterCPU;
    ed->setMinimumWidth(180);
    ed->setClearButtonEnabled(true);
    ed->setPlaceholderText(tr("68000, Z80, SH-2..."));
    ed->setToolTip(tr("The games whose main CPU has this in its name; press Enter"));
    for (auto [b, file, tip] : {std::tuple{ui_->ButtonFilterCPUApply, "search.ico", QT_TR_NOOP("Apply")},
                                std::tuple{ui_->ButtonFilterCPUReset, "refresh.ico", QT_TR_NOOP("Reset: all CPUs again")}}) {
        b->setIcon(resourceIcon(file, false));
        b->setIconSize(QSize(20, 20));
        b->setFixedSize(30, 28);
        b->setToolTip(tr(tip));
        b->setEnabled(true);
    }
    auto* note = new QLabel(row);
    note->setObjectName("FilterCPUNote");
    note->setStyleSheet("color: #B00000;");
    auto* h = new QHBoxLayout(inner);
    h->setContentsMargins(6, 4, 6, 4);
    h->setSpacing(6);
    for (QWidget* w : std::initializer_list<QWidget*>{close, label, list, or_, ed, ui_->ButtonFilterCPUApply, ui_->ButtonFilterCPUReset, note}) {
        vcl::stopEliding(w);
        h->addWidget(w);
        w->show();
    }

    h->addStretch(1);
    connect(list, &QComboBox::activated, this, [this, list, ed](int i) {
        ed->clear();
        applyCpuFilter(i > 0 ? list->itemData(i).toString() : QString(), true);
    });
    auto apply = [this, list, ed] {
        const QString t = ed->text().trimmed();
        if (!t.isEmpty()) {
            list->setCurrentIndex(0);
            applyCpuFilter(t, false);
        } else {
            applyCpuFilter(list->currentIndex() > 0 ? list->currentData().toString() : QString(), true);
        }
    };
    connect(ed, &QLineEdit::returnPressed, this, apply);
    connect(ui_->ButtonFilterCPUApply, &QPushButton::clicked, this, apply);
    connect(ui_->ButtonFilterCPUReset, &QPushButton::clicked, this, [this, list, ed] {
        ed->clear();
        list->setCurrentIndex(0);
        applyCpuFilter({}, true);
    });
    connect(close, &QToolButton::clicked, this, [this] {
        MiscFilters f = filter_->miscFilters();
        f.mainCpu = false;
        f.save(fe_.gamesFiltersFile());
        filter_->setMiscFilters(f, multiSlot_);
        showCpuFilter(false);
    });
}

void MainWindow::applyCpuFilter(const QString& cpu, bool exact) {
    if (cpu == filter_->cpuFilter()) return;
    rememberSelection();
    filter_->setCpuFilter(cpu, exact);
    DiagnosticLog::write("filters", cpu.isEmpty() ? QString("CPU filter off") : QString("CPU filter: %1%2").arg(cpu, exact ? "" : " (in the name)"));
    afterFilterChange();
}

// The main CPUs of the games list, with how many games have each; a list made before this version
// has none (it says so)
void MainWindow::fillCpuList() {
    QMap<QString, int> count; // (sorted without case below)
    for (const MameGame& g : db_.games())
        if (!g.mainCpu.isEmpty() && !g.isSoftware()) ++count[g.mainCpu];
    QStringList names = count.keys();
    std::sort(names.begin(), names.end(), [](const QString& a, const QString& b) { return a.compare(b, Qt::CaseInsensitive) < 0; });
    QComboBox* list = ui_->FilterCPUList;
    const QString cur = list->currentData().toString();
    QSignalBlocker block(list);
    list->clear();
    list->addItem(tr("(All CPUs)"), QString());
    for (const QString& n : names) list->addItem(QString("%1 (%2)").arg(n, QLocale().toString(count.value(n))), n);
    list->setCurrentIndex(std::max(0, list->findData(cur)));
    const bool known = !names.isEmpty() || db_.games().isEmpty();
    for (QWidget* w : std::initializer_list<QWidget*>{list, ui_->FilterCPU, ui_->ButtonFilterCPUApply, ui_->ButtonFilterCPUReset})
        w->setEnabled(known);
    if (auto* note = ui_->PanelFilterCPU->findChild<QLabel*>("FilterCPUNote")) {
        note->setText(known ? QString() : tr("Create the games list again (Menu Options > MAME/Arcade > Create Arcade Games List) "
                                             "to use the CPU filter."));
        note->setVisible(!known);
    }
}

void MainWindow::showCpuFilter(bool on) {
    if (!on && !filter_->cpuFilter().isEmpty()) applyCpuFilter({}, true);
    if (!on) {
        ui_->FilterCPU->clear();
        ui_->FilterCPUList->setCurrentIndex(0);
    }
    ui_->PanelFilterCPU->setVisible(on);
    layoutToolBar();
}

// Settings > Tool Bar: the buttons and their order (drag and drop), presets, the options. Each
// change shows at once; Cancel puts back the tool bar as it was.
void MainWindow::addToolBarPage(SettingsDialog& s, AfterSettings&) {
    ToolBarCustomizer::Input in;
    for (ElButton* b : ui_->ToolBarButtons->findChildren<ElButton*>()) {
        if (b->objectName() == "ToolBarOverflow" || removedToolButton(b->objectName())) continue;
        QString text = b->property("elDesignText").toString();
        if (text.isEmpty()) text = b->toolTip().section('\n', 0, 0); // (Menu Options has no caption)
        ToolBarCustomizer::Tool t;
        t.id = b->objectName();
        t.title = text.section('-', 0, 0).trimmed();
        t.detail = text.section('-', 1).trimmed();
        if (b == ui_->ButtonGameFilterMachineTypeSystemsMulti && !PreferencesDialog::consoleComputerSupport(fe_))
            t.detail = tr("Needs console support");
        t.icon = b->icon();
        t.caption = b->caption();
        in.tools << t;
    }
    in.order = toolOrder_;
    in.original = toolOriginalOrder();
    in.defaults = toolDefaultOrder();
    in.presetsFile = fe_.userFile("toolbar_presets.ini");
    QAction* show = menus_.action("MenuEnableToolBar");
    QAction* bound = menus_.action("MenuBoundToGamesPanel");
    in.showBar = !show || show->isChecked();
    in.bound = bound && bound->isChecked();
    in.showSearch = ui_->PanelSearchGames_ToolBar->isVisibleTo(ui_->PanelToolBar);
    in.iconSize = fe_.ini().readInteger("ToolBar", "GamesFilters_IconSize", MediumToolBarIcons);
    in.setOrder = [this](const QStringList& o) { setToolOrder(o); };
    in.setShowBar = [this, show](bool on) {
        if (show) show->setChecked(on);
        applyToolBarPlacement();
    };
    in.setBound = [this, bound](bool on) {
        if (bound) bound->setChecked(on);
        applyToolBarPlacement();
    };
    in.setShowSearch = [this](bool on) {
        ui_->PanelSearchGames_ToolBar->setVisible(on);
        vcl::relayout(ui_->PanelToolBar);
        setToolOrder(toolOrder_); // (saves GamesFilters_Buttons' last flag)
    };
    in.setIconSize = [this](int i) {
        const char* sizeMenus[] = {"MenuToolBarIconSizeExtraLarge", "MenuToolBarIconSizeLarge", "MenuToolBarIconSizeSmall"};
        if (QAction* a = menus_.action(sizeMenus[i])) a->setChecked(true);
        setToolBarIconSize(i);
    };
    auto* page = new ToolBarCustomizer(in);
    const ToolBarCustomizer::Input before = in;
    s.addPage(tr("Tool Bar"), page, {}, [this, before] { // Cancel: the tool bar as it was
        setToolOrder(before.order);
        before.setShowSearch(before.showSearch);
        before.setShowBar(before.showBar);
        before.setBound(before.bound);
        before.setIconSize(before.iconSize);
    });
}

QIcon MainWindow::resourceIcon(const QString& file, bool filters) const {
    return QIcon(filters ? fe_.resourcesFolder() + "main_icons/toolbar_filters/" + file : fe_.mainIcon(file));
}

// Port of TFormMain.AddDefaultIcons for the main tool bar: the picture of the icon, with the
// overlay (main_icons\overlay\toolbar_overlay[_multi]_light.ico) drawn on top. The caption that
// the original draws into the picture is cut off; ElButton shows it as text (ToolBarIcons).
QIcon MainWindow::toolBarIcon(const QString& file, bool filters, int overlay) const {
    QString path = filters ? fe_.resourcesFolder() + "main_icons/toolbar_filters/" + file : fe_.mainIcon(file);
    QString ov = overlay < 0 ? QString()
                             : fe_.resourcesFolder() + "main_icons/overlay/" +
                                   (overlay == 0 ? "toolbar_overlay_multi_light.ico" : "toolbar_overlay_light.ico");
    // The orb's picture has no caption strip: a square picture as tall as the other pictures.
    // The games filters' pictures have no caption either, but "List All" (allgames.ico).
    bool strip = file != "EmuLoader_Orb.ico" && file != "information.ico" && file != "msgbox_icons/error.ico" &&
                 (!file.startsWith("arcade_filters/") || file == "arcade_filters/allgames.ico");
    // In the shared frame ([ToolBar] FramedIcons) every picture but the orb gets the same tile.
    const bool frame = file != "EmuLoader_Orb.ico";
    QSize pic = strip || (frame && ToolBarIcons::framed()) ? ToolBarIcons::pictureSize(toolIconSize_) : toolBarPictureSquare();
    QIcon icon = ToolBarIcons::make(path, ov, pic, strip, frame, toolBarTile());
    if (file != "EmuLoader_Orb.ico") return icon;
    // The orb fills its square to the edge, so its caption looked stuck to it: drawn a tenth
    // smaller in the same square, it gets the gap under it that the framed pictures have.
    QIcon inset;
    for (const QSize& sz : icon.availableSizes()) {
        const QPixmap px = icon.pixmap(sz);
        QPixmap out(px.size());
        out.setDevicePixelRatio(px.devicePixelRatio());
        out.fill(Qt::transparent);
        QPainter p(&out);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const QSizeF logical = QSizeF(px.size()) / px.devicePixelRatio();
        const QRectF target(logical.width() * 0.05, 0, logical.width() * 0.9, logical.height() * 0.9);
        p.drawPixmap(target, px, QRectF(px.rect()));
        p.end();
        inset.addPixmap(out, QIcon::Normal);
        inset.addPixmap(out, QIcon::Disabled);
    }
    return inset;
}

// A square as tall as the tool bar pictures.
QSize MainWindow::toolBarPictureSquare() const {
    int h = ToolBarIcons::pictureSize(toolIconSize_).height();
    return {h, h};
}

void MainWindow::setToolBarIcon(ElButton* b, const QString& file, bool filters, int overlay) {
    b->setProperty("elIconFile", file);
    b->setProperty("elIconFilters", filters);
    b->setProperty("elIconOverlay", overlay);
    b->setIcon(toolBarIcon(file, filters, overlay));
    b->setCaption(ToolBarIcons::caption(file));
}

// TToolBar: visible buttons side by side from the left (Indent = 2), each with its caption under
// the picture. A button is as wide as its caption, up to one and a half pictures; a longer caption
// takes two lines. layoutToolBar sizes the buttons and the tool bar, placeToolBarButtons puts them
// in a row and moves the ones that don't fit into the » menu.
static bool onToolBar(ElButton* b) {
    return b->objectName() != "ToolBarOverflow" && (!b->isHidden() || b->property("elOverflow").toBool());
}

void MainWindow::layoutToolBar() {
    QSize pic = ToolBarIcons::pictureSize(toolIconSize_);
    QFont f = ui_->ToolBarButtons->font();
    f.setPixelSize(ToolBarIcons::captionPixelSize(toolIconSize_));
    QFontMetrics fm(f);
    int limit = std::max(64, pic.width() * 3 / 2);
    int lines = 1, lineHeight = fm.height(); // (taller when a caption's letters come from a stand-in font)
    QList<QPair<ElButton*, int>> widths;
    for (ElButton* btn : ui_->ToolBarButtons->findChildren<ElButton*>()) {
        if (!onToolBar(btn)) continue;
        btn->setFont(f);
        QString cap = btn->caption();
        int w = pic.width(), n = cap.isEmpty() ? 0 : 1;
        if (!cap.isEmpty()) {
            int one = fm.horizontalAdvance(cap);
            const int oneLine = std::max(1, fm.boundingRect(QRect(0, 0, 10000, 1000), Qt::AlignLeft, cap).height());
            lineHeight = std::max(lineHeight, oneLine);
            if (one <= limit) {
                w = std::max(w, one);
            } else {
                QRect r = fm.boundingRect(QRect(0, 0, limit, 1000), Qt::TextWordWrap | Qt::AlignHCenter, cap);
                w = std::max(w, r.width());
                n = std::clamp((r.height() + oneLine / 2) / oneLine, 1, 2);
            }
        }
        btn->setProperty("elCaptionLines", n);
        btn->setIconSize(cap.isEmpty() ? toolBarPictureSquare() : pic);
        lines = std::max(lines, n);
        // 4 px each side; a two-line caption 8 px, so neighboring two-line captions don't run together
        widths.append({btn, w + (n >= 2 ? 16 : 8)});
    }
    toolButtonHeight_ = 3 + pic.height() + 2 + lineHeight * lines + 5;
    for (auto [btn, w] : widths) {
        btn->setProperty("elCaptionLineHeight", lineHeight);
        btn->resize(w, toolButtonHeight_);
    }
    // The tool bar is as tall as its buttons, and the CPU filter's row under them when it's shown.
    int h = std::max(toolButtonHeight_ + 4, 52);
    if (ui_->PanelFilterCPU->isVisibleTo(ui_->PanelToolBar)) h += ui_->PanelFilterCPU->height(); // the CPU filter's row
    vcl::place(ui_->PanelToolBar, QRect(0, 0, ui_->PanelToolBar->width(), h));
    vcl::relayout(this);
    if (ui_->PanelToolBar->parentWidget() != this) vcl::relayout(ui_->PanelToolBar->parentWidget());
    vcl::relayout(ui_->PanelToolBar);
    placeToolBarButtons();
}

void MainWindow::placeToolBarButtons() {
    QWidget* bar = ui_->ToolBarButtons;
    if (!toolBarOverflowButton_) {
        toolBarOverflowButton_ = new ElButton(bar);
        toolBarOverflowButton_->setObjectName("ToolBarOverflow");
        toolBarOverflowButton_->setText(QString::fromUtf8("\u00BB"));
        toolBarOverflowButton_->setToolTip(tr("More tool bar buttons"));
        toolBarOverflowButton_->setFlat(true);
        toolBarOverflowButton_->setFocusPolicy(Qt::NoFocus);
        toolBarOverflowButton_->setStyleSheet("QPushButton { border: none; background: transparent; font-size: 16px; }"
                                 "QPushButton:hover { background: rgba(0, 120, 215, 30); }");
        connect(toolBarOverflowButton_, &QPushButton::clicked, this, &MainWindow::showToolBarOverflow);
    }
    // in the tool bar's order: buttons, separators (a line) and spaces (the room left, shared)
    struct Item { ElButton* button = nullptr; QWidget* separator = nullptr; bool space = false; };
    QList<Item> items;
    int sep = 0;
    for (const QString& t : toolOrder_) {
        if (t == "space") items.append({nullptr, nullptr, true});
        else if (t == "|") {
            if (QWidget* f = toolSeparators_.value(sep++)) items.append({nullptr, f, false});
        }
        else if (auto* b = bar->findChild<ElButton*>(t); b && onToolBar(b)) items.append({b, nullptr, false});
    }
    constexpr int sepWidth = 10;
    const int avail = bar->width(), more = 24;
    int total = 2, spaces = 0;
    for (const Item& it : items) {
        if (it.button) total += it.button->width();
        else if (it.separator) total += sepWidth;
        else ++spaces;
    }
    bool overflowing = total > avail;
    const int share = overflowing || spaces == 0 ? 0 : (avail - total) / spaces;
    int x = 2;
    bool cut = false;
    for (const Item& it : items) {
        if (it.space) {
            x += share;
            continue;
        }
        const int w = it.button ? it.button->width() : sepWidth;
        bool fits = !overflowing || (!cut && x + w + more <= avail);
        cut = cut || !fits; // the rest go too, in order
        if (it.separator) {
            it.separator->setVisible(fits);
            if (fits) {
                vcl::put(it.separator, QRect(x + sepWidth / 2 - 1, 6, 2, std::max(8, toolButtonHeight_ - 12)));
                x += sepWidth;
            }
            continue;
        }
        ElButton* b = it.button;
        if (fits && b->property("elOverflow").toBool()) {
            b->setProperty("elOverflow", false);
            b->show();
        } else if (!fits && !b->property("elOverflow").toBool()) {
            b->setProperty("elOverflow", true);
            b->hide();
        }
        if (!fits) continue;
        vcl::place(b, QRect(x, 0, b->width(), toolButtonHeight_));
        x += b->width();
    }
    toolBarOverflowButton_->setVisible(overflowing);
    if (overflowing) {
        vcl::place(toolBarOverflowButton_, QRect(x, 0, more, toolButtonHeight_));
        toolBarOverflowButton_->raise();
    }
}

// The tool bar's buttons in their order ([ToolBar] GamesFilters_Buttons), not the » one
QList<ElButton*> MainWindow::toolBarButtons() const {
    QList<ElButton*> out;
    for (ElButton* b : ui_->ToolBarButtons->findChildren<ElButton*>())
        if (b->objectName() != "ToolBarOverflow" && b->objectName() != "ButtonGuide" && b->objectName() != "ButtonMameProblems")
            out << b;
    return out;
}

// The » button: the buttons that don't fit, as a menu.
void MainWindow::showToolBarOverflow() {
    QMenu menu(this);
    for (ElButton* b : ui_->ToolBarButtons->findChildren<ElButton*>()) {
        if (!b->property("elOverflow").toBool()) continue;
        QString text = b->caption().isEmpty() ? b->toolTip().section('\n', 0, 0) : b->caption();
        QAction* a = menu.addAction(b->icon(), text);
        a->setEnabled(b->isEnabled());
        a->setToolTip(b->toolTip());
        auto* sub = qobject_cast<QMenu*>(b->property("elMenu").value<QObject*>());
        connect(a, &QAction::triggered, this, [b, sub] {
            if (sub) QTimer::singleShot(0, sub, [sub] { sub->exec(QCursor::pos()); });
            else b->click();
        });
    }
    menu.exec(toolBarOverflowButton_->mapToGlobal(QPoint(0, toolBarOverflowButton_->height())));
}

// Menu Options > Games List > Tool Bar Buttons > Icon Size: [ToolBar] GamesFilters_IconSize.
void MainWindow::setToolBarIconSize(int size) {
    fe_.ini().writeInteger("ToolBar", "GamesFilters_IconSize", size);
    toolIconSize_ = size == LargeToolBarIcons ? QSize(68, 68) : size == SmallToolBarIcons ? QSize(30, 24) : QSize(48, 48);
    for (ElButton* b : ui_->ToolBarButtons->findChildren<ElButton*>())
        if (b->property("elIconFile").isValid())
            setToolBarIcon(b, b->property("elIconFile").toString(), b->property("elIconFilters").toBool(),
                           b->property("elIconOverlay").toInt());
    updateProblemsIcon(); // (gray once seen)
    setSearchBarIcons();
    layoutToolBar();
    layoutSearchPanel();
}

// The frames of the tool bar's and the search bar's buttons: dark in Night Mode, in the night
// profile's button colors
ToolBarIcons::Tile MainWindow::toolBarTile() const {
    if (!nightOn_) return {};
    return ToolBarIcons::Tile::dark(LightMode::qc(nightSettings_.buttonTop), LightMode::qc(nightSettings_.buttonBottom));
}

// Night Mode turned on or off, or its colors changed
void MainWindow::updateTileIcons() {
    setSearchBarIcons();
    for (auto* b : ui_->ToolBarButtons->findChildren<ElButton*>())
        if (const QString file = b->property("elIconFile").toString(); !file.isEmpty())
            b->setIcon(toolBarIcon(file, b->property("elIconFilters").toBool(), b->property("elIconOverlay").toInt()));
    updateProblemsIcon(); // (gray once seen)
}

// The search bar's buttons (search, controls, reset, settings): framed like the tool bar's pictures
// ([ToolBar] FramedIcons), a size up so they sit level with the text box, or the original's icons.
void MainWindow::setSearchBarIcons() {
    const bool small = fe_.ini().readBool("ListFilter", "SearchBarUseSmallIcons", false);
    const ToolBarIcons::Tile tile = toolBarTile();
    for (auto [b, file] : {std::pair{ui_->ButtonFilterTitleApply_ToolBar, "search.ico"},
                           std::pair{ui_->ButtonFilterControls_ToolBar, "interface_classic.ico"},
                           std::pair{ui_->ButtonFilterTitleReset_ToolBar, "refresh.ico"},
                           std::pair{ui_->ButtonFilterTitleSettings_ToolBar, "settings.ico"}}) {
        QIcon ic = ToolBarIcons::framed() ? ToolBarIcons::make(fe_.mainIcon(file), {}, searchIconSize(small), false, true, tile)
                                          : resourceIcon(file, false);
        for (const QSize& sz : ic.availableSizes()) ic.addPixmap(ic.pixmap(sz), QIcon::Disabled);
        b->setIcon(ic);
    }
}

QSize MainWindow::searchIconSize(bool small) const {
    if (ToolBarIcons::framed()) return small ? QSize(16, 16) : QSize(30, 30);
    return small ? QSize(16, 16) : QSize(24, 24);
}

// FilterSearchBarAdjustPanelControls: the search panel for the tool bar's icon size. With the
// small tool bar (30x24) the text box moves up beside its label, which shows only with "Show
// Filter Labels in Small Tool Bar"; "Use Small Icons" makes its buttons 16x16.
void MainWindow::layoutSearchPanel() {
    const int sizeIdx = fe_.ini().readInteger("ToolBar", "GamesFilters_IconSize", MediumToolBarIcons);
    const bool smallIcons = fe_.ini().readBool("ListFilter", "SearchBarUseSmallIcons", false);
    const bool labels = fe_.ini().readBool("ListFilter", "SearchBarBarShowFilterLabels", true);
    QLabel* label = ui_->LabelSearchGamesBy_ToolBar;
    QLineEdit* ed = ui_->FilterGameTitle_ToolBar;
    label->setVisible(sizeIdx != 2 || labels);
    const int labelTop = sizeIdx == 0 ? 16 : sizeIdx == 2 ? 8 : 6;
    vcl::place(label, QRect(8, labelTop, label->sizeHint().width(), label->height()));
    int edLeft = 8;
    if (sizeIdx == 2 && labels) edLeft = vcl::logical(label).right() + 4;
    // Framed, the buttons are a size up and the text box is as tall as they are, level with them.
    const bool framed = ToolBarIcons::framed();
    const int w = framed ? (smallIcons ? 22 : 34) : (smallIcons ? 22 : 26);
    const int edH = framed ? std::min(w, 30) : 24, edTop = sizeIdx == 2 ? 3 : labelTop + 16;
    vcl::place(ed, QRect(edLeft, edTop, 189, edH));
    // the buttons after the text box (MoveButton), centered on it
    const int top = framed ? edTop - (w - edH) / 2 : edTop + (smallIcons ? 1 : -1);
    int x = vcl::logical(ed).right() + 4;
    for (QPushButton* b : {(QPushButton*)ui_->ButtonFilterTitleApply_ToolBar, (QPushButton*)ui_->ButtonFilterControls_ToolBar,
                           (QPushButton*)ui_->ButtonFilterTitleReset_ToolBar, (QPushButton*)ui_->ButtonFilterTitleSettings_ToolBar}) {
        b->setIconSize(searchIconSize(smallIcons));
        vcl::place(b, QRect(x, top, w, framed ? w : w + 1));
        x += w + (framed ? 2 : 1);
    }
    QWidget* panel = ui_->PanelSearchGames_ToolBar;
    vcl::place(panel, QRect(vcl::logical(panel).x(), panel->y(), x + 7, panel->height()));
    if (panel->parentWidget()) vcl::relayout(panel->parentWidget());
    placeToolBarButtons();
}

// ---------------------------------------------------------------- toolbar

void MainWindow::setupToolBar() {
    // IL_ToolBarButtons in ImageIndex order (TFormMain.LoadToolBarButtons): file, folder, overlay index.
    struct Ico { const char* file; bool filters; int overlay; };
    static const Ico icons[] = {
        {"EmuLoader_Orb.ico", false, -1}, {"viewmode_01_details.ico", true, 1}, {"filter5_machines.ico", true, 1},
        {"filter_systems_quick_disabled.ico", true, 1}, {"favorites.ico", true, 1}, {"arcade_filters/allgames.ico", false, 0},
        {"filter2_01_both.ico", true, 0}, {"filter3_01_listall.ico", true, 0}, {"filter4_01_all.ico", true, 0},
        {"mamu_.ico", false, 1}, {"filter_extra.ico", true, 1}, {"cdimage_cue_enabled.ico", true, 1},
        {"emu_useparameter.ico", true, 1}, {"games_mru.ico", true, 1}, {"emulators.ico", true, 1},
        {"filter_search_text.ico", true, 1}};
    // [ToolBar] FramedIcons: the pictures in the shared frame (1, the default) or as the original (0)
    ToolBarIcons::setFramed(fe_.ini().readBool("ToolBar", "FramedIcons", true));
    // [ToolBar] GamesFilters_IconSize: 0 -> 68x68, 1 -> 48x48 (default, as in the original), 2 -> 30x24
    int sizeIdx = fe_.ini().readInteger("ToolBar", "GamesFilters_IconSize", MediumToolBarIcons);
    toolIconSize_ = sizeIdx == 0 ? QSize(68, 68) : sizeIdx == 2 ? QSize(30, 24) : QSize(48, 48);
    // [ToolBar] GamesFilters_Buttons: one 0/1 per button in tool bar order, then the search panel.
    QString vis = fe_.ini().readString("ToolBar", "GamesFilters_Buttons");
    const QList<ElButton*> buttons = ui_->ToolBarButtons->findChildren<ElButton*>();
    for (int i = 0; i < buttons.size(); ++i) {
        ElButton* b = buttons[i];
        int idx = b->property("vclImageIndex").isValid() ? b->property("vclImageIndex").toInt() : -1;
        b->setToolTip(b->toolTip().isEmpty() ? b->text() : b->toolTip());
        b->setProperty("elDesignText", b->text()); // "Games Filters-MAME and Arcade" (Customize Tool Bar)
        b->setText({});
        b->setFlat(true);
        // As TToolBar's buttons, they don't take the focus: a button that loses it isn't drawn
        // pressed any more (QAbstractButton::focusOutEvent), which the Misc and Favorites
        // buttons use to show they're on.
        b->setFocusPolicy(Qt::NoFocus);
        b->setStyleSheet("QPushButton { border: none; background: transparent; }"
                         "QPushButton:hover { background: rgba(0, 120, 215, 30); }"
                         "QPushButton:pressed, QPushButton:checked { background: rgba(0, 120, 215, 60); }");
        if (idx >= 0 && idx < int(std::size(icons))) {
            setToolBarIcon(b, icons[idx].file, icons[idx].filters, icons[idx].overlay);
            b->setProperty("elOverlay", icons[idx].overlay);
        }
        if (i < vis.size()) b->setVisible(vis[i] == '1');
        b->setProperty("elShown", i >= vis.size() || vis[i] == '1'); // [ToolBar] GamesFilters_Buttons
        if (b == ui_->ButtonGameFilterFavorites) {
            // ButtonGameFilterFavoritesMouseUp: left click toggles the favorites list,
            // right click opens the favorites menu.
            connect(b, &QPushButton::clicked, this, [this] {
                if (QAction* a = menus_.action("PopupEnableFavorites")) a->trigger();
            });
            b->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(b, &QWidget::customContextMenuRequested, this, [this, b] {
                if (QMenu* m = menus_.menu("PopupFavorites")) m->exec(b->mapToGlobal(QPoint(8, b->height())));
            });
            auto* toggle = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_F3), this); // Ctrl+F3 toggle ON/OFF
            connect(toggle, &QShortcut::activated, b, &QPushButton::click);
            continue;
        }
        if (b == ui_->ButtonGameFilterMachineTypeSystemsMulti) {
            connect(b, &QPushButton::clicked, this, &MainWindow::openMachineFilter);
            continue;
        }
        if (b == ui_->ButtonExtraFilters) {
            connect(b, &QPushButton::clicked, this, [this] { openMiscFilters(); });
            continue;
        }
        if (b == ui_->ButtonArcadeGamesFilters) {
            b->setProperty("elBaseTip", b->toolTip().section('\n', 0, 0));
            connect(b, &QPushButton::clicked, this, &MainWindow::openGamesFilters);
            continue;
        }
        if (b == ui_->ButtonMAMu_Icons) {
            // MAMu_ is the name of the icon set, which reads like a typo to anyone who doesn't know
            // it: the tooltip says what it is.
            b->setToolTip(tr("MAMu_ Icons: the game icons of the MAMu_ icon set, in the games list.\n"
                             "Click to turn them on or off; right-click for more options."));
            // left click turns MAMu_ icons on or off, right click opens their menu (PopupMAMu_Icons)
            connect(b, &QPushButton::clicked, this, [this] {
                if (QAction* a = menus_.action("PopupEnableMAMu_Icons")) a->trigger();
            });
            b->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(b, &QWidget::customContextMenuRequested, this, [this, b] {
                if (QMenu* m = menus_.menu("PopupMAMu_Icons")) m->exec(b->mapToGlobal(QPoint(8, b->height())));
            });
            continue;
        }
        if (b == ui_->ButtonGamesMRU) {
            connect(b, &QPushButton::clicked, this, &MainWindow::showLastPlayed);
            continue;
        }
        if (b == ui_->ButtonCustomEmuParameterToUse) {
            // The original's "Emulator Parameters To Use" was for other emulators: here it opens the
            // selected game's custom parameters (as the games list menu's Set Game Parameters).
            b->setProperty("elDesignText", tr("Custom Parameters-Selected Game"));
            b->setToolTip(tr("Custom parameters for the selected game"));
            connect(b, &QPushButton::clicked, this, &MainWindow::customParametersButton);
            continue;
        }
        QString menu = b->property("vclDropdownMenu").toString();
        if (QMenu* m = menus_.menu(menu)) {
            b->setProperty("elMenu", QVariant::fromValue<QObject*>(m)); // for the » menu
            connect(b, &QPushButton::clicked, this, [b, m] { m->exec(b->mapToGlobal(QPoint(0, b->height()))); });
        } else {
            // Not ported yet: keep the original look (no grayed-out icon), but do nothing.
            QIcon ic = b->icon();
            for (const QSize& sz : ic.availableSizes()) ic.addPixmap(ic.pixmap(sz), QIcon::Disabled);
            b->setIcon(ic);
            b->setEnabled(false);
            b->setToolTip(tr("%1 (not ported to the C++ version yet)").arg(b->toolTip()));
        }
    }
    if (!vis.isEmpty() && vis.endsWith('0')) ui_->PanelSearchGames_ToolBar->hide();
    setupGuideButton();
    setupProblemsButton();
    setupCpuFilter();
    loadToolOrder(); // [EmuLoaderRL] ToolBarOrder: the buttons' order, separators and spaces
    ui_->ToolBarButtons->installEventFilter(this); // a narrower window moves buttons into the » menu
    // Menu Options > Games List > Tool Bar Buttons > Icon Size
    auto* sizes = new QActionGroup(this);
    const char* sizeMenus[] = {"MenuToolBarIconSizeExtraLarge", "MenuToolBarIconSizeLarge", "MenuToolBarIconSizeSmall"};
    for (int i = 0; i < 3; ++i)
        if (QAction* a = menus_.action(sizeMenus[i])) {
            a->setCheckable(true);
            a->setChecked(i == sizeIdx);
            sizes->addAction(a);
            menus_.on(sizeMenus[i], [this, i] { setToolBarIconSize(i); });
        }
    layoutToolBar();
    // Driver status filter (ButtonGameFilterDriverStatusClick): FormArcadeFiltersDriverStatus under
    // the button.
    ui_->ButtonGameFilterDriverStatus->setEnabled(true);
    connect(ui_->ButtonGameFilterDriverStatus, &QPushButton::clicked, this, [this] {
        const char* drvIcons[] = {"filter4_01_all.ico", "filter4_02_good-imperfect.ico", "filter4_03_good.ico",
                                  "filter4_04_imperfect.ico", "filter4_05_preliminary.ico"};
        QList<QIcon> statusIcons;
        for (const char* f : drvIcons) statusIcons << resourceIcon(f);
        DriverStatusDialog dlg(filter_->driver(), filter_->driverCategory(), statusIcons, this);
        dlg.move(popupPos(ui_->ButtonGameFilterDriverStatus, dlg.size()));
        if (dlg.exec() != QDialog::Accepted) return;
        if (dlg.status() == filter_->driver() && dlg.category() == filter_->driverCategory()) return;
        rememberSelection();
        filter_->clearSearch();
        filter_->setDriverCategory(dlg.category());
        filter_->setDriver(dlg.status());
        updateFilterIcons();
        afterFilterChange();
    });

    // Search panel (PanelSearchGames_ToolBar): Enter or Apply searches, Esc clears the text,
    // Reset goes back to the tool bar filters, Settings picks the field to search.
    QLineEdit* ed = ui_->FilterGameTitle_ToolBar;
    ed->setClearButtonEnabled(false);
    ed->installEventFilter(this);
    connect(ed, &QLineEdit::returnPressed, this, &MainWindow::applySearch);
    connect(ui_->ButtonFilterTitleApply_ToolBar, &QPushButton::clicked, this, &MainWindow::applySearch);
    connect(ui_->ButtonFilterTitleReset_ToolBar, &QPushButton::clicked, this, [this] {
        ui_->FilterGameTitle_ToolBar->clear();
        rememberSelection();
        filter_->clearSearch();
        afterFilterChange();
    });
    connect(ui_->ButtonFilterTitleSettings_ToolBar, &QPushButton::clicked, this, [this] {
        if (QMenu* m = menus_.menu("PopupFilterGameTitle"))
            m->exec(ui_->ButtonFilterTitleSettings_ToolBar->mapToGlobal(QPoint(0, ui_->ButtonFilterTitleSettings_ToolBar->height())));
    });
    for (QPushButton* b : {(QPushButton*)ui_->ButtonFilterTitleApply_ToolBar, (QPushButton*)ui_->ButtonFilterControls_ToolBar,
                           (QPushButton*)ui_->ButtonFilterTitleReset_ToolBar, (QPushButton*)ui_->ButtonFilterTitleSettings_ToolBar}) {
        b->setFlat(true);
        b->setText({});
    }
    setSearchBarIcons();
    ui_->ButtonFilterTitleReset_ToolBar->setToolTip(tr("Click here to clear the search and show the tool bar filters again"));
    // Use Small Icons, Show Filter Labels in Small Tool Bar ([ListFilter]), Help
    for (auto [item, key, def] : {std::tuple{"FilterSearchBarUseSmallIcons", "SearchBarUseSmallIcons", false},
                                  std::tuple{"FilterSearchBarShowFilterLabels", "SearchBarBarShowFilterLabels", true}}) {
        if (QAction* a = menus_.action(item)) {
            a->setCheckable(true);
            a->setChecked(fe_.ini().readBool("ListFilter", key, def));
        }
        menus_.on(item, [this, menuItem = QString(item), iniKey = QString(key)] {
            QAction* a = menus_.action(menuItem);
            fe_.ini().writeInteger("ListFilter", iniKey, a && a->isChecked() ? 1 : 0);
            setSearchBarIcons(); // (the framed pictures are drawn for their size)
            layoutSearchPanel();
        });
    }
    menus_.on("FilterSearchBarHelp", [this] { searchHelp(); });
    layoutSearchPanel();
    // Controls (ButtonFilterControls_ToolBarClick): the games with a control, from a menu of
    // mame_control_type.ini's control types (PopupSearchBarControlsFilter)
    connect(ui_->ButtonFilterControls_ToolBar, &QPushButton::clicked, this, &MainWindow::showControlsFilterMenu);
    ui_->ButtonFilterControls_ToolBar->setToolTip(tr("Show the games with a control: joystick, trackball, paddle ..."));

    // Images tool bar (IL_ImagesToolBarButtons)
    const QHash<QString, QString> imgIcons = {
        {"ButtonPreviousImage", "image_prev.ico"}, {"ButtonNextImage", "image_next.ico"},
        {"ButtonPreviousCategory", "image_prev_category.ico"}, {"ButtonImageCategory", "image_01_gamesnap.ico"},
        {"ButtonNextCategory", "image_next_category.ico"}, {"ButtonPreviousLayout", "image_prev_layout.ico"},
        {"ButtonScreenshotLayouts", "img1_layout1.ico"}, {"ButtonNextLayout", "image_next_layout.ico"},
        {"ButtonVideoPreviewPlay", "video_preview.ico"}, {"ButtonInternetGameInfo", "internet_gameinfo.ico"},
        {"ButtonOpenManualPDF", "game_manual.ico"}, {"ButtonImagePanelToggle", "image_view.ico"},
        {"ButtonDocsPanelToggle", "gamedocs.ico"}};
    for (ElButton* b : ui_->ImagesToolBarButtons->findChildren<ElButton*>()) {
        b->setToolTip(b->toolTip().isEmpty() ? b->text() : b->toolTip());
        b->setText({});
        b->setFlat(true);
        b->setIconSize(QSize(24, 24));
        if (imgIcons.contains(b->objectName())) b->setIcon(resourceIcon(imgIcons.value(b->objectName()), false));
        b->setEnabled(false); // enabled as they're hooked up (setupImagePanel)
        QIcon ic = b->icon();
        // right to left the arrows point the other way, as the buttons' order does (previous
        // points right); the play button stays as it is
        static const QStringList arrows = {"ButtonPreviousImage", "ButtonNextImage", "ButtonPreviousCategory",
                                           "ButtonNextCategory", "ButtonPreviousLayout", "ButtonNextLayout"};
        if (b->isRightToLeft() && arrows.contains(b->objectName())) {
            QIcon flipped;
            for (const QSize& sz : ic.availableSizes())
                flipped.addPixmap(QPixmap::fromImage(vcl::flipped(ic.pixmap(sz).toImage(), Qt::Horizontal)));
            ic = flipped;
        }
        for (const QSize& sz : ic.availableSizes()) ic.addPixmap(ic.pixmap(sz), QIcon::Disabled);
        b->setIcon(ic);
        b->setStyleSheet("QPushButton { border: none; background: transparent; }"
                         "QPushButton:checked { background: rgba(0, 120, 215, 60); border-radius: 2px; }");
    }
    // Images tool bar: its groups, laid out again when its width changes.
    ui_->ImagesToolBarButtons->installEventFilter(this);
    layoutImageToolBar();
    // Tool bar buttons never take the focus (TToolButton / TSpeedButton), so the games list
    // keeps it and its selection bar keeps its active colors.
    for (QWidget* bar : {ui_->ToolBarButtons, ui_->ImagesToolBarButtons})
        for (ElButton* b : bar->findChildren<ElButton*>()) b->setFocusPolicy(Qt::NoFocus);
    updateFilterIcons();
}

void MainWindow::updateFilterIcons() {
    static const char* haveMissIcons[] = {"filter3_01_listall.ico", "filter3_02_have.ico", "filter3_03_miss.ico",
                               "filter3_04_missroms.ico", "filter3_05_have_and_missroms.ico", "filter3_06_miss_and_missroms.ico"};
    static const char* parentCloneIcons[] = {"filter2_01_both.ico", "filter2_02_parent.ico", "filter2_03_clone.ico"};
    static const char* driverIcons[] = {"filter4_01_all.ico", "filter4_02_good-imperfect.ico", "filter4_03_good.ico",
                               "filter4_04_imperfect.ico", "filter4_05_preliminary.ico"};
    // (one picture per value: the filter keeps its values inside these)
    static_assert(std::size(haveMissIcons) == GamesFilter::HaveMissCount && std::size(parentCloneIcons) == GamesFilter::ParentCloneCount &&
                      std::size(driverIcons) == GamesFilter::DriverCount,
                  "a picture for each filter value");
    setToolBarIcon(ui_->ButtonGameFilterHaveMiss, haveMissIcons[filter_->haveMiss()], true, 0);
    setToolBarIcon(ui_->ButtonGameFilterParentClone, parentCloneIcons[filter_->parentClone()], true, 0);
    setToolBarIcon(ui_->ButtonGameFilterDriverStatus, driverIcons[filter_->driver()], true, 0);
    { // and the check marks in their menus (at the start, the filters are the ones saved)
        static const char* haveMissMenus[] = {"PopupShowHaveMiss", "PopupShowHave", "PopupShowMiss", "PopupShowMissROMs",
                                              "PopupShowHaveAndMissROMs", "PopupShowMissAndMissROMs"};
        static const char* parentCloneMenus[] = {"PopupShowParentClone", "PopupShowParent", "PopupShowClone"};
        static_assert(std::size(haveMissMenus) == GamesFilter::HaveMissCount && std::size(parentCloneMenus) == GamesFilter::ParentCloneCount);
        for (const char* item : {haveMissMenus[filter_->haveMiss()], parentCloneMenus[filter_->parentClone()]})
            if (QAction* a = menus_.action(item)) a->setChecked(true);
    }
    { // SetMainToolBarIcon(ButtonArcadeGamesFilters): the filter's picture (no_icon.ico if it has none)
        QString name = filter_->arcadeFilter();
        QString file = "arcade_filters/" + name + ".ico";
        if (!QFileInfo::exists(fe_.resourcesFolder() + "main_icons/" + file)) file = "arcade_filters/no_icon.ico";
        setToolBarIcon(ui_->ButtonArcadeGamesFilters, file, false, 0);
        if (!QFileInfo::exists(fe_.resourcesFolder() + "main_icons/arcade_filters/" + name + ".ico"))
            ui_->ButtonArcadeGamesFilters->setCaption(name);
        ui_->ButtonArcadeGamesFilters->setToolTip(ui_->ButtonArcadeGamesFilters->property("elBaseTip").toString() +
                                                  "\n -> " + arcadeFilterTitle(name));
    }
    // pressed while in use (New for Misc). The buttons are checkable (the original's speed buttons:
    // a click checks them), so their checked state follows too, or they'd look pressed when not.
    auto pressed = [](QAbstractButton* b, bool on) {
        b->setDown(on);
        if (b->isCheckable()) b->setChecked(on);
    };
    pressed(ui_->ButtonExtraFilters, !filter_->miscFilters().isDefault());
    if (toolButtonHeight_) layoutToolBar(); // a caption may have changed its width
    pressed(ui_->ButtonGameFilterFavorites, filter_->favoritesOnly());
}

} // namespace eld
