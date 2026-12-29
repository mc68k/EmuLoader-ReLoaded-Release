// The picture panel: categories, layouts, the pictures of a game, the manual, and the Pictures
// and Layouts pages.
#include "MainWindow.h"
#include "Language.h"

#include "SoftwareLists.h"
#include "ElWidgets.h"
#include "TextFile.h"
#include "VclRuntime.h"
#include "ui_FormMain.h"
#include "ui_FormImageLayoutSelector.h"
#include "ImageLayouts.h"
#include "LayoutSettingsDialog.h"
#include "ui_FormImageCategorySelector.h"
#include "ImageFinder.h"
#include "SevenZip.h"
#include "SizeText.h"
#include "ZipArchive.h"
#include "ImageView.h"
#include "ToolBarIcons.h"
#include "SettingsDialog.h"
#include "ImageDeleteRenameDialog.h"
#include "ImagesManagerDialog.h"
#include "CategorySettingsDialog.h"
#include "ImagesDeleteClonesDialog.h"
#include "ui_FormImageLayoutDimensions.h"

#include <QPointer>
#include <QRegularExpression>
#include <QFrame>
#include <QMenu>
#include <QThreadPool>
#include <QDir>
#include <QLabel>
#include <QMessageBox>
#include <QShortcut>
#include <QFileInfo>
#include <QUrl>
#include <QDesktopServices>
#include <QScreen>
#include <QDialog>
#include <QStandardItemModel>
#include <QColorDialog>
#include <QScrollBar>
#include <QTimer>
#include <QActionGroup>
#include <QTreeView>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace eld {

// ------------------------------------------------------------ image panel
// Port of TFormMain.LoadScreenshot, ButtonViewImage, CycleImageCategory, CallSelectImageCategory,
// the image layouts (SetImageLayout, CycleImageLayout, CallSelectImageLayout) and the image menu.

ImageView* MainWindow::newImageView(QWidget* parent) {
    auto* v = new ImageView(parent);
    v->setScale(imageScale_);
    v->setHint(imageHint_);
    connect(v, &ImageView::contextMenuWanted, this, [this, v](const QPoint& at) {
        popupView_ = v;
        // Rename / Delete Image: a picture of the game's, not in a zip file
        bool file = !v->property("imageFile").toString().isEmpty();
        for (const char* item : {"PopupRenameCurrentImage", "PopupDeleteCurrentImage"})
            if (QAction* a = menus_.action(item)) a->setEnabled(file);
        if (QMenu* m = menus_.menu("PopupMenuImages")) m->exec(at);
    });
    v->installEventFilter(this); // Show Layout Dimensions follows the pictures' sizes
    connect(v, &ImageView::wheelStep, this, [this, v](int step, bool ctrl) {
        // Ctrl + wheel: this image's next / previous picture. The wheel alone: this image's next /
        // previous category (the layout stays: the < > buttons, F9 and Ctrl+F9 change it).
        if (ctrl) stepImage(step, panelOf(v));
        else cyclePanelCategory(panelOf(v), step > 0);
    });
    return v;
}

int MainWindow::panelOf(const ImageView* v) const {
    for (int i = 1; i <= 4; ++i)
        if (layouts_->view(i) == v) return i;
    return 0;
}

int MainWindow::panelCategory(int panel) const {
    if (layouts_->layout() == 0) return imageCategory_;
    // SetImageCategoryToDisplay: console/computer machines can have their own categories.
    const MameGame* g = currentGame();
    bool consoleComputer = useConsoleComputer_ && g && g->systemType == 1;
    const auto& categories = consoleComputer ? layoutSettings_.consoleComputer : layoutSettings_.category;
    const int index = std::clamp(panel, 1, int(categories.size())) - 1; // (panels 1 to 4, whatever is asked)
    return std::clamp(categories[index], 0, ImageFinder::Count - 1);
}

void MainWindow::forEachView(const std::function<void(ImageView*)>& f) {
    for (int i = 1; i <= 4; ++i)
        if (ImageView* v = layouts_ ? layouts_->view(i) : nullptr) f(v);
}

