// MAME itself: its console window, Create Arcade Games List, the ROM folders, the Emulators page
// and MAME's settings windows.
#include "MainWindow.h"
#include "Plurals.h"

#include "FileProblem.h"
#include "DiagnosticLog.h"
#include "MultiSlot.h"
#include "SoftwareLists.h"
#include "MameSettingsDialog.h"
#include "TextFile.h"
#include "ui_FormMain.h"
#include "Favorites.h"
#include "EmulatorsSetupDialog.h"
#include "ProgressWindow.h"
#include "SettingsDialog.h"

#include <QApplication>
#include <QDir>
#include <QMessageBox>
#include <QProcess>
#include <QFileInfo>
#include <QDialog>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace eld {

// Preferences > Hide Command Prompt Box. A GUI program starts MAME without a console window;
// when the box isn't to be hidden MAME gets its own console, showing its messages.
// readOutput: the output is read here (-listxml), so the console stays empty, as in the
// original where it went to a file.
void commandPromptBox(QProcess* p, bool hide, bool readOutput) {
#ifdef Q_OS_WIN
    if (hide) return;
    p->setCreateProcessArgumentsModifier([readOutput](QProcess::CreateProcessArguments* a) {
        a->flags &= ~CREATE_NO_WINDOW;
        a->flags |= CREATE_NEW_CONSOLE;
        if (!readOutput) {
            a->startupInfo->dwFlags &= ~STARTF_USESTDHANDLES; // MAME writes to that console
            a->inheritHandles = FALSE;
        }
    });
#else
    Q_UNUSED(p);
    Q_UNUSED(hide);
    Q_UNUSED(readOutput);
#endif
}

// ---------------------------------------------------------- games list I/O

