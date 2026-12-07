#include "FirstStart.h"

#include "EmulatorsSetupDialog.h"
#include "Frontend.h"
#include "WinIni.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>

namespace eld {

// The texts keep the "main" context (they were in main.cpp), so translations still match.
void askImportElsewhere(Frontend& fe) {
    while (true) {
        QMessageBox box(QMessageBox::Question, QStringLiteral(EL_PRODUCT_NAME),
                        QCoreApplication::translate("main",
                            "<p><b>Do you have EmuLoader, or an earlier copy of %1, installed in a different folder?</b></p>"
                            "<p>%1 can copy your settings, favorites, play history and custom parameters from it. "
                            "Its files are not changed.</p>"
                            "<p>Select its folder (the one with EmuLoader.exe or EmuLoader-ReLoaded.exe), or skip to start "
                            "fresh. This is only asked once.</p>").arg(QStringLiteral(EL_PRODUCT_NAME)));
        box.setTextFormat(Qt::RichText);
        QPushButton* select = box.addButton(QCoreApplication::translate("main", "Select Folder..."), QMessageBox::AcceptRole);
        box.addButton(QCoreApplication::translate("main", "Skip"), QMessageBox::RejectRole);
        box.setDefaultButton(select);
        box.exec();
        if (box.clickedButton() != select) break;
        QString dir = QFileDialog::getExistingDirectory(nullptr, QCoreApplication::translate("main", "Select the folder of EmuLoader or %1").arg(QStringLiteral(EL_PRODUCT_NAME)));
        if (dir.isEmpty()) continue;
        if (!Frontend::canImportFrom(dir)) {
            QMessageBox::warning(nullptr, QStringLiteral(EL_PRODUCT_NAME),
                                 QCoreApplication::translate("main", "There are no settings of EmuLoader or %1 in %2. Select the folder "
                                                                     "EmuLoader.exe or EmuLoader-ReLoaded.exe is in.")
                                     .arg(QStringLiteral(EL_PRODUCT_NAME), QDir::toNativeSeparators(dir)));
            continue;
        }
        if (!fe.importFrom(dir))
            QMessageBox::warning(nullptr, QStringLiteral(EL_PRODUCT_NAME),
                                 QCoreApplication::translate("main", "Could not save the settings in %1").arg(QDir::toNativeSeparators(fe.userDir())));
        break;
    }
    fe.saveIni(); // the settings file exists from now on: not asked again
}

QString setupHintFile(const QString& programDir) {
    return QDir(programDir).filePath("EmuLoader-ReLoaded-Setup.ini");
}

bool useSetupHint(Frontend& fe, const QString& hintFile) {
    if (!QFileInfo::exists(hintFile)) return false;
    WinIni hint;
    hint.load(hintFile);
    const QString exe = QDir::fromNativeSeparators(hint.readString("Setup", "MAME").trimmed());
    QFile::remove(hintFile);
    if (exe.isEmpty() || !QFileInfo(exe).isFile()) return false;
    // hbmame.exe (or a build named after it) is HBMAME; any other program is MAME
    const SystemId id = QFileInfo(exe).fileName().startsWith("hbmame", Qt::CaseInsensitive) ? SystemId::HBMAME : SystemId::MAME;
    if (fe.emulator(SystemId::MAME).isSet() || fe.emulator(SystemId::HBMAME).isSet()) return false;
    fe.setEmulator(id, EmulatorsSetupDialog::detect(id, QFileInfo(exe).absoluteFilePath(), {}));
    EmulatorsSetupDialog::ensureIniFiles(fe, id, {});
    fe.saveIni();
    return true;
}

} // namespace eld