void MainWindow::setupImagePanel() {
    ui_->Images->hide();
    WinIni& ini = fe_.ini();
    imageScale_.stretch = ini.readBool("Images", "Stretch", true);
    imageScale_.largerOnly = ini.readBool("Images", "StretchLargerImages", false);
    imageScale_.ignoreAspect = ini.readBool("Images", "DisableAspectRatio", false);
    showParentPicture_ = ini.readBool("Images", "DisplayParent", true);
    snapWhenNoArtwork_ = ini.readBool("Images", "DisplayGameSnapWhenNoArtwork", false);
    showImages_ = ini.readBool("Images", "ShowImages", true);
    imageView_ = newImageView(ui_->PanelImage);
    layouts_ = std::make_unique<ImageLayouts>(ui_->PanelImage, imageView_);
    // ini_files\image_category.ini: background color and "enabled" per category, single color
    WinIni cat;
    cat.load(fe_.iniFilesFolder() + "image_category.ini");
    for (int i = 0; i < ImageFinder::Count; ++i) {
        const char* sec = ImageFinder::category(i).section;
        categoryBackground_[i] = cat.readInteger("Category", QString(sec) + "_bkcolor", 0);
        categoryEnabled_[i] = i == 1 || cat.readBool("Category", QString(sec) + "_enabled", true);
    }
    videoCategoryOn_ = cat.readBool("EmuLoaderRL", "Video_enabled", true);
    oneBackground_ = cat.readBool("SingleBackground", "Enabled", false);
    oneBackgroundColor_ = cat.readInteger("SingleBackground", "Color", 0);
    // ini_files\screenshot_layouts.ini [Single] image1_category (ReadSingleLayoutCategory)
    WinIni lay;
    lay.load(fe_.iniFilesFolder() + "screenshot_layouts.ini");
    imageCategory_ = std::clamp(lay.readInteger("Single", "image1_category", 1), 0, ImageFinder::Count - 1);
    imageVideo_ = lay.readBool("Single", "image1_video", false);
    if (imageVideo_) imageCategory_ = 1;
    setupImageFinder();

    // Image tool bar buttons
    auto on = [this](QPushButton* b, const QString& tip, std::function<void()> f) {
        b->setEnabled(true);
        b->setToolTip(tip);
        connect(b, &QPushButton::clicked, this, std::move(f));
    };
    on(ui_->ButtonPreviousImage, tr("Previous image of this game (F11, or Ctrl + mouse wheel up over an image)"), [this] { stepImage(-1); });
    on(ui_->ButtonNextImage, tr("Next image of this game (F12, or Ctrl + mouse wheel down over an image)"), [this] { stepImage(1); });
    on(ui_->ButtonPreviousCategory, tr("Previous image category (Ctrl+F9, or mouse wheel up over the image)"), [this] { cycleCategory(false); });
    on(ui_->ButtonNextCategory, tr("Next image category (F9, or mouse wheel down over the image)"), [this] { cycleCategory(true); });
    on(ui_->ButtonImageCategory, tr("Select the image category to show"), [this] { selectImageCategory(); });
    on(ui_->ButtonPreviousLayout, tr("Previous layout (in a multi-image layout: Ctrl+F9)"), [this] { cycleLayout(false); });
    on(ui_->ButtonNextLayout, tr("Next layout (in a multi-image layout: F9)"), [this] { cycleLayout(true); });
    on(ui_->ButtonScreenshotLayouts, tr("Select the image layout"), [this] { selectImageLayout(); });
    on(ui_->ButtonImagePanelToggle, tr("Show or hide images (F6)"), [this] {
        showImages_ = !showImages_;
        updateImage();
    });
    // Keyboard (KeyboardMouse browse mode): F6 images on/off, F9 / Ctrl+F9 category (layout),
    // F11 / F12 previous / next image.
    auto key = [this](QKeySequence k, std::function<void()> f) {
        auto* sc = new QShortcut(k, this);
        connect(sc, &QShortcut::activated, this, std::move(f));
    };
    key(Qt::Key_F6, [this] { if (QAction* a = menus_.action("MenuShowImages")) a->trigger(); });
    key(Qt::Key_F9, [this] { if (layouts_->layout() == 0) cycleCategory(true); else cycleLayout(true); });
    key(QKeySequence(Qt::CTRL | Qt::Key_F9), [this] { if (layouts_->layout() == 0) cycleCategory(false); else cycleLayout(false); });
    key(Qt::Key_F11, [this] { stepImage(-1); });
    key(Qt::Key_F12, [this] { stepImage(1); });

    // Image popup menu (PopupMenuImages)
    auto check = [this](const char* item, bool value, std::function<void(bool)> f) {
        QAction* a = menus_.action(item);
        if (!a) return;
        a->setCheckable(true);
        a->setChecked(value);
        menus_.on(item, [a, f] { f(a->isChecked()); });
    };
    auto rescale = [this] { forEachView([this](ImageView* v) { v->setScale(imageScale_); }); };
    check("PopupImageStretch", imageScale_.stretch, [this, rescale](bool v) { imageScale_.stretch = v; rescale(); });
    check("PopupImageStretchLarger", imageScale_.largerOnly, [this, rescale](bool v) { imageScale_.largerOnly = v; rescale(); });
    check("PopupImagesDisableAspectRatio", imageScale_.ignoreAspect, [this, rescale](bool v) { imageScale_.ignoreAspect = v; rescale(); });
    setupPictureShapes();
    check("PopupImageDisplayParent", showParentPicture_, [this](bool v) { showParentPicture_ = v; updateImage(); });
    check("PopupImageUseSingleBackgroundColor", oneBackground_, [this](bool v) {
        if (v) {
            QColor c = QColorDialog::getColor(ElColorBox::toQColor(oneBackgroundColor_), this, tr("Single Background Color"));
            if (c.isValid()) oneBackgroundColor_ = ElColorBox::fromQColor(c);
        }
        oneBackground_ = v;
        updateImage();
    });
    menus_.on("PopupShowFirstImage", [this] { panelPictureNumber_.fill(1); updateImage(); });
    menus_.on("PopupRenameCurrentImage", [this] { deleteRenameImage(true); });
    menus_.on("PopupDeleteCurrentImage", [this] { deleteRenameImage(false); });
    menus_.on("MenuImagesDeleteCloneGameImages", [this] { deleteCloneImages(); });
    // Menu Options > Images > Resampler: how pictures are scaled ([Images] ImageResampler, Cosine by default)
    {
        const int now = std::clamp(ini.readInteger("Images", "ImageResampler", 2), 0, 3);
        ImageView::setResampler(Resampler(now));
        const QPair<const char*, int> items[] = {{"MenuImageFilterOff", 0}, {"MenuImageFilterLinear", 1},
                                                 {"MenuImageFilterCosine", 2}, {"MenuImageFilterHermite", 3}};
        auto* group = new QActionGroup(this);
        for (const auto& item : items) {
            const char* n = item.first;
            const int v = item.second;
            QAction* a = menus_.action(n);
            if (!a) continue;
            a->setCheckable(true);
            a->setChecked(v == now);
            group->addAction(a);
            menus_.on(n, [this, v] {
                ImageView::setResampler(Resampler(v));
                fe_.ini().writeInteger("Images", "ImageResampler", v);
                forEachView([](ImageView* view) { view->update(); });
            });
        }
    }
    menus_.on("PopupImageCategorySettings", [this] { openSettings("Pictures"); });
    menus_.on("MenuImageCategorySettings", [this] { openSettings("Pictures"); });
    menus_.on("MenuImagesManager", [this] { openImagesManager(); });
    // Video previews: Shift+V is the menu item's shortcut
    menus_.on("PopupVideoPreviewPlay", [this] { toggleVideoPreview(); });
    if (QAction* play = menus_.action("PopupVideoPreviewPlay")) {
        play->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_V));
        play->setShortcutContext(Qt::WindowShortcut);
        addAction(play); // the shortcut works without opening the menu (typed in the search box, it's a V)
    }
    for (const char* n : {"PopupVideoPreviewSettings", "PopupImageVideoPreviewSettings", "MenuImageVideoPreviewSettings"})
        menus_.on(n, [this] { openSettings("Video"); });
    connect(ui_->ButtonVideoPreviewPlay, &QPushButton::clicked, this,
            [this] { if (QAction* a = menus_.action("PopupVideoPreviewPlay")) a->trigger(); });
    loadVideoPreview();
    // View Game Manual (PDF): the games list menu and the images tool bar (OpenGameManualPDF)
    menus_.on("PopupViewGameManualPDF", [this] { openManual(); });
    // Internet Game Info: the game's page in the browser (local, or the website in Preferences)
    menus_.on("PopupInternetGameInfo", [this] { openInternetGameInfo(); });
    ui_->ButtonInternetGameInfo->setCheckable(false); // the original's panel: here a page in the browser
    ui_->ButtonInternetGameInfo->setEnabled(true);
    ui_->ButtonInternetGameInfo->setToolTip(tr("Show the selected game's page in your web browser: made from your files, or a website (Settings > Game Info and Documents)"));
    connect(ui_->ButtonInternetGameInfo, &QPushButton::clicked, this, [this] { openInternetGameInfo(); });
    connect(ui_->ButtonOpenManualPDF, &QPushButton::clicked, this, [this] { openManual(); });
    findManual();
    check("PopupImageShowLayoutDimensions", false, [this](bool v) { showLayoutDimensions(v); });
    check("PopupImageShowToolBar", ini.readBool("ToolBar", "ImagesBar_Visible", true), [this](bool v) {
        ui_->PanelToolBarImages->setVisible(v);
        vcl::relayout(ui_->PanelToolBarImages->parentWidget());
    });
    ui_->PanelToolBarImages->setVisible(ini.readBool("ToolBar", "ImagesBar_Visible", true));
    // Layout splitters
    menus_.on("PopupImageCenterAllSplitters", [this] { layouts_->centerSplitters(); styleSplitters(); updateImage(); });
    check("PopupImageShowSplitterGrip", lightSettings_.imgSplitterGrip, [this](bool v) {
        lightSettings_.imgSplitterGrip = v;
        saveLook([v](LightMode& look) { look.imgSplitterGrip = v; });
        styleSplitters();
    });
    menus_.on("PopupImageLayoutSettings", [this] { openSettings("Layouts"); });
    menus_.on("PopupImageCustomizeSplitters", [this] { openSettings({}, "ImageSplittersBox"); });
    // The splitter bar's own menu: the same as the image menu's, plus Center This Splitter
    // (after the menu is gone: the layout is made again, and the splitter with it)
    menus_.on("CenterSplitter1", [this] {
        QTimer::singleShot(0, this, [this] {
            if (splitterForMenu_) layouts_->centerSplitter(splitterForMenu_);
            styleSplitters();
            updateImage();
        });
    });
    menus_.on("MenuItem11", [this] {
        QTimer::singleShot(0, this, [this] { if (QAction* a = menus_.action("PopupImageCenterAllSplitters")) a->trigger(); });
    });
    menus_.on("MenuItem13", [this] { if (QAction* a = menus_.action("PopupImageCustomizeSplitters")) a->trigger(); });
    if (QAction* a = menus_.action("PopupShowSplitterGrip")) a->setCheckable(true);
    menus_.on("PopupShowSplitterGrip", [this] { if (QAction* a = menus_.action("PopupImageShowSplitterGrip")) a->trigger(); });
    // Main menu > Images: the same settings as the image menu
    auto mirror = [this](const char* item, const char* popup) {
        QAction* a = menus_.action(item);
        QAction* b = menus_.action(popup);
        if (!a || !b) return;
        a->setCheckable(true);
        a->setChecked(b->isChecked());
        menus_.on(item, [a, b] { if (b->isChecked() != a->isChecked()) b->trigger(); });
        connect(b, &QAction::toggled, a, &QAction::setChecked);
    };
    mirror("MenuImagesEnableToolBar", "PopupImageShowToolBar");
    mirror("MenuImageUseSingleBackgroundColor", "PopupImageUseSingleBackgroundColor");
    mirror("MenuImagesCorrectProportions", "PopupImagesCorrectProportions");
    menus_.on("MenuImageLayoutSettings", [this] { openSettings("Layouts"); });
    menus_.on("MenuImageConvertSevenZip", [this] { offerSevenZipConversion(false); });
    check("MenuShowImages", showImages_, [this](bool v) {
        showImages_ = v;
        if (docsReady_) applyDocsLayout(); // with the game docs on, they fill the panel
        updateImage();
    });
    check("PopupDisplayGameSnapshotifGameArtworkNotFound", snapWhenNoArtwork_, [this](bool v) {
        snapWhenNoArtwork_ = v;
        updateImage();
    });
    updateCategoryButton();
}

void MainWindow::refreshImageFolders() {
    setupImageFinder();
    updateImage();
    if (docsOn_) { // ui.ini's historypath may have changed too
        reloadDocs();
        updateDocs();
    }
}

// The layout's title without its brackets, for the picture tool bar's button (its picture shows
// the layout): "Dual [Layout 1]" -> "Dual 1", "Quad [Layout 1 Hor]" -> "Quad 1 Hor", in any language
// that keeps the brackets around the number.
static QString shortLayoutTitle(int layout) {
    QString t = ImageLayouts::title(layout);
    static const QRegularExpression brackets(QStringLiteral("\\s*\\[[^\\]\\d]*(\\d[^\\]]*)\\]"));
    t.replace(brackets, QStringLiteral(" \\1"));
    return t.trimmed();
}