void MainWindow::createGamesList() {
    QString exe = fe_.emulatorFile(emulator_);
    if (exe.isEmpty() || !QFileInfo::exists(exe)) {
        QMessageBox::warning(this, tr("Create Arcade Games List"), tr("Set up %1 first (Menu Options > MAME/Arcade > Emulators Setup).").arg(Frontend::section(emulator_)));
        return;
    }
    // Progress (the original's status screen): MAME's list, the ROM folders, saving. MAME doesn't
    // say how many machines it will send, so the first step counts them as they come.
    ProgressWindow win(tr("Create Arcade Games List"), this);
    const QLocale loc;
    win.step(tr("Asking %1 for its machine list (-listxml)...").arg(Frontend::section(emulator_)));
    QProcess p;
    p.setWorkingDirectory(fe_.mameFolder(emulator_));
    commandPromptBox(&p, fe_.ini().readBool("Configuration", "HideDOSBoxEmuVersionCreateGames", true), true);
    p.start(exe, {"-listxml"});
    DiagnosticLog::write("process", "Launching: " + QDir::toNativeSeparators(exe) + " -listxml (Create Arcade Games List)");
    if (!p.waitForStarted()) {
        DiagnosticLog::write("error", "Could not start " + QDir::toNativeSeparators(exe) + ": " + p.errorString());
        win.close();
        FileProblem::cantStart(this, tr("Create Arcade Games List"), exe, p.errorString());
        return;
    }
    std::atomic<bool> cancel{false};
    ElDatabase fresh;
    QByteArray pending;
    int machines = 0;
    bool ok = fresh.fromListXml(
        [&](QString& line) {
            while (true) {
                int nl = pending.indexOf('\n');
                if (nl >= 0) {
                    line = QString::fromUtf8(pending.left(nl));
                    pending.remove(0, nl + 1);
                    return true;
                }
                if (win.canceled()) { cancel = true; p.kill(); return false; }
                if (p.state() == QProcess::NotRunning && p.bytesAvailable() == 0) {
                    if (pending.isEmpty()) return false;
                    line = QString::fromUtf8(pending);
                    pending.clear();
                    return true;
                }
                p.waitForReadyRead(100);
                pending += p.readAllStandardOutput();
                win.setProgress(machines); // keeps the window drawn while MAME is busy
            }
        },
        [&](int n) {
            machines = n;
            win.setProgress(n, trp("Found %1 machines", "Found %1 machine", n).arg(loc.toString(n)));
        },
        &cancel);
    p.waitForFinished();
    DiagnosticLog::write("process", QString("-listxml finished; exit code=%1; machines=%2; canceled=%3").arg(p.exitCode()).arg(machines).arg(cancel ? "yes" : "no"));
    if (!ok || cancel) {
        win.close();
        if (!cancel)
            QMessageBox::warning(this, tr("Create Arcade Games List"),
                                 tr("%1 didn't give a list of machines, so the games list wasn't changed.").arg(QFileInfo(exe).fileName()) + "\n\n" +
                                     tr("Check that the file set up as MAME (%1) is MAME, and run it once from a command prompt to see "
                                        "whether it reports an error.").arg(QDir::toNativeSeparators(exe)));
        return; // the current list stays as it was
    }
    win.setCancelable(false); // from here on, the new list is being put in place
    win.step(tr("Checking the ROM folders..."));
    fresh.quickScan(fe_.romFolders(emulator_));
    win.step(trp("Saving the games list (%1 machines)...", "Saving the games list (%1 machine)...", fresh.games().size())
                 .arg(loc.toString(int(fresh.games().size()))));
    fresh.description = (emulator_ == SystemId::MAME ? "MAME" : "HBMAME") + QString(" Games List");
    fresh.version = fe_.emulatorVersion(emulator_);
    if (!fresh.save(fe_.databaseFile(emulator_), fe_.statusFile(emulator_)))
        FileProblem::cantSave(this, tr("Create Arcade Games List"), fe_.databaseFile(emulator_));
    fresh.saveBiosSets(fe_.biosSetsFile(emulator_)); // BIOS choices in the game settings window
    fresh.saveSoftwareLists(fe_.softwareListsFile(emulator_));
    fresh.saveSamples(fe_.samplesFile(emulator_)); // Scan Missing Audio Samples
    fresh.saveRamSizes(fe_.gamesFolder() + Frontend::fileBase(emulator_) + "_ramsize.ini"); // MAME Settings > RAM Size
    MemoryCards::write(MemoryCards::supportFile(fe_.gamesFolder(), Frontend::fileBase(emulator_)), fresh.memoryCards);
    const QString hash = SoftwareLists::hashFolder(fe_.mameIniPath(emulator_), fe_.mameFolder(emulator_));
    // The games a multi-slot Neo-Geo MVS and ST-V take, from MAME's lists of their cartridges
    // (CreateSoftwareListXML(..., IsMultiSlot)): hash\neogeo.xml, hash\stv.xml
    for (const QString& m : {QStringLiteral("neogeo"), QStringLiteral("stv")}) {
        const QString file = MultiSlot::cartFile(fe_.gamesFolder(), Frontend::fileBase(emulator_), m);
        QFile::remove(file);
        if (const QString xml = QDir(hash).filePath(m + ".xml"); QFileInfo::exists(xml)) MultiSlot::createCartList(xml, file);
    }
    // The software list games with it, unless that's turned off ([Preferences] CreateMAMESoftwareListGames:
    // 0 off, 1 update, 2 overwrite; Create MAME Software List Games asks).
    const int softMode = fe_.ini().readInteger("Preferences", "CreateMAMESoftwareListGames", 1);
    if (softMode != 0 && QFileInfo(hash).isDir() && !softwareListNames(fresh).isEmpty()) {
        win.setCancelable(true); // the machines' list is saved: the software lists can be left for later
        makeSoftwareLists(win, softMode == 2 ? 2 : 1, fresh);
        win.setCancelable(false);
        win.step(tr("Checking the ROM folders..."));
        QVector<MameGame> games = SoftwareLists::loadAll(softwareFolder(), SoftwareLists::excluded(softwareExcludeFile()));
        scanSoftware(games);
    }
    win.step(tr("Loading the new games list..."));
    loadGamesList();
    win.close();
}

void MainWindow::rescanRoms() {
    if (db_.games().isEmpty()) return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    db_.quickScan(fe_.romFolders(emulator_));
    DiagnosticLog::write("games", "ROM folders scanned again: " + QDir::toNativeSeparators(fe_.romFolders(emulator_).join(';')));
    db_.saveStatus(fe_.statusFile(emulator_)); // the list itself (mame.el) doesn't change
    if (db_.softwareCount()) scanSoftware(db_.games());
    const QList<const MameGame*> sel = selectedGames();
    const QString current = sel.isEmpty() ? QString() : sel.first()->key();
    QByteArray layout = list_->header()->saveState();
    model_->reload();
    list_->header()->restoreState(layout);
    if (!current.isEmpty()) selectGameByName(current); // the game stays selected
    QApplication::restoreOverrideCursor();
    updateStatus();
}

