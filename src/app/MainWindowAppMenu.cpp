// The AppImage in the desktop's applications menu (Linux): offered once, at the first start, and
// Help > Show in the Applications Menu turns it on or off. Only for the AppImage: make install and the
// distributions' packages have an entry of their own.
#include "MainWindow.h"
#include "AppMenuEntry.h"
#include "DiagnosticLog.h"
#include "FileProblem.h"
#include "TextFile.h"

#include <QAction>
#include <QDir>
#include <QFileInfo>
#include <QMenu>
#include <QMessageBox>
#include <QStandardPaths>
#include <QTimer>

namespace eld {

namespace {
QString dataHome() { return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation); }
bool sameFile(const QString& a, const QString& b) { return !a.isEmpty() && QFileInfo(a) == QFileInfo(b); }
} // namespace

// Adds the entry (says so when it can't) or takes it out; the menu item shows how it is
void MainWindow::setInAppMenu(bool on) {
    const QString image = appImageFile();
    if (image.isEmpty()) return;
    if (on) {
        const QString failed = AppMenuEntry::add(dataHome(), image, QDir(programFolder()).filePath("../.."));
        DiagnosticLog::write("lifecycle", failed.isEmpty() ? "Applications menu entry: " + image : "Applications menu entry not written: " + failed);
        if (!failed.isEmpty()) FileProblem::cantSave(this, tr("Applications Menu"), failed);
    } else if (sameFile(AppMenuEntry::program(dataHome()), image)) {
        AppMenuEntry::remove(dataHome());
        DiagnosticLog::write("lifecycle", "Applications menu entry removed");
    }
    if (QAction* a = findChild<QAction*>("MenuShowInAppMenu")) a->setChecked(sameFile(AppMenuEntry::program(dataHome()), image));
}

void MainWindow::setupAppMenu() {
    const QString image = appImageFile();
    if (image.isEmpty()) return;
    const QString there = AppMenuEntry::program(dataHome());
    if (QAction* before = menus_.action("MenuHelpViewQuickSetupGuide")) {
        auto* item = new QAction(tr("Show in the Applications Menu"), this);
        item->setObjectName("MenuShowInAppMenu");
        item->setCheckable(true);
        item->setChecked(sameFile(there, image));
        connect(item, &QAction::triggered, this, [this](bool on) { setInAppMenu(on); });
        if (auto* m = qobject_cast<QMenu*>(before->parent())) m->insertAction(before, item);
    }
    // what the entry starts is gone (the AppImage was moved, or make install's program deleted): this one
    if (!there.isEmpty() && !QFileInfo::exists(there)) {
        setInAppMenu(true);
        return;
    }
    if (sameFile(there, image) || fe_.ini().readBool("EmuLoaderRL", "AppMenuAsked", false)) return;
    QTimer::singleShot(1500, this, [this, image] {
        whenNothingShown([this, image] {
            fe_.ini().writeInteger("EmuLoaderRL", "AppMenuAsked", 1);
            fe_.saveIni();
            const QString there = AppMenuEntry::program(dataHome());
            QMessageBox box(QMessageBox::Question, tr("Applications Menu"),
                            tr("Add %1 to the applications menu?").arg(QStringLiteral("EmuLoader ReLoaded")),
                            QMessageBox::Ok | QMessageBox::Cancel, this);
            box.setObjectName("AddToAppMenu");
            QString info = tr("You can then start it from there, and it has its own icon. The menu starts this file, so leave it "
                              "where it is:\n%1").arg(image);
            if (!there.isEmpty()) info += "\n\n" + tr("This replaces the entry that's there now, which starts:\n%1").arg(there);
            box.setInformativeText(info);
            box.setDefaultButton(QMessageBox::Ok);
            if (box.exec() == QMessageBox::Ok) setInAppMenu(true);
        });
    });
}

} // namespace eld