void MainWindow::updateCategoryButton() {
    const bool video = imageVideo_ && videoInPanels();
    QIcon ic = resourceIcon(video ? QStringLiteral("video_preview.ico") : QString(ImageFinder::category(imageCategory_).icon) + ".ico", false);
    for (const QSize& sz : ic.availableSizes()) ic.addPixmap(ic.pixmap(sz), QIcon::Disabled);
    ui_->ButtonImageCategory->setIcon(ic);
    // its name beside its picture, and ▾: it opens a list
    ui_->ButtonImageCategory->setText((video ? tr("Video") : ImageFinder::shortTitle(imageCategory_)) + QStringLiteral(" ") + QChar(0x25BE));
    layoutImageToolBar();
    ui_->ButtonImageCategory->setToolTip(
        tr("Image category: %1\nClick to select another").arg(video ? tr("Video") : ImageFinder::title(imageCategory_)));
}

// c: a picture category, or ImageLayouts::Video (the snapshot, with the video over it)
void MainWindow::setImageCategory(int c) {
    const bool video = c == ImageLayouts::Video;
    if (video) c = 1;
    if (c == imageCategory_ && video == imageVideo_) return;
    stopVideo(); // another category: its picture, not the video
    if (c != imageCategory_) panelPictureNumber_[0] = 1;
    imageCategory_ = c;
    imageVideo_ = video;
    updateCategoryButton();
    updateImage();
    videoPanelsChanged();
}

// CycleImageCategory: the next category that's enabled in Category Settings; Video after the
// Game Snapshot, while video previews play in the panels
int MainWindow::nextCategory(int now, bool video, bool forward) const {
    QList<int> order;
    for (int c = 0; c < ImageFinder::Count; ++c) {
        if (categoryEnabled_[c]) order << c;
        if (c == 1 && videoInPanels() && videoCategoryOn_) order << ImageLayouts::Video;
    }
    if (order.isEmpty()) return now;
    if (video && videoInPanels()) now = ImageLayouts::Video;
    const int at = std::max<int>(0, int(order.indexOf(now)));
    return order[(at + (forward ? 1 : int(order.size()) - 1)) % order.size()];
}

void MainWindow::cycleCategory(bool forward) {
    if (layouts_->layout() != 0) return; // categories are set per layout in Layout Settings
    setImageCategory(nextCategory(imageCategory_, imageVideo_, forward));
}

// The mouse wheel over a picture: that picture's next / previous category. In a multi-image layout
// the panel's category is the layout's (Settings > Layouts), saved there.
void MainWindow::cyclePanelCategory(int panel, bool forward) {
    if (layouts_->layout() == 0 || panel < 1 || panel > 4) {
        cycleCategory(forward);
        return;
    }
    const MameGame* g = currentGame();
    const bool consoleComputer = useConsoleComputer_ && g && g->systemType == 1;
    auto& cats = consoleComputer ? layoutSettings_.consoleComputer : layoutSettings_.category;
    auto& videos = consoleComputer ? layoutSettings_.videoConsoleComputer : layoutSettings_.video;
    const int next = nextCategory(cats[panel - 1], videos[panel - 1], forward);
    const bool video = next == ImageLayouts::Video;
    if ((video ? 1 : next) == cats[panel - 1] && video == videos[panel - 1]) return;
    stopVideo();
    cats[panel - 1] = video ? 1 : next;
    videos[panel - 1] = video;
    panelPictureNumber_[panel - 1] = 1;
    const QString file = fe_.iniFilesFolder() + "screenshot_layouts.ini";
    WinIni lay;
    lay.load(file);
    ImageLayouts::writeCategories(lay, layouts_->layout(), layoutSettings_);
    lay.save(file);
    updateImage();
    videoPanelsChanged();
}