// ---------------------------------------------------------------- emulator

// Menu Options > MAME/Arcade > Emulators Setup (MenuArcadeEmulatorSetupClick)
void MainWindow::addEmulatorsPage(SettingsDialog& s, QVector<std::function<void()>>& after) {
    const EmulatorInfo before = fe_.emulator(emulator_);
    EmulatorsSetupDialog::Hooks hooks;
    hooks.prepare = [this](QProcess* p) {
        commandPromptBox(p, fe_.ini().readBool("Configuration", "HideDOSBoxEmuVersionCreateGames", true), true);
    };
    hooks.openSettings = [this](SystemId id) {
        if (!QFileInfo::exists(fe_.mameIniPath(id))) {
            QMessageBox::warning(this, tr("Emulators Default Settings"),
                                 tr("There's no mame.ini, and MAME didn't make one when asked (mame -createconfig). Check that MAME "
                                    "is set up, and that its folder isn't read-only."));
            return;
        }
        MameSettingsDialog dlg(fe_, id, this);
        dlg.exec();
    };
    auto* dlg = new EmulatorsSetupDialog(fe_, emulator_, hooks, &s);
    dlg->settingsLayout();
    s.addDialog(tr("Emulators"), dlg, QString(), QString());
    after << [this, dlg, before] {
    if (dlg->result() != QDialog::Accepted) return;
    // The list shows the system with an emulator (MAME first, as at start-up).
    if (!fe_.emulator(emulator_).isSet()) {
        SystemId other = emulator_ == SystemId::MAME ? SystemId::HBMAME : SystemId::MAME;
        if (fe_.emulator(other).isSet()) {
            emulator_ = other;
            db_ = ElDatabase{};
            model_->reload();
            loadFavorites();
            loadSpecial();
            loadGamesList();
        }
    }
    const EmulatorInfo now = fe_.emulator(emulator_);
    if (!now.isSet()) return;
    if (db_.games().isEmpty())
        askCreateGamesList(true);
    else if (before.isSet() && before.build != now.build && !db_.games().isEmpty())
        ui_->StatusBar_GamesGameName->setText(
            tr("The emulator changed from %1 to %2: create the games list again to update it (Menu Options > MAME/Arcade).")
                .arg(before.build, now.build));
    refreshImageFolders();
    };
}

void MainWindow::openEmulatorSettings(const QString& reveal) {
    if (!QFileInfo::exists(fe_.mameIniPath(emulator_))) {
        QMessageBox::warning(this, tr("Emulators Default Settings"),
                             tr("There's no mame.ini yet. Set up %1 first (Menu Options > MAME/Arcade > Emulators Setup).").arg(Frontend::section(emulator_)));
        return;
    }
    MameSettingsDialog dlg(fe_, emulator_, this);
    if (!reveal.isEmpty()) dlg.reveal(reveal);
    dlg.exec();
}

void MainWindow::openCustomSettings(int level, bool remove, const std::function<void(MameGame&)>& adjust) {
    const MameGame* cur = currentGame();
    if (!cur || !QFileInfo::exists(fe_.mameIniPath(emulator_))) return;
    MameGame g = *cur;
    if (adjust) adjust(g);
    QString path = MameIniChain::path(level, fe_.chainMachine(g), fe_.mameIniPath(emulator_), fe_.iniDir(emulator_), fe_.mameBuild(emulator_));
    if (path.isEmpty()) {
        QMessageBox::information(this, tr("Custom Settings"), tr("This setting level doesn't apply to %1.").arg(g.name));
        return;
    }
    if (remove) {
        if (!QFileInfo::exists(path)) {
            QMessageBox::information(this, tr("Custom Settings"), QDir::toNativeSeparators(path) + "\ndoes not exist.");
            return;
        }
        if (QMessageBox::question(this, tr("Custom Settings"), tr("Delete %1?").arg(QDir::toNativeSeparators(path))) == QMessageBox::Yes)
            QFile::remove(path);
        return;
    }
    MameSettingsDialog dlg(fe_, emulator_, this);
    dlg.setCustom(g, level);
    dlg.exec();
}

} // namespace eld
