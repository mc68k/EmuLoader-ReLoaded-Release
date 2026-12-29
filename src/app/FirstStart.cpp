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

void askUpdateCheck(Frontend& fe) {
    WinIni& ini = fe.ini();
    if (ini.readBool("EmuLoaderRL", "UpdateCheckAsked", false) || !ini.readBool("EmuLoaderRL", "CheckForUpdates", true)) return;
    const QStringList text{
        "<b>" + QCoreApplication::translate("main", "Check for updates once a week?") + "</b>",
        QCoreApplication::translate("main", "EmuLoader ReLoaded can ask GitHub once a week, a few seconds after it starts, "
                                            "whether there's a newer version."),
        QCoreApplication::translate("main", "<b>What is sent:</b> the version you have and, to get a newer version's release "
                                            "notes, your language. GitHub also sees your IP address, as any website does. "
                                            "Nothing about your games or files is sent."),
        QCoreApplication::translate("main", "<b>What it's for:</b> only to tell you about a newer version. No update is "
                                            "installed unless you choose it."),
        QCoreApplication::translate("main", "You can change this at any time in Settings > General."),
        "<a href=\"https://github.com/mc68k/EmuLoader-ReLoaded-Release/blob/main/PRIVACY.md\">" +
            QCoreApplication::translate("main", "Privacy Policy") + "</a>"};
    QMessageBox box(QMessageBox::Question, QStringLiteral(EL_PRODUCT_NAME), "<p>" + text.join("</p><p>") + "</p>",
                    QMessageBox::Yes | QMessageBox::No);
    box.setTextFormat(Qt::RichText);
    box.setTextInteractionFlags(Qt::TextBrowserInteraction); // (the link)
    box.setDefaultButton(QMessageBox::Yes);
    box.setEscapeButton(QMessageBox::No); // (closed without an answer: nothing is sent)
    const bool yes = box.exec() == QMessageBox::Yes;
    ini.writeInteger("EmuLoaderRL", "CheckForUpdates", yes ? 1 : 0);
    ini.writeInteger("EmuLoaderRL", "UpdateCheckAsked", 1);
    fe.saveIni();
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