// FormImageCategorySelector: under the category button (tool bar), or centered with every
// category listed (Layout Settings). Returns the chosen category, or -1.
int MainWindow::pickCategory(int current, QWidget* under) {
    QDialog dlg(this, under ? Qt::Tool : Qt::Dialog);
    Ui::FormImageCategorySelector ui;
    ui.setupUi(&dlg);
    vcl::apply(&dlg);
    vcl::useQtDocking(&dlg); // (mirrored right to left)
    dlg.setWindowTitle(tr("Image Category"));
    auto* model = new QStandardItemModel(&dlg);
    for (int i = 0; i < ImageFinder::Count; ++i) {
        if (under && !categoryEnabled_[i]) continue;
        auto* it = new QStandardItem(resourceIcon(QString(ImageFinder::category(i).icon) + ".ico", false), ImageFinder::title(i));
        it->setData(i);
        model->appendRow(it);
        if (i == 1 && ((videoInPanels() && (videoCategoryOn_ || !under)) || current == ImageLayouts::Video)) { // Video, after the Game Snapshot
            auto* v = new QStandardItem(resourceIcon("video_preview.ico", false), tr("Video"));
            v->setData(ImageLayouts::Video);
            model->appendRow(v);
        }
    }
    ui.CategoriesListView->setModel(model);
    ui.CategoriesListView->setRootIsDecorated(false);
    ui.CategoriesListView->setHeaderHidden(true);
    ui.CategoriesListView->setIconSize(QSize(32, 32));
    ui.CategoriesListView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    for (int r = 0; r < model->rowCount(); ++r)
        if (model->item(r)->data().toInt() == current) ui.CategoriesListView->setCurrentIndex(model->index(r, 0));
    connect(ui.ButtonOk, &QPushButton::clicked, &dlg, &QDialog::accept);
    connect(ui.ButtonCancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(ui.CategoriesListView, &QTreeView::doubleClicked, &dlg, &QDialog::accept);
    vcl::put(ui.LabelSystemTitle, QRect(vcl::logical(ui.LabelSystemTitle).topLeft(), ui.LabelSystemTitle->sizeHint())); // (adjustSize, the designed edge kept)
    if (under) dlg.move(popupPos(under, dlg.size()));
    if (dlg.exec() != QDialog::Accepted) return -1;
    QModelIndex i = ui.CategoriesListView->currentIndex();
    return i.isValid() ? model->itemFromIndex(i)->data().toInt() : -1;
}

void MainWindow::selectImageCategory() {
    int c = pickCategory(imageVideo_ && videoInPanels() ? ImageLayouts::Video : imageCategory_, ui_->ButtonImageCategory);
    if (c >= 0) setImageCategory(c);
}

// Under a tool bar button, kept on screen.
QPoint MainWindow::popupPos(QWidget* button, const QSize& size) const {
    QPoint at = button->mapToGlobal(QPoint(10, button->height() + 1));
    if (QScreen* scr = button->screen()) {
        QRect r = scr->availableGeometry();
        at.setX(std::clamp(at.x(), r.left(), std::max(r.left(), r.right() - size.width())));
        at.setY(std::clamp(at.y(), r.top(), std::max(r.top(), r.bottom() - size.height())));
    }
    return at;
}

void MainWindow::stepImage(int step, int onlyPanel) {
    // ButtonViewImage: each image moves to its next / previous picture, if there is one.
    const MameGame* g = currentGame();
    if (!g) return;
    QString parent = showParentPicture_ ? g->imageParent() : QString();
    bool changed = false;
    for (int i = 1; i <= 4; ++i) {
        if (!layouts_->view(i) || (onlyPanel && i != onlyPanel)) continue;
        int n = panelPictureNumber_[i - 1] + step;
        if (n < 1 || n > ImageFinder::MaxImages) continue;
        if (!imageFinder_.find(panelCategory(i), g->imageName(), parent, n).ok) continue;
        panelPictureNumber_[i - 1] = n;
        changed = true;
    }
    if (changed) updateImage();
}

void MainWindow::updateImage() {
    if (!layouts_) return;
    const MameGame* g = currentGame();
    if (g && g->key() != imageGame_) { // a new game starts at its first images
        imageGame_ = g->key();
        panelPictureNumber_.fill(1);
    }
    for (int i = 1; i <= 4; ++i)
        if (ImageView* v = layouts_->view(i)) {
            // a Video panel, for a game without a video: says so, as the pictures do
            if (g && panelShowsVideo(i) && videoGame_ == g->key()) {
                if (videoFile_.isEmpty()) showNoVideo(v);
                else showVideoWaiting(v); // (the video goes over it)
            } else {
                loadImage(v, panelCategory(i), panelPictureNumber_[i - 1], g);
            }
        }
    updateImageCounter();
}

// Why a game's picture isn't there, in a sentence; fix: a click on it should open Settings > Pictures
QString MainWindow::notFoundReason(int category, const ImageFinder::Found& f, bool* fix) const {
    const QString title = ImageFinder::title(category);
    if (f.ok) { // found, but it couldn't be read
        const QString name = f.zipped() ? QFileInfo(f.file).fileName() + QDir::separator() + f.entry : QDir::toNativeSeparators(f.file);
        // (nothing that big is a picture: it isn't loaded)
        qint64 size = -1;
        if (!f.zipped()) size = QFileInfo(f.file).size();
        else if (auto za = ZipArchive::shared(f.file)) size = za->size(f.entry);
        if (size > SevenZip::kMaxLoad)
            return tr("%1 is too large to show:").arg(name) + '\n' +
                   tr("it's %1, and files up to %2 are shown.").arg(sizeText(size), sizeText(SevenZip::kMaxLoad));
        return tr("%1 couldn't be read:").arg(name) + '\n' + tr("the file may be damaged.");
    }
    const QStringList folders = imageFinder_.folders(category);
    QStringList places;
    for (const QString& d : folders)
        if (QFileInfo(d).isDir()) places << tr("the %1 folder").arg(QDir(d).dirName());
    for (const QString& z : imageFinder_.zipFiles(category))
        if (QFileInfo(z).isFile()) places << QFileInfo(z).fileName();
    if (places.isEmpty()) {
        *fix = true;
        if (folders.isEmpty()) return tr("No folder is set for %1.").arg(title) + '\n' + tr("Click here to set one in Settings > Pictures.");
        return tr("The %1 folder isn't there:").arg(title) + '\n' + QDir::toNativeSeparators(folders.first()) + '\n' +
               tr("Click here to set it in Settings > Pictures.");
    }
    if (places.size() > 3) places = places.mid(0, 3);
    const QString where = places.size() == 1 ? places[0]
                          : places.size() == 2 ? tr("%1 or %2").arg(places[0], places[1])
                                               : tr("%1, %2 or %3").arg(places[0], places[1], places[2]);
    return tr("Not in %1.").arg(where);
}

void MainWindow::loadImage(ImageView* v, int category, int& index, const MameGame* g) {
    int bg = oneBackground_ ? oneBackgroundColor_ : categoryBackground_[category];
    v->setBackground(ElColorBox::toQColor(bg));
    const ImageCategory& cat = ImageFinder::category(category);
    QIcon icon = resourceIcon(QString(cat.icon) + ".ico", false);
    if (!showImages_) {
        v->setImage({}, false);
        v->setHintText({}, {}, {}, false);
        return;
    }
    ImageFinder::Found f;
    bool screenPicture = PictureShape::isScreen(category); // the game's screen, not a flyer
    v->setProperty("imageFile", QString());
    v->setProperty("imageZip", QString()); // (zip|entry)
    v->setProperty("imageCategory", category);
    v->setProperty("noVideo", false);
    v->setProperty("videoWaiting", false);
    if (g) {
        QString parent = showParentPicture_ ? g->imageParent() : QString();
        f = imageFinder_.find(category, g->imageName(), parent, index);
        if (!f.ok && index > 1) { index = 1; f = imageFinder_.find(category, g->imageName(), parent, 1); }
        // Game Artwork: the in-game snapshot when there's none (DisplayGameSnapWhenNoArtwork)
        if (!f.ok && category == 8 && snapWhenNoArtwork_) {
            f = imageFinder_.find(1, g->imageName(), parent, 1);
            screenPicture = true;
        }
    }
    const PictureShape shape = g && screenPicture ? pictureShape(*g) : PictureShape();
    // The image is read and decoded in the background (big flyers, zips with thousands of images,
    // network drives); only the last one asked for is shown in the panel. (The original's threads
    // could show the wrong one, hence its Disable Threaded Preview Images Loading.)
    const int gen = v->property("imageGen").toInt() + 1;
    v->setProperty("imageGen", gen);
    // the panel's picture wanted now: an older one still being read (passing games quickly) is
    // skipped, or stopped part way through a .7z's big block, rather than read for nothing first
    std::shared_ptr<std::atomic<int>>& generation = wantedPictureGeneration_[v];
    if (!generation) generation = std::make_shared<std::atomic<int>>(0);
    generation->store(gen);
    const bool hasGame = g != nullptr;
    auto show = [this, v, category, icon, index, f, hasGame, shape](const QImage& loaded) {
        QImage img = loaded;
        if (img.isNull()) {
            // why there's none: no folder set, the folder gone, not in it, or the file unreadable
            bool fix = false;
            const QString reason = hasGame ? notFoundReason(category, f, &fix) : QString();
            // the user's own picture (resources\images\img_missing\<category>.png, as the original's
            // LoadNotAvailableImg) as it is; otherwise the category's picture with the reason, drawn
            // in the user's language
            QString missing = fe_.resourcesFolder() + "images/img_missing/" + ImageFinder::category(category).missing;
            if (img.load(missing)) {
                v->setImage(img, true);
            } else {
                const ImageCategory& c = ImageFinder::category(category);
                const QIcon picture = ToolBarIcons::make(fe_.mainIcon(QString(c.icon) + ".ico"), {}, QSize(220, 188), true);
                v->setNotFound(picture, tr("No %1").arg(ImageFinder::title(category)), reason, fix);
                if (!v->property("notFoundConnected").toBool()) {
                    v->setProperty("notFoundConnected", true);
                    connect(v, &ImageView::notFoundClicked, this,
                            [this, v] { openSettings(v->property("noVideo").toBool() ? "Video" : "Pictures"); });
                }
            }
            v->setHintText(icon, ImageFinder::title(category), reason.isEmpty() ? tr("not found") : QString(reason).replace('\n', ' '), false);
            return;
        }
        const QSize shown = shape.corrected(img.size());
        v->setImage(img, false, shown);
        if (!f.zipped()) v->setProperty("imageFile", f.file);
        else v->setProperty("imageZip", f.file + '|' + f.entry);
        QString details = QString("%1x%2 (%3)").arg(img.width()).arg(img.height()).arg(f.type);
        if (index > 1) details += QString("  #%1").arg(index);
        v->setHintText(icon, ImageFinder::title(category), details, f.zipped());
    };
    if (!f.ok) {
        pendingPictureShows_.remove(v);
        show({});
        return;
    }
    // show stays here (it holds the icon and the panel); the read gets the file and its number
    pendingPictureShows_[v] = {gen, std::move(show)};
    QPointer<MainWindow> self(this);
    QPointer<ImageView> view(v);
    QThreadPool::globalInstance()->start([self, view, gen, f, generation] {
        auto stillWanted = [generation, gen] { return generation->load() == gen; };
        if (!stillWanted()) return;
        QImage img;
        img.loadFromData(ImageFinder::read(f, stillWanted));
        if (!self || !stillWanted()) return;
        QMetaObject::invokeMethod(self, [self, view, gen, img] {
            if (!self || !view) return;
            auto it = self->pendingPictureShows_.find(view.data());
            if (it == self->pendingPictureShows_.end() || it->first != gen) return; // another game was selected since
            const auto showIt = std::move(it->second);
            self->pendingPictureShows_.erase(it);
            if (view->property("imageGen").toInt() == gen) showIt(img);
        }, Qt::QueuedConnection);
    });
}

// DeleteRenameCurrentImage: the picture the menu was opened on.
void MainWindow::deleteRenameImage(bool rename) {
    const MameGame* g = currentGame();
    if (!g || !popupView_) return;
    ImageDeleteRenameDialog::Input in;
    in.file = popupView_->property("imageFile").toString();
    if (in.file.isEmpty()) return;
    in.game = *g;
    in.gameIcon = model_->icon(*g);
    in.nameLine = gameNameLine(currentGame());
    in.system = emulator_ == SystemId::HBMAME ? QStringLiteral("HBMAME") : QStringLiteral("MAME");
    int category = popupView_->property("imageCategory").toInt();
    in.categoryIcon = resourceIcon(QString(ImageFinder::category(category).icon) + ".ico", false);
    in.rename = rename;
    if (ImageDeleteRenameDialog::run(in, this)) {
        forgetImageCount();
        updateImage();
    }
}

// Menu Options > Images > Delete Images of Clone Games (MenuImagesDeleteCloneGameImagesClick)
void MainWindow::deleteCloneImages() {
    ImagesDeleteClonesDialog::Setup st;
    // the games shown (a software list game's pictures: <folder>\<list>\<name>.png)
    for (int r = 0; r < filter_->rowCount(); ++r) st.games << model_->game(filter_->mapToSource(filter_->index(r, 0)).row());
    st.finder = &imageFinder_;
    st.category = layouts_ && layouts_->layout() == 0 ? imageCategory_ : 1;
    st.system = emulator_ == SystemId::HBMAME ? QStringLiteral("HBMAME") : QStringLiteral("MAME");
    st.systemIcon = QIcon(fe_.mainIcon(emulator_ == SystemId::HBMAME ? "emu_hbmame.ico" : "emu_mame.ico"));
    st.categoryIcon = [this](int c) { return resourceIcon(QString(ImageFinder::category(c).icon) + ".ico", false); };
    st.background = [this](int c) { return ElColorBox::toQColor(oneBackground_ ? oneBackgroundColor_ : categoryBackground_[c]); };
    st.gameIcon = [this](const MameGame& g) { return model_->icon(g); };
    st.extrasIni = fe_.userFile("el_extras.ini");
    ImagesDeleteClonesDialog dlg(st, this);
    dlg.exec();
    if (dlg.changed()) {
        forgetImageCount();
        updateImage();
    }
}

// MAME Images Manager (MenuImagesManagerClick)
// The image folders (and the MAMu_ icons folders: the Images Manager's Icons category)
void MainWindow::setupImageFinder() {
    imageCountStale_ = true; // (other folders: count again)
    imageFinder_.setup(fe_.dataDir(), fe_.userDir(), fe_.mameFolder(emulator_), fe_.mameIniPath(emulator_), emulator_ == SystemId::HBMAME ? "HBMAME" : "MAME");
    imageFinder_.setIconFolders(fe_.iconFolders());
    imageFinder_.setSoftwareLists(SoftwareLists::made(softwareFolder())); // where their games' pictures may be
}

void MainWindow::openImagesManager(int category) {
    ImagesManagerDialog::Setup st;
    // the games shown (a software list game's pictures: <folder>\<list>\<name>.png, scanned with
    // Scan Software List Games), and every game: their pictures aren't invalid
    for (int r = 0; r < filter_->rowCount(); ++r) st.shown << model_->game(filter_->mapToSource(filter_->index(r, 0)).row());
    st.all = QList<MameGame>(db_.games().cbegin(), db_.games().cend());
    st.finder = &imageFinder_;
    st.category = category >= 0 ? category : layouts_ && layouts_->layout() == 0 ? imageCategory_ : 1;
    st.system = emulator_ == SystemId::HBMAME ? QStringLiteral("HBMAME") : QStringLiteral("MAME");
    st.categoryIcon = [this](int c) {
        return c == ImageFinder::Icons ? ui_->ButtonMAMu_Icons->icon() : resourceIcon(QString(ImageFinder::category(c).icon) + ".ico", false);
    };
    st.gameIcon = [this](const MameGame& g) { return model_->icon(g); };
    st.play = [this](const QString& name) {
        if (!selectGameByName(QString(name).replace('/', '\\'))) return false; // nes/smb: the game nes\smb
        runGame();
        return true;
    };
    st.extrasIni = fe_.userFile("el_extras.ini");
    st.excludeFile = fe_.userFile("arcade/el_mamu_exclude.ini");
    st.blankIcon = fe_.resourcesFolder() + "blank_icon.ico";
    setupImageFinder();
    mamu_.release(); // icons.zip can be written again (Windows can't replace an open file)
    ImagesManagerDialog dlg(st, this);
    dlg.exec();
    setupImageFinder();
    if (mamu_.options().enabled) mamu_.setFolders(fe_.iconFolders()); // icons added, deleted or zipped
    refreshIcons();
    forgetImageCount();
    updateImage(); // snapshots taken while it was open, files deleted or renamed
}

// ---------------------------------------------------------- video previews

// The selected game's manual (OpenGameManualPDF's search): the button and the menu item are
// enabled when there's one; the tooltip says where it is, or where it was looked for.
void MainWindow::findManual() {
    const MameGame* g = currentGame();
    manualFile_ = g ? fe_.gameManual(g->imageName(), g->imageParent()) : QString();
    const bool has = !manualFile_.isEmpty();
    ui_->ButtonOpenManualPDF->setEnabled(has);
    if (QAction* a = menus_.action("PopupViewGameManualPDF")) a->setEnabled(has);
    const QString tip = has ? tr("View Game Manual (PDF): %1").arg(QDir::toNativeSeparators(manualFile_))
                            : tr("No PDF manual for this game in %1").arg(QDir::toNativeSeparators(fe_.manualsFolder()));
    ui_->ButtonOpenManualPDF->setToolTip(tip);
}

void MainWindow::openManual() {
    findManual();
    if (manualFile_.isEmpty()) return;
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(manualFile_)))
        QMessageBox::warning(this, tr("View Game Manual (PDF)"),
                             onThisSystem(tr("No application opens PDF files. Choose one in Windows for the .pdf file type, then try again.\n\n%1"))
                                 .arg(QDir::toNativeSeparators(manualFile_)));
}

