// MainWindow: the user guide (F1, the Guide button, Help > EmuLoader ReLoaded User Guide), opened
// in EmuLoader's language or the one chosen in Guide Language, on the Guide button's menu ([EmuLoaderRL]
// GuideLanguage: "" EmuLoader's, "English", or a guide's code). See GuideText.h.
#include "DiagnosticLog.h"
#include "GuideText.h"
#include "Language.h"
#include "MainWindow.h"
#include "TextFile.h"

#include <QApplication>
#include <QCheckBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QListWidget>
#include <QPointer>
#include <QProgressDialog>
#include <QStyle>
#include <QThreadPool>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <atomic>
#include <memory>

namespace eld {

namespace {
const char kSection[] = "EmuLoaderRL", kKey[] = "GuideLanguage";
}

QStringList MainWindow::langFolders() const {
    return {QDir(programFolder()).filePath("lang"), QDir(fe_.dataDir()).filePath("lang")};
}

void MainWindow::showGuidePage(const QString& page, const QString& anchor) {
    QUrl url = QUrl::fromLocalFile(page);
    url.setFragment(anchor);
    QDesktopServices::openUrl(url);
}

void MainWindow::openGuide(const QString& anchor) {
    if (guidePictures_) return; // (F1 again while it's on its way)
    // next to the program, else in the data folder's docs
    QString english = QDir(programFolder()).filePath("EmuLoader-ReLoaded-Guide.html");
    if (!QFileInfo::exists(english)) english = QDir(fe_.dataDir()).filePath("docs/EmuLoader-ReLoaded-Guide.html");
    if (!QFileInfo::exists(english)) return;
    const QString chosen = fe_.ini().readString(kSection, kKey);
    const GuideText::Guide guide =
        GuideText::forLanguage(GuideText::available(langFolders()), chosen.isEmpty() ? installedLanguage() : chosen);
    if (guide.code.isEmpty()) return showGuidePage(english, anchor);

    const QString folder = QDir(fe_.userDir()).filePath("guide/" + guide.code);
    const QString pack = QDir(programFolder()).filePath("guide-pictures.7z");
    auto open = [this, english, guide, folder, anchor] {
        QString why;
        const QString page = GuideText::write(english, guide, folder, &why);
        if (page.isEmpty()) DiagnosticLog::write("guide", "The guide in " + guide.code + " can't be made: " + why);
        showGuidePage(page.isEmpty() ? english : page, anchor);
    };
    if (GuideText::havePictures(pack, folder)) return open();

    // the first time in this language: its pictures are unpacked (a few seconds), on another thread
    guidePictures_ = true;
    QWidget* over = QApplication::activeModalWidget();
    auto* busy = new QProgressDialog(tr("Getting the guide's pictures ready..."), tr("Cancel"), 0, 0, over ? over : this);
    busy->setObjectName("GuidePictures");
    busy->setWindowTitle(tr("EmuLoader ReLoaded User Guide"));
    busy->setWindowModality(Qt::WindowModal);
    busy->setMinimumDuration(300);
    busy->setAutoClose(false);
    busy->setAutoReset(false);
    auto stop = std::make_shared<std::atomic_bool>(false);
    connect(busy, &QProgressDialog::canceled, this, [stop] { *stop = true; });
    QPointer<QProgressDialog> shown(busy);
    QPointer<MainWindow> self(this);
    QThreadPool::globalInstance()->start([=] {
        QString why;
        auto last = std::make_shared<int>(-1);
        const bool ok = GuideText::unpackPictures(pack, guide.code, folder, &why, [=](int done, int total) {
            if (done != *last) {
                *last = done;
                QMetaObject::invokeMethod(qApp, [shown, done, total] {
                    if (!shown) return;
                    shown->setMaximum(total);
                    shown->setValue(done);
                }, Qt::QueuedConnection);
            }
            return !*stop;
        });
        QMetaObject::invokeMethod(qApp, [=] {
            if (shown) shown->deleteLater();
            if (!self) return;
            self->guidePictures_ = false;
            if (!ok && !why.isEmpty()) DiagnosticLog::write("guide", "The guide's pictures in " + guide.code + ": " + why);
            if (!*stop) open(); // (with the English pictures when these couldn't be unpacked)
        }, Qt::QueuedConnection);
    });
}

// Guide Language (the Guide button's menu): every language the guide is in, all in view. OK opens
// the guide in the one chosen.
void MainWindow::chooseGuideLanguage() {
    const QString chosen = fe_.ini().readString(kSection, kKey);
    const QList<GuideText::Guide> guides = GuideText::available(langFolders());
    // the guide EmuLoader's language gives ("English" when there's none)
    QString own = GuideText::forLanguage(guides, installedLanguage()).code;
    if (own.isEmpty()) own = "English";

    QDialog dlg(this);
    dlg.setObjectName("GuideLanguage");
    dlg.setWindowTitle(tr("Guide Language"));
    auto* lay = new QVBoxLayout(&dlg);
    auto* same = new QCheckBox(tr("Use EmuLoader ReLoaded's Language"));
    same->setObjectName("GuideLanguageSame");
    lay->addWidget(same);
    auto* list = new QListWidget;
    list->setObjectName("GuideLanguageList");
    list->setFlow(QListView::TopToBottom); // in columns
    list->setWrapping(true);
    list->setResizeMode(QListView::Adjust);
    list->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    auto add = [list](const QString& name, const QString& code) {
        auto* it = new QListWidgetItem(name, list);
        it->setData(Qt::UserRole, code);
    };
    add("English", "English");
    for (bool en : {true, false}) // (English (UK) with it)
        for (const GuideText::Guide& g : guides)
            if (g.code.startsWith("en") == en) add(g.name, g.code);
    int w = 0, h = 0;
    for (int i = 0; i < list->count(); ++i) {
        w = std::max(w, list->sizeHintForIndex(list->model()->index(i, 0)).width());
        h = std::max(h, list->sizeHintForIndex(list->model()->index(i, 0)).height());
    }
    const QSize cell(w + 24, h + 6);
    for (int i = 0; i < list->count(); ++i) list->item(i)->setSizeHint(cell);
    const int rows = (list->count() + 2) / 3; // three columns
    // (with room for the scroll bar: Qt keeps it free when it makes the columns)
    list->setMinimumSize(cell.width() * 3 + 2 * list->frameWidth() + 4,
                         cell.height() * rows + 2 * list->frameWidth() + 4 + list->style()->pixelMetric(QStyle::PM_ScrollBarExtent));
    lay->addWidget(list, 1);
    auto select = [list](const QString& code) {
        for (int i = 0; i < list->count(); ++i)
            if (list->item(i)->data(Qt::UserRole).toString().compare(code, Qt::CaseInsensitive) == 0) {
                list->setCurrentRow(i);
                return true;
            }
        return false;
    };
    if (chosen.isEmpty() || !select(chosen)) { // (or that guide is gone)
        same->setChecked(true);
        select(own);
    }
    // a language picked: that one; EmuLoader's language ticked: its guide is picked
    bool following = false;
    connect(list, &QListWidget::currentRowChanged, &dlg, [&](int) {
        if (!following) same->setChecked(false);
    });
    connect(list, &QListWidget::itemClicked, &dlg, [&](QListWidgetItem*) { same->setChecked(false); });
    connect(same, &QCheckBox::toggled, &dlg, [&](bool on) {
        if (!on) return;
        following = true;
        select(own);
        following = false;
    });
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    lay->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    connect(list, &QListWidget::itemDoubleClicked, &dlg, &QDialog::accept);
    list->setFocus();
    if (dlg.exec() != QDialog::Accepted) return;
    const QListWidgetItem* it = list->currentItem();
    fe_.ini().writeString(kSection, kKey, same->isChecked() || !it ? QString() : it->data(Qt::UserRole).toString());
    fe_.saveIni();
    openGuide();
}

} // namespace eld