// Category Settings (PopupImageCategorySettingsClick)
void MainWindow::addPicturesPage(SettingsDialog& s, QVector<std::function<void()>>& after) {
    CategorySettingsDialog::Values v;
    for (int c = 0; c < ImageFinder::Count; ++c) {
        v.background[c] = categoryBackground_[c];
        v.enabled[c] = categoryEnabled_[c];
    }
    v.video = videoCategoryOn_;
    if (!videoSettings_.enabled)
        v.videoOff = tr("Video previews are turned off in Settings > Video, so the Video category is left out.");
    else if (!internalVideo())
        v.videoOff = VideoPanel::available()
                         ? tr("Videos play in another media player (Settings > Video), so the Video category is left out.")
                         : tr("EmuLoader ReLoaded's player (%1) isn't next to EmuLoader ReLoaded, so the Video category is left out.")
                               .arg(VideoPanel::libraryName());
    v.single = oneBackground_;
    v.correct = correctPictures_;
    v.singleColor = oneBackgroundColor_;
    int category = layouts_ && layouts_->layout() == 0 ? imageCategory_ : 1;
    auto* dlg = new CategorySettingsDialog(fe_, emulator_, category, v, [this](int c) {
        return resourceIcon(c == CategorySettingsDialog::kVideo ? QStringLiteral("video_preview.ico")
                                                            : QString(ImageFinder::category(c).icon) + ".ico", false);
    }, &s);
    dlg->settingsLayout();
    s.addDialog(tr("Pictures"), dlg, QString(), QString());
    after << [this, dlg] {
    if (dlg->result() != QDialog::Accepted) return;
    CategorySettingsDialog::Values values = dlg->values();
    for (int c = 0; c < ImageFinder::Count; ++c) {
        categoryBackground_[c] = values.background[c];
        categoryEnabled_[c] = c == 1 || values.enabled[c];
    }
    videoCategoryOn_ = values.video;
    if (!videoCategoryOn_ && imageVideo_) { // (Video isn't one of them any more)
        stopVideo();
        imageVideo_ = false;
    }
    if (values.correct != correctPictures_) setCorrectPictures(values.correct);
    oneBackground_ = values.single;
    oneBackgroundColor_ = values.singleColor;
    CategorySettingsDialog::save(fe_.iniFilesFolder() + "image_category.ini", values);
    if (QAction* a = menus_.action("PopupImageUseSingleBackgroundColor")) {
        QSignalBlocker b(a);
        a->setChecked(oneBackground_);
    }
    if (QAction* a = menus_.action("MenuImageUseSingleBackgroundColor")) {
        QSignalBlocker b(a);
        a->setChecked(oneBackground_);
    }
    // A hidden category can't stay the one shown (the single layout's)
    if (!categoryEnabled_[imageCategory_]) imageCategory_ = 1;
    updateCategoryButton();
    if (dlg->foldersChanged()) refreshImageFolders();
    else updateImage();
    };
}

// Show Layout Dimensions (TFormImageLayoutDimensions): a small panel over the games list with
// the layout's picture, the images panel's size and each picture's.
void MainWindow::showLayoutDimensions(bool on) {
    if (!on) {
        delete dimensionsPanel_;
        dimensionsPanel_ = nullptr;
        return;
    }
    if (!dimensionsPanel_) {
        // The form's panel goes over the games list (its Parent is GamesListView in the original).
        QWidget form;
        Ui::FormImageLayoutDimensions ui;
        ui.setupUi(&form);
        vcl::apply(&form);
        QWidget* panel = ui.PanelImageLayoutDimensions;
        panel->setParent(list_);
        panel->resize(panel->size());
        ui.PanelImageLayoutDimensLabel->setText(tr("Image Layout Dimensions"));
        ui.PanelImageLayoutDimensLabel->adjustSize();
        ui.PanelImageLayoutDimensButtonClose->setToolTip(tr("Close"));
        ui.PanelImageLayoutDimensButtonClose->setCursor(Qt::PointingHandCursor);
        ui.PanelImageLayoutDimensButtonClose->installEventFilter(this);
        ui.LabelImagesPanel->setText(tr("Images Panel:"));
        for (QLabel* l : {ui.LabelImagesPanel, ui.LabelImagesPanelDimensions}) l->setStyleSheet("color: #FF7070;"); // clrLightRed
        dimensionsPanel_ = panel;
        panel->show();
    }
    updateLayoutDimensions();
}

// UpdateImageDimensionsInfo + ImageLayoutDimensionsUpdatePos
void MainWindow::updateLayoutDimensions() {
    if (!dimensionsPanel_ || !layouts_) return;
    auto label = [this](const char* name) { return dimensionsPanel_->findChild<QLabel*>(name); };
    int layout = layouts_->layout();
    if (QLabel* p = label("ImageScrLayout")) {
        QPixmap pm(fe_.resourcesFolder() + "images/img_layouts/" + ImageLayouts::iconFile(layout) + ".png");
        p->setPixmap(pm.isNull() ? pm : pm.scaled(p->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        p->setAlignment(Qt::AlignCenter);
    }
    if (QLabel* t = label("LabelLayoutTitle")) {
        t->setText(ImageLayouts::title(layout));
        t->setAlignment(Qt::AlignCenter);
    }
    QSize panel = ui_->PanelImage->contentsRect().size();
    QLabel* pt = label("LabelImagesPanel");
    QLabel* pv = label("LabelImagesPanelDimensions");
    // As wide as the text first: a label narrower than its text is shortened with "..."
    auto fit = [](QLabel* l, const QString& text) {
        const QRect g = vcl::logical(l); // (its left edge as designed stays)
        vcl::put(l, QRect(g.topLeft(), QSize(l->fontMetrics().horizontalAdvance(text) + 4, l->height())));
        l->setText(text);
    };
    if (pt && pv) {
        fit(pt, tr("Images Panel:"));
        fit(pv, tr("%1x%2 pixels").arg(panel.width()).arg(panel.height()));
        int w = pt->width() + 6 + pv->width();
        int x = (dimensionsPanel_->width() - w) / 2;
        vcl::place(pt, QRect(x, pt->y(), pt->width(), pt->height()));
        vcl::place(pv, QRect(x + pt->width() + 6, pt->y(), pv->width(), pt->height()));
    }
    for (int i = 1; i <= 4; ++i) {
        QLabel* title = label(QString("LabelImage%1").arg(i).toLatin1());
        QLabel* value = label(QString("LabelImage%1Dimensions").arg(i).toLatin1());
        if (!title || !value) continue;
        ImageView* v = layouts_->view(i);
        bool shown = i <= ImageLayouts::imageCount(layout);
        title->setVisible(shown);
        value->setVisible(shown);
        fit(title, tr("Image %1:").arg(i));
        fit(value, v ? tr("%1x%2 pixels").arg(v->width()).arg(v->height()) : tr("Disabled"));
        vcl::place(value, QRect(vcl::logical(title).right() + 8, title->y(), value->width(), title->height()));
    }
    // Over the games list's top right corner, under its header (ImageLayoutDimensionsUpdatePos)
    int sb = list_->verticalScrollBar()->isVisible() ? list_->verticalScrollBar()->width() : 0;
    vcl::put(dimensionsPanel_, QRect(QPoint(list_->width() - dimensionsPanel_->width() - 15 - sb, list_->header()->height() + 15), dimensionsPanel_->size()));
    dimensionsPanel_->raise();
}

// ------------------------------------------------------------ image layouts

void MainWindow::loadLayoutSettings() {
    WinIni lay;
    lay.load(fe_.iniFilesFolder() + "screenshot_layouts.ini");
    useConsoleComputer_ = ImageLayouts::useConsComp(lay);
    bool any = false;
    for (int layout = 0; layout < ImageLayouts::Count; ++layout) any |= layoutEnabled_[layout] = lay.readBool(ImageLayouts::section(layout), "visible", true);
    if (!any) layoutEnabled_[0] = true; // (Settings > Layouts keeps one: Single, if a file has none)
}

void MainWindow::setImageLayout(int layout, bool saveOld) {
    QString file = fe_.iniFilesFolder() + "screenshot_layouts.ini";
    WinIni lay;
    lay.load(file);
    if (saveOld && layouts_->layout() != 0) { // UpdateScreenshotLayout of the layout being left
        layouts_->writeSizes(lay);
        lay.save(file);
    }
    layout = std::clamp(layout, 0, ImageLayouts::Count - 1);
    layoutSettings_ = ImageLayouts::read(lay, layout, ui_->PanelImage->width(), ui_->PanelImage->height());
    stopVideo(); // (its panel goes with the old layout's)
    layouts_->build(layout, layoutSettings_, [this] { return newImageView(ui_->PanelImage); });
    QTimer::singleShot(0, this, [this] { updateLayoutDimensions(); });
    styleSplitters();
    panelPictureNumber_.fill(1);
    // Category buttons only in the single image layout (SetImageCategoryButtonsVisible).
    bool single = layout == 0;
    for (QWidget* b : {(QWidget*)ui_->ButtonPreviousCategory, (QWidget*)ui_->ButtonImageCategory, (QWidget*)ui_->ButtonNextCategory})
        b->setVisible(single);
    for (const char* n : {"PopupImageCenterAllSplitters", "PopupImageShowSplitterGrip", "PopupImageCustomizeSplitters"})
        if (QAction* a = menus_.action(n)) a->setVisible(!single);
    layoutImageToolBar();
    QIcon ic = resourceIcon(ImageLayouts::iconFile(layout) + ".ico", false);
    for (const QSize& sz : ic.availableSizes()) ic.addPixmap(ic.pixmap(sz), QIcon::Disabled);
    ui_->ButtonScreenshotLayouts->setIcon(ic);
    ui_->ButtonScreenshotLayouts->setToolTip(tr("Layout -> %1 <-\nClick to select another").arg(ImageLayouts::title(layout)));
    ui_->ButtonScreenshotLayouts->setText(shortLayoutTitle(layout) + QStringLiteral(" ") + QChar(0x25BE));
    layoutImageToolBar();
    updateImage();
    videoPanelsChanged(); // a Video panel in the new layout plays
}

void MainWindow::cycleLayout(bool forward) {
    // CycleImageLayout: the next layout that's shown (Layout Settings > visible)
    int layout = layouts_->layout();
    for (int n = 0; n < ImageLayouts::Count; ++n) {
        layout = (layout + (forward ? 1 : ImageLayouts::Count - 1)) % ImageLayouts::Count;
        if (layoutEnabled_[layout]) break;
    }
    if (layout != layouts_->layout()) setImageLayout(layout, true);
}

void MainWindow::selectImageLayout() {
    // FormImageLayoutSelector, under the layout button
    QDialog dlg(this, Qt::Tool);
    Ui::FormImageLayoutSelector ui;
    ui.setupUi(&dlg);
    vcl::apply(&dlg);
    vcl::useQtDocking(&dlg); // (mirrored right to left)
    dlg.setWindowTitle(tr("Image Layout"));
    auto* model = new QStandardItemModel(&dlg);
    QString dir = fe_.resourcesFolder() + "images/img_layouts/";
    for (int layout = 0; layout < ImageLayouts::Count; ++layout) {
        if (!layoutEnabled_[layout]) continue;
        auto* it = new QStandardItem(QIcon(dir + ImageLayouts::iconFile(layout) + ".png"), ImageLayouts::title(layout));
        it->setData(layout);
        model->appendRow(it);
    }
    auto* view = ui.LayoutsListView;
    view->setModel(model);
    view->setRootIsDecorated(false);
    view->setHeaderHidden(true);
    view->setIconSize(QSize(64, 48));
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    for (int r = 0; r < model->rowCount(); ++r)
        if (model->item(r)->data().toInt() == layouts_->layout()) view->setCurrentIndex(model->index(r, 0));
    connect(ui.ButtonOk, &QPushButton::clicked, &dlg, &QDialog::accept);
    connect(ui.ButtonCancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(view, &QTreeView::doubleClicked, &dlg, &QDialog::accept);
    vcl::put(ui.LabelLayoutTitle, QRect(vcl::logical(ui.LabelLayoutTitle).topLeft(), ui.LabelLayoutTitle->sizeHint())); // (adjustSize, the designed edge kept)
    dlg.move(popupPos(ui_->ButtonScreenshotLayouts, dlg.size()));
    if (dlg.exec() != QDialog::Accepted) return;
    QModelIndex i = view->currentIndex();
    if (i.isValid() && model->itemFromIndex(i)->data().toInt() != layouts_->layout())
        setImageLayout(model->itemFromIndex(i)->data().toInt(), true);
}

// Menu Options > Images > Layout Settings
void MainWindow::addLayoutsPage(SettingsDialog& s, QVector<std::function<void()>>& after) {
    QString file = fe_.iniFilesFolder() + "screenshot_layouts.ini";
    { // the current sizes first, so the dialog doesn't overwrite them with older ones
        WinIni lay;
        lay.load(file);
        layouts_->writeSizes(lay);
        lay.writeInteger("Single", "image1_category", imageCategory_);
        lay.writeInteger("Single", "image1_video", imageVideo_ ? 1 : 0);
        lay.save(file);
    }
    auto* dlg = new LayoutSettingsDialog(file, fe_.resourcesFolder(), layouts_->layout(),
                                         [this](int cur) { return pickCategory(cur, nullptr); }, &s);
    dlg->settingsLayout();
    s.addDialog(tr("Layouts"), dlg, QString(), QString());
    after << [this, dlg, file] {
        if (dlg->result() != QDialog::Accepted) return;
        WinIni lay;
        lay.load(file);
        imageCategory_ = std::clamp(lay.readInteger("Single", "image1_category", 1), 0, ImageFinder::Count - 1);
        imageVideo_ = lay.readBool("Single", "image1_video", false);
        if (imageVideo_) imageCategory_ = 1;
        updateCategoryButton();
        loadLayoutSettings();
        // the layout selected on the tab is the one used
        const int chosen = dlg->chosen();
        setImageLayout(chosen, chosen != layouts_->layout());
    };
}

// UpdateImageLayoutSplittersStyle: Preferences page 2 "Image Splitters".
void MainWindow::styleSplitters() {
    for (ElSplitter* s : layouts_->splitters()) {
        s->setTmsStyle(lightSettings_.imgSplitterStyle, LightMode::qc(lightSettings_.imgSplitterSingle),
                       LightMode::qc(lightSettings_.imgSplitterSingleHot));
        s->setGrip(lightSettings_.imgSplitterGrip);
        // the splitter's own menu (PopupSplitters): Center This Splitter and the image menu's splitter items
        if (!s->property("elMenu").toBool()) {
            s->setProperty("elMenu", true);
            s->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(s, &QWidget::customContextMenuRequested, this, [this, s](const QPoint& p) {
                QMenu* m = menus_.menu("PopupSplitters");
                if (!m) return;
                splitterForMenu_ = s;
                if (QAction* a = menus_.action("PopupShowSplitterGrip")) a->setChecked(lightSettings_.imgSplitterGrip);
                m->exec(s->mapToGlobal(p));
            });
        }
    }
    if (QAction* a = menus_.action("PopupImageShowSplitterGrip")) a->setChecked(lightSettings_.imgSplitterGrip);
}

// The picture tool bar: three groups, each a pair of arrows around what it steps through (the
// image of the game, its category, the layout), then the video, web info and manual buttons on
// the right, and the image / documents panel toggles after them. A button that's hidden takes its
// place with it: a group whose buttons are all hidden goes, and so does a divider with nothing
// on one side. Groups that don't fit go, whole, into the » menu, last ones first. A button that
// is in the » menu is moved out of sight, not hidden, so the code that shows and hides the
// buttons (single layout, video previews, documents tabs) keeps working as it is.
void MainWindow::layoutImageToolBar() {
    QWidget* bar = ui_->ImagesToolBarButtons;
    if (!pictureBarCounter_) {
        pictureBarCounter_ = new QLabel(bar);
        pictureBarCounter_->setObjectName("ImageCounter");
        pictureBarCounter_->setAlignment(Qt::AlignCenter);
        for (QFrame*& g : pictureBarGroups_) {
            g = new QFrame(bar);
            g->setAttribute(Qt::WA_TransparentForMouseEvents);
        }
        for (QFrame*& d : pictureBarDividers_) {
            d = new QFrame(bar);
            d->setAttribute(Qt::WA_TransparentForMouseEvents);
        }
        pictureBarOverflowButton_ = new ElButton(bar);
        pictureBarOverflowButton_->setObjectName("ImageToolBarOverflow");
        pictureBarOverflowButton_->setText(QString::fromUtf8("\u00BB"));
        pictureBarOverflowButton_->setFocusPolicy(Qt::NoFocus);
        pictureBarOverflowButton_->setToolTip(tr("More picture tools"));
        connect(pictureBarOverflowButton_, &QPushButton::clicked, this, &MainWindow::showImageToolBarOverflow);
        styleImageToolBar();
    }
    const QRect barRect = vcl::logical(bar);
    const int h = barRect.height(), boxH = 30, top = (h - boxH) / 2, arrowW = 24, toolW = 30, gap = 6;
    const QPoint away(-1000, -1000);
    const bool single = layouts_ && layouts_->layout() == 0;
    struct Item { QWidget* widget; int width; };
    auto inUse = [](QWidget* widget) { return widget && !widget->isHidden(); };
    // The category and layout buttons are as wide as their longest name, and the counter as its
    // widest count, so cycling through them doesn't make the boxes grow and shrink.
    auto widest = [](QPushButton* b, const QStringList& names) {
        const QString was = b->text();
        int most = 0;
        for (const QString& n : names) {
            b->setText(n + QStringLiteral(" ") + QChar(0x25BE));
            most = std::max(most, b->sizeHint().width());
        }
        b->setText(was);
        return most;
    };
    if (!pictureBarCategoryWidth_) {
        QStringList cats{tr("Video")};
        for (int i = 0; i < ImageFinder::Count; ++i) cats << ImageFinder::shortTitle(i);
        pictureBarCategoryWidth_ = widest(ui_->ButtonImageCategory, cats);
        QStringList lays;
        for (int i = 0; i < ImageLayouts::Count; ++i) lays << shortLayoutTitle(i);
        pictureBarLayoutWidth_ = widest(ui_->ButtonScreenshotLayouts, lays);
        pictureBarCounterWidth_ = pictureBarCounter_->fontMetrics().horizontalAdvance(tr("Image %1 / %2").arg(88).arg(88)) + 14;
    }
    auto middleWidth = [this](QPushButton* b) { return b == ui_->ButtonImageCategory ? pictureBarCategoryWidth_ : pictureBarLayoutWidth_; };
    // the groups, in tool bar order
    QList<QList<Item>> groups;
    {
        QList<Item> img;
        if (inUse(ui_->ButtonPreviousImage)) img << Item{ui_->ButtonPreviousImage, arrowW};
        pictureBarCounter_->setVisible(single && (inUse(ui_->ButtonPreviousImage) || inUse(ui_->ButtonNextImage)));
        if (!pictureBarCounter_->isHidden()) img << Item{pictureBarCounter_, pictureBarCounterWidth_};
        if (inUse(ui_->ButtonNextImage)) img << Item{ui_->ButtonNextImage, arrowW};
        QList<Item> cat, lay;
        if (inUse(ui_->ButtonPreviousCategory)) cat << Item{ui_->ButtonPreviousCategory, arrowW};
        if (inUse(ui_->ButtonImageCategory)) cat << Item{ui_->ButtonImageCategory, middleWidth(ui_->ButtonImageCategory)};
        if (inUse(ui_->ButtonNextCategory)) cat << Item{ui_->ButtonNextCategory, arrowW};
        if (inUse(ui_->ButtonPreviousLayout)) lay << Item{ui_->ButtonPreviousLayout, arrowW};
        if (inUse(ui_->ButtonScreenshotLayouts)) lay << Item{ui_->ButtonScreenshotLayouts, middleWidth(ui_->ButtonScreenshotLayouts)};
        if (inUse(ui_->ButtonNextLayout)) lay << Item{ui_->ButtonNextLayout, arrowW};
        groups << img << cat << lay;
    }
    QList<Item> tools, toggles;
    for (ElButton* b : {ui_->ButtonVideoPreviewPlay, ui_->ButtonInternetGameInfo, ui_->ButtonOpenManualPDF})
        if (inUse(b)) tools << Item{b, toolW};
    for (ElButton* b : {ui_->ButtonImagePanelToggle, ui_->ButtonDocsPanelToggle})
        if (inUse(b)) toggles << Item{b, toolW};
    vcl::place(ui_->TabbedImageGameDocSeparator, QRect(away, QSize(1, 1))); // (the dividers are drawn here)
    auto width = [](const QList<Item>& items) { int total = 0; for (const Item& i : items) total += i.width; return total; };
    // what fits: whole groups, the last ones first into the » menu
    QList<QList<Item>*> order;
    for (QList<Item>& g : groups) if (!g.isEmpty()) order << &g;
    if (!tools.isEmpty()) order << &tools;
    if (!toggles.isEmpty()) order << &toggles;
    auto total = [&](int n, bool more) {
        int sum = 4;
        for (int i = 0; i < n; ++i) sum += width(*order[i]) + gap + (order[i] == &tools || order[i] == &toggles ? 9 : 0);
        return sum + (more ? toolW + gap : 0) + 4;
    };
    int fit = order.size();
    while (fit > 0 && total(fit, fit < order.size()) > barRect.width()) --fit;
    pictureBarHiddenButtons_.clear();
    for (int i = fit; i < order.size(); ++i) {
        if (!pictureBarHiddenButtons_.isEmpty()) pictureBarHiddenButtons_ << nullptr; // (a separator in the menu)
        for (const Item& it : *order[i])
            if (auto* b = qobject_cast<ElButton*>(it.widget)) pictureBarHiddenButtons_ << b;
        for (const Item& it : *order[i]) vcl::place(it.widget, QRect(away, it.widget->size()));
    }
    for (QFrame* g : pictureBarGroups_) g->hide();
    for (QFrame* d : pictureBarDividers_) d->hide();
    const QList<QList<Item>*> shown = order.mid(0, fit);
    // the groups from the left, each in its box
    int x = 4;
    for (int k = 0; k < groups.size(); ++k) {
        if (!shown.contains(&groups[k])) continue;
        const int gw = width(groups[k]);
        QFrame* box = pictureBarGroups_[k];
        vcl::place(box, QRect(x, top, gw + 2, boxH));
        box->show();
        box->lower();
        int ix = x + 1;
        for (const Item& it : groups[k]) {
            vcl::place(it.widget, QRect(ix, top + 1, it.width, boxH - 2));
            it.widget->raise();
            ix += it.width;
        }
        x += gw + 2 + gap;
    }
    // » at the far right; the panel toggles before it, the tools before them, a divider on the
    // left of each when something is there
    int rx = barRect.width() - 4;
    if (fit < order.size()) {
        rx -= toolW;
        vcl::place(pictureBarOverflowButton_, QRect(rx, top, toolW, boxH));
        pictureBarOverflowButton_->show();
        pictureBarOverflowButton_->raise();
        rx -= gap;
    } else {
        pictureBarOverflowButton_->hide();
    }
    const bool hasTools = shown.contains(&tools), hasToggles = shown.contains(&toggles);
    auto placeRight = [&](const QList<Item>& items) {
        rx -= width(items);
        int ix = rx;
        for (const Item& it : items) {
            vcl::place(it.widget, QRect(ix, top, it.width, boxH));
            it.widget->raise();
            ix += it.width;
        }
    };
    auto divider = [&](QFrame* d) {
        vcl::place(d, QRect(rx - 5, top + 5, 1, boxH - 10));
        d->show();
        rx -= 10;
    };
    if (hasToggles) {
        placeRight(toggles);
        if (hasTools || x > 4) divider(pictureBarDividers_[1]);
    }
    if (hasTools) {
        placeRight(tools);
        if (x > 4) divider(pictureBarDividers_[0]);
    }
}

// The colors of the groups, the dividers and the arrows: from the tool bar's own background, so
// they suit the light colors, the night colors and the Windows theme alike.
void MainWindow::styleImageToolBar() {
    if (!pictureBarCounter_) return; // (made by layoutImageToolBar)
    const LightMode& light = lightSettings_;
    const QColor back = light.toolBarWindowsTheme ? QColor(Qt::white) : LightMode::qc(light.toolBarBottom);
    const bool dark = back.lightness() < 110;
    const QColor box = dark ? back.lighter(135) : QColor(Qt::white);
    const QColor edge = dark ? back.lighter(190) : QColor(196, 196, 196);
    const QColor inner = dark ? back.lighter(165) : QColor(226, 226, 226);
    const QColor text = dark ? QColor(232, 232, 232) : QColor(31, 31, 31);
    const QColor dim = dark ? QColor(176, 176, 176) : QColor(95, 95, 95);
    const QColor arrow = dark ? QColor(214, 214, 214) : QColor(61, 61, 61);
    pictureBarCategoryWidth_ = pictureBarLayoutWidth_ = pictureBarCounterWidth_ = 0; // (measured again in the new style)
    for (QFrame* g : pictureBarGroups_)
        g->setStyleSheet(QString("QFrame { background: %1; border: 1px solid %2; border-radius: 6px; }").arg(box.name(), edge.name()));
    for (QFrame* d : pictureBarDividers_) d->setStyleSheet(QString("QFrame { background: %1; border: none; }").arg(edge.name()));
    pictureBarCounter_->setStyleSheet(QString("QLabel { color: %1; background: transparent; font-size: 12px; }").arg(text.name()));
    const QString hover = dark ? "rgba(255, 255, 255, 30)" : "rgba(0, 90, 200, 28)";
    const QString flat = QString("QPushButton { border: none; background: transparent; color: %1; }"
                                 "QPushButton:hover { background: %2; border-radius: 4px; }"
                                 "QPushButton:checked { background: rgba(0, 120, 215, 60); border-radius: 4px; }")
                             .arg(text.name(), hover);
    const QString middle = QString("QPushButton { border: none; border-left: 1px solid %1; border-right: 1px solid %1; "
                                   "background: transparent; color: %2; padding: 0 7px; font-size: 12px; text-align: center; }"
                                   "QPushButton:hover { background: %3; }")
                               .arg(inner.name(), text.name(), hover);
    const bool rtl = ui_->ImagesToolBarButtons->isRightToLeft();
    for (auto [b, next] : {std::pair{ui_->ButtonPreviousImage, false}, std::pair{ui_->ButtonNextImage, true},
                           std::pair{ui_->ButtonPreviousCategory, false}, std::pair{ui_->ButtonNextCategory, true},
                           std::pair{ui_->ButtonPreviousLayout, false}, std::pair{ui_->ButtonNextLayout, true}}) {
        b->setIcon(ToolBarIcons::makeChevron(next != rtl, arrow, QSize(16, 16)));
        b->setIconSize(QSize(16, 16));
        b->setStyleSheet(flat);
    }
    for (ElButton* b : {ui_->ButtonImageCategory, ui_->ButtonScreenshotLayouts}) {
        b->setIconSize(QSize(20, 20));
        b->setStyleSheet(middle);
    }
    for (ElButton* b : {ui_->ButtonVideoPreviewPlay, ui_->ButtonInternetGameInfo, ui_->ButtonOpenManualPDF,
                        ui_->ButtonImagePanelToggle, ui_->ButtonDocsPanelToggle}) {
        b->setIconSize(QSize(22, 22));
        b->setStyleSheet(flat);
    }
    pictureBarOverflowButton_->setStyleSheet(QString("QPushButton { border: 1px solid %1; border-radius: 6px; background: %2; color: %3; font-size: 16px; }"
                                        "QPushButton:hover { background: %4; }")
                                    .arg(edge.name(), box.name(), text.name(), hover));
    Q_UNUSED(dim);
    layoutImageToolBar();
}

// The counter. Counting asks the finder for picture 1, 2, 3 ... until one is missing, each a few
// file checks, so it's done once per game and category and the answer kept (imageCount_ for
// imageCountKey_): stepping through a game's pictures only changes the first number. It waits
// for the selection to settle, so holding an arrow key down in the list counts nothing; until
// then the counter says "Image". forgetImageCount where pictures may have changed.
void MainWindow::updateImageCounter() {
    if (!pictureBarCounter_) return;
    const MameGame* g = currentGame();
    QString key;
    if (g && layouts_ && layouts_->layout() == 0 && !(imageVideo_ && videoInPanels()))
        key = QString::number(panelCategory(1)) + '|' + g->imageName() + '|' + (showParentPicture_ ? g->imageParent() : QString());
    if (key != imageCountKey_) {
        imageCountKey_ = key;
        imageCount_ = -1;
        imageCountStale_ = false;
    }
    if (!imageCountTimer_) {
        imageCountTimer_ = new QTimer(this);
        imageCountTimer_->setSingleShot(true);
        imageCountTimer_->setInterval(150);
        connect(imageCountTimer_, &QTimer::timeout, this, &MainWindow::countImages);
    }
    if (key.isEmpty()) imageCountTimer_->stop();
    else if (imageCount_ < 0 || imageCountStale_) imageCountTimer_->start(); // (again from the start while the selection moves)
    const int count = std::max(0, imageCount_);
    const QString text = count ? tr("Image %1 / %2").arg(std::min(panelPictureNumber_[0], count)).arg(count) : tr("Image");
    if (pictureBarCounter_->text() != text) {
        pictureBarCounter_->setText(text);
        layoutImageToolBar();
    }
}

void MainWindow::countImages() {
    const MameGame* g = currentGame();
    if (!g || imageCountKey_.isEmpty() || (imageCount_ >= 0 && !imageCountStale_)) return;
    const QString parent = showParentPicture_ ? g->imageParent() : QString();
    int count = 0;
    while (count < ImageFinder::MaxImages && imageFinder_.find(panelCategory(1), g->imageName(), parent, count + 1).ok) ++count;
    imageCount_ = count;
    imageCountStale_ = false;
    ++imageCountLookups_;
    if (pictureBarCounter_) pictureBarCounter_->setProperty("elCounted", imageCountLookups_); // (how many counts: a property of the counter)
    updateImageCounter();
}

// The count on show stays until it's counted again, so the counter doesn't blink.
void MainWindow::forgetImageCount() {
    imageCountStale_ = true;
    if (pictureBarCounter_) updateImageCounter();
}

// » : the buttons that don't fit, as a menu; each does what its button does. The category and
// layout pickers open under the » button.
void MainWindow::showImageToolBarOverflow() {
    QMenu menu(this);
    for (ElButton* b : pictureBarHiddenButtons_) {
        if (!b) { menu.addSeparator(); continue; }
        QString text = b->toolTip().section('\n', 0, 0);
        if (b == ui_->ButtonImageCategory || b == ui_->ButtonScreenshotLayouts) text = b->text().remove(QChar(0x25BE)).trimmed();
        QAction* a = menu.addAction(b->icon(), text);
        a->setEnabled(b->isEnabled());
        connect(a, &QAction::triggered, this, [this, b] {
            vcl::place(b, vcl::logical(pictureBarOverflowButton_)); // (a picker opens where its button is)
            b->click();
            layoutImageToolBar();
        });
    }
    menu.exec(pictureBarOverflowButton_->mapToGlobal(QPoint(pictureBarOverflowButton_->width() - menu.sizeHint().width(), pictureBarOverflowButton_->height())));
}

} // namespace eld
