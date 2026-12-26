// Running a game: with MAME, its multi-slot and confirmation steps, Run Game Extra, and the
// custom parameters.
#include "MainWindow.h"
#include "BringToFront.h"
#include "SizeText.h"

#include "DiagnosticLog.h"
#include "MultiSlot.h"
#include "MultiSlotDialog.h"
#include "SoftwareLists.h"
#include "TextFile.h"
#include "ui_FormMain.h"
#include "CustomParametersDialog.h"
#include "RunGameExtraDialog.h"
#include "RecycleBin.h"

#include <QElapsedTimer>
#include <QDir>
#include <QCheckBox>
#include <QMessageBox>
#include <QProcess>
#include <utility>
#include <QFileInfo>
#include <QDialog>
#include <QTimer>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace eld {

// ExecuteGame: the game with the system's emulator (MAME or HBMAME), from its folder. When it stops
// with an error, a window says why (showGameFailed). (The original could then run it again with
// AlterMAME, an older MAME build; that's gone: today's ROM sets no longer match an old build's.)
void MainWindow::runGame(const QStringList& extra) {
    const MameGame* g = currentGame();
    if (!g || runningGame_) return;
    struct Emu { QString exe, title, folder; };
    const QString exe = fe_.emulatorFile(emulator_);
    if (exe.isEmpty() || !QFileInfo::exists(exe)) {
        QMessageBox::warning(this, tr("Run Game"), tr("%1 is not set up (Menu Options > MAME/Arcade > Emulators Setup).").arg(Frontend::section(emulator_)));
        return;
    }
    const Emu emu{exe, Frontend::section(emulator_), fe_.mameFolder(emulator_)};
    QString name = g->name;
    const QString key = g->key();
    // CustomParam_ReadFile (MAME only): the game's custom parameters, else its parent's.
    QStringList args{name};
    QStringList slotArgs;
    if (g->isSoftware()) {
        // a software list game: the machine, its requirement, then the game
        args = softwareArgs(*g);
        if (args.isEmpty()) return;
    } else if (multiSlotArgs(*g, &slotArgs)) {
        // several Neo-Geo (ST-V ...) games selected: one machine, a game per slot
        if (slotArgs.isEmpty()) return; // Cancel
        args = slotArgs;
    } else if (emulator_ == SystemId::MAME) {
        QString f = CustomParams::fileFor(CustomParams::folder(fe_.userDir(), Frontend::fileBase(emulator_)), name, g->cloneOf);
        QString params = f.isEmpty() ? QString() : CustomParams::read(f);
        if (!params.isEmpty()) args = CustomParams::arguments(name, params);
    }
    args << extra; // Run Game (Extra)
    if (!confirmRun(*g, emu.exe, args)) return;
    stopVideo();
    playDummyVideo(true); // stops the video that's playing
    fe_.ini().writeString("Selected", "LastSelected", key);
    // While a game runs EmuLoader minimizes itself, unless Preferences > DisableMinimize.
    stateBeforeGame_ = windowState();
    auto clock = std::make_shared<QElapsedTimer>();
    const QString title = g->title;
    {
        auto* p = new QProcess(this);
        runningGame_ = p;
        hideGameNotice(); // (about the game played before)
        p->setWorkingDirectory(emu.folder);
        // MAME's error output is read (why it stopped: the missing ROM files ...), the rest goes on
        p->setProcessChannelMode(QProcess::ForwardedOutputChannel);
        commandPromptBox(p, fe_.ini().readBool("Configuration", "HideDOSBoxRunGame", false), true);
        auto errors = std::make_shared<QByteArray>();
        connect(p, &QProcess::readyReadStandardError, this, [p, errors] {
            errors->append(p->readAllStandardError());
            if (errors->size() > 256 * 1024) errors->remove(0, errors->size() - 128 * 1024); // the end of it
        });
        connect(p, &QProcess::started, this, [clock] { if (!clock->isValid()) clock->start(); });
        connect(p, &QProcess::finished, this, [this, p, emu, name, title, key, clock, errors](int code, QProcess::ExitStatus st) {
            errors->append(p->readAllStandardError());
            p->deleteLater();
            DiagnosticLog::write("process", QString("Process finished; exit code=%1%2; played %3 s")
                                                .arg(code).arg(st == QProcess::CrashExit ? " (crashed)" : "")
                                                .arg(clock->isValid() ? clock->elapsed() / 1000 : 0));
            const bool ignore1 = code == 1 && st == QProcess::NormalExit &&
                                 fe_.ini().readBool("Preferences", "IgnoreExitCode1InvalidFunction", true);
            const bool failed = (st == QProcess::CrashExit || code != 0) && !ignore1;
            const GameAttempt attempt{emu.title, code, st == QProcess::CrashExit, decodeUtf8OrLocal(*errors).trimmed()};
            if (!attempt.message.isEmpty()) DiagnosticLog::write("process", emu.title + " said: " + attempt.message.right(2000));
            runningGame_ = nullptr;
            // UpdatePlayedGameArcade: one more play, whatever the exit code.
            const qint64 elapsed = clock->isValid() ? clock->elapsed() : 0;
            QString notSaved;
            PlayStat ps = playStats_.record(playedFile(emulator_), key, elapsed, QDateTime::currentDateTime(), &notSaved);
            if (!notSaved.isEmpty())
                DiagnosticLog::write("error", "Play history not saved to " + QDir::toNativeSeparators(playedFile(emulator_)) + ": " + notSaved);
            // after the window is back (and after the failed game message, if there's one)
            auto playNotSaved = [this, title, elapsed, notSaved, file = playedFile(emulator_)] {
                if (!notSaved.isEmpty()) showPlayNotSaved(title, elapsed, file, notSaved);
            };
            if (int r = db_.indexOf(key); r >= 0) {
                MameGame& m = db_.games()[r];
                m.played = ps.times;
                m.lastPlayed = ps.lastPlayed;
                m.playtime = ps.playtime;
                model_->refreshRow(r);
            }
            // EmuLoader was closed while the game ran: it closes now, the play counted (not if it was
            // started again meanwhile: its window is back)
            if (std::exchange(closeAfterGame_, false) && !isVisible()) {
                DiagnosticLog::write("lifecycle", "The game has ended: closing as asked");
                QTimer::singleShot(0, this, [this] { close(); });
                return;
            }
            // Back to how the window was before the game (maximized stays maximized).
            setWindowState(stateBeforeGame_ & ~Qt::WindowMinimized);
            bringToFront(this);
            // FocusGamesList: only the played game selected, and the list drawn afresh. When MAME
            // hangs or is killed, the window can come back showing selection bars on several rows
            // (Windows putting back an old picture of the list while it restores the screen
            // resolution and the maximized window): do it again once that has settled.
            auto refocus = [this, key] {
                QModelIndexList rows = list_->selectionModel()->selectedRows();
                const MameGame* cur = currentGame();
                if (rows.size() != 1 || !cur || cur->key() != key) selectGameByName(key);
                else gamesView()->scrollTo(list_->currentIndex(), QAbstractItemView::EnsureVisible); // in view
                gamesView()->setFocus();
                fullRepaint();
            };
            refocus();
            QTimer::singleShot(300, this, refocus);
            if (failed) {
                const QHash<int, QString> meaning = {{1, tr("failed validity checks")}, {2, tr("missing ROM files")},
                                                     {3, tr("fatal error")}, {4, tr("device/image error")},
                                                     {5, tr("machine not found")}, {6, tr("invalid configuration")}};
                ui_->StatusBar_GamesGameName->setText(tr("%1: %4 exited with code %2 %3").arg(name).arg(code).arg(meaning.value(code), emu.title));
                // after the window is back and the status bar drawn
                QTimer::singleShot(0, this, [this, title, name, attempt, playNotSaved] {
                    showGameFailed(title, name, attempt);
                    playNotSaved();
                });
            } else {
                if (!attempt.message.isEmpty()) { // it ran, and said something (artwork it couldn't load ...)
                    noteGameWarnings(title, name, attempt);
                    QTimer::singleShot(350, this, [this, title, name, attempt] { noteGameWarnings(title, name, attempt); }); // (after refocus)
                }
                QTimer::singleShot(0, this, playNotSaved);
            }
        });
        connect(p, &QProcess::errorOccurred, this, [this, p, emu](QProcess::ProcessError e) {
            DiagnosticLog::write("error", emu.title + " process error " + QString::number(int(e)) + ": " + p->errorString());
            if (e == QProcess::FailedToStart) {
                runningGame_ = nullptr;
                const QString reason = p->errorString();
                p->deleteLater();
                setWindowState(stateBeforeGame_ & ~Qt::WindowMinimized); // (no game is running)
                bringToFront(this);
                QTimer::singleShot(0, this, [this, emu, reason] { showGameNotStarted(emu.title, emu.exe, reason); });
            }
        });
        DiagnosticLog::write("process", "Launching: " + QDir::toNativeSeparators(emu.exe) + " " + args.join(' ') + "; game=" + key);
        p->start(emu.exe, args);
    }
    if (runningGame_ && !fe_.ini().readBool("Preferences", "DisableMinimize", false)) showMinimized();
}

// The play history (arcade\played_games\mame.txt) couldn't be saved after a game: the play is
// kept in the list until EmuLoader closes, and said so.
void MainWindow::showPlayNotSaved(const QString& title, qint64 elapsedMs, const QString& file, const QString& reason) {
    const QString time = PlayedGames::playtimeText(elapsedMs, false); // ("" under a second)
    const QString text = time.isEmpty()
        ? tr("This play of %1 couldn't be saved to the play history, so it will be forgotten when EmuLoader ReLoaded closes.").arg(title)
        : tr("This play of %1 couldn't be saved to the play history, so it will be forgotten when EmuLoader ReLoaded closes. "
             "You played for %2.").arg(title, time);
    QMessageBox box(QMessageBox::Warning, tr("Play History"), text, QMessageBox::Ok, this);
    box.setObjectName("PlayNotSavedMessage");
    box.setInformativeText(tr("The file: %1\nThe reason: %2").arg(QDir::toNativeSeparators(file), reason));
    box.exec();
}

// ValidateMultiSlot: with several games selected, the game a Neo-Geo MVS, ST-V, Mega-Tech or
// PlayChoice-10 game: the ones of them that go in its slots, put in order in Multi-Slot
// Machines, then "<machine> -cart1 <game> -cart2 <game> ...". False when that isn't the case (the
// game runs on its own); true with no arguments when the window was closed (nothing runs).
bool MainWindow::multiSlotArgs(const MameGame& g, QStringList* args) {
    QModelIndexList rows = list_->selectionModel()->selectedRows();
    if (rows.size() < 2) return false;
    const QString machine = MultiSlot::machineOf(g);
    if (machine.isEmpty()) return false;
    const QString base = Frontend::fileBase(emulator_);
    QSet<QString> carts;
    if (MultiSlot::hasCartList(machine)) {
        const QString file = MultiSlot::cartFile(fe_.gamesFolder(), base, machine);
        if (!QFileInfo::exists(file)) return false; // MAME's list of its cartridges wasn't there
        carts = MultiSlot::loadCartList(file);
    }
    std::sort(rows.begin(), rows.end(), [](const QModelIndex& a, const QModelIndex& b) { return a.row() < b.row(); });
    QVector<MameGame> selected;
    for (const QModelIndex& i : rows) selected << model_->game(filter_->mapToSource(i).row());
    const QVector<MameGame> games = MultiSlot::slotGames(machine, selected, carts);
    if (games.size() < 2) return false;
    MultiSlotDialog::Input in;
    in.machine = machine;
    in.games = games;
    // the Neo-Geo boards: this version's file, else EmuLoader's (the last one used is written to ours)
    const QString mine = fe_.userFile("arcade/" + base + "_multislot_machines.txt");
    const QString theirs = QDir(fe_.dataDir()).filePath("arcade/" + base + "_multislot_machines.txt");
    const QString boards = QFileInfo::exists(mine) ? mine : theirs;
    if (machine == QLatin1String("neogeo")) {
        in.boards = MultiSlot::boards(boards);
        in.board = MultiSlot::lastBoard(boards);
    }
    in.icon = [this](const MameGame& m) { return model_->icon(m); };
    in.players = [this](const MameGame& m) { return model_->playersText(m); };
    MultiSlotDialog dlg(in, this);
    args->clear();
    if (dlg.exec() != QDialog::Accepted) return true;
    if (!dlg.board().isEmpty() && dlg.board() != in.board) MultiSlot::setLastBoard(mine, dlg.board(), theirs);
    *args = MultiSlot::commandLine(MultiSlot::machineToRun(machine, dlg.board()), dlg.games());
    return true;
}

// Menu Options > Run Game Confirmation Dialog ([Preferences] ShowEmulatorFullCommandLine): before
// a game runs, a window shows the emulator and MAME's full command line, with Run and Cancel.
// "Don't Show This Again" turns the menu item off (TFormMessageBox.HideCommandLineRunConfirm).
bool MainWindow::confirmRun(const MameGame& g, const QString& exe, const QStringList& args) {
    if (!fe_.ini().readBool("Preferences", "ShowEmulatorFullCommandLine", false)) return true;
    auto quoted = [](QString a) {
        a = QDir::toNativeSeparators(a);
        return a.contains(' ') ? '"' + a + '"' : a;
    };
    QStringList line{quoted(exe)};
    for (const QString& a : args) line << (a.contains(' ') ? '"' + a + '"' : a);
    // the game and emulator lines centered, as the original, unless Preferences > Left Align
    // Emulator Game Text Message Box (GetAlignEmuGameText)
    const QString align = fe_.ini().readBool("Preferences", "LeftAlignEmulatorGameTextMessageBox", false) ? "left" : "center";
    QString html = QString("<p align=\"%3\"><b>%1</b><br>%2</p>").arg(g.title.toHtmlEscaped(), Frontend::section(emulator_) + ": " + g.key(), align);
    const QString version = fe_.emulator(emulator_).version;
    html += QString("<p align=\"%3\"><b>%1</b>&nbsp;&nbsp;%2</p>").arg(tr("Emulator"), version.toHtmlEscaped(), align);
    html += QString("<p style=\"font-family:Consolas,monospace\">run&gt;%1</p>").arg(line.join(' ').toHtmlEscaped());
    if (g.setStatus > 0)
        html += QString("<p style=\"color:#c00000\"><i>%1</i></p>")
                    .arg(tr("WARNING: One or more ROMs/CHDs are missing, \"%1\" might not run properly!").arg(g.name).toHtmlEscaped());
    QMessageBox box(QMessageBox::Question, tr("Run Game: %1").arg(Frontend::section(emulator_)), html, QMessageBox::NoButton, this);
    box.setTextFormat(Qt::RichText);
    QPushButton* run = box.addButton(tr("Run"), QMessageBox::YesRole);
    box.addButton(tr("Cancel"), QMessageBox::NoRole);
    box.setDefaultButton(run);
    auto* hide = new QCheckBox(tr("Don't Show This Again"), &box);
    hide->setToolTip(tr("To view the full command line again\nenable \"Run Game Confirmation Dialog\" in main menu"));
    box.setCheckBox(hide);
    box.exec();
    if (box.clickedButton() != run) return false;
    if (hide->isChecked()) {
        fe_.ini().writeInteger("Preferences", "ShowEmulatorFullCommandLine", 0);
        if (QAction* a = menus_.action("MenuViewEmulatorFullCommandLine")) a->setChecked(false);
    }
    return true;
}

// Games list menu > Run Game (Extra) (PopupPlayGameExtraParametersMAMEClick > RunMAMEExtraParameters):
// the window first, then the game with what was picked there; Cancel runs nothing.
void MainWindow::runGameExtra() {
    const MameGame* g = currentGame();
    if (!g || runningGame_) return;
    QString exe = fe_.emulatorFile(emulator_);
    if (exe.isEmpty() || !QFileInfo::exists(exe)) {
        QMessageBox::warning(this, tr("Run Game"), tr("%1 is not set up (Menu Options > MAME/Arcade > Emulators Setup).").arg(Frontend::section(emulator_)));
        return;
    }
    RunGameExtraDialog::Input in;
    in.game = *g;
    in.gameIcon = model_->icon(*g);
    in.emuIcon = fe_.mainIcon(emulator_ == SystemId::HBMAME ? "emu_hbmame.ico" : "emu_mame.ico");
    in.nameLine = gameNameLine(currentGame());
    RunGameExtraDialog dlg(fe_, emulator_, in, this);
    if (dlg.exec() != QDialog::Accepted) return;
    runGame(dlg.arguments());
}

// PopupCustomParametersClick: "Set Game Parameters [pacman]"; Delete only when there's a file;
// the parent's items only for clones. MAME only, not for devices (as the original). A software
// list game also has its list's parameters and those of the machine it runs with.
void MainWindow::prepareCustomParamsMenu(const MameGame& g) {
    bool single = list_->selectionModel()->selectedRows().size() <= 1;
    if (QAction* a = menus_.action("PopupCustomParameters"))
        a->setVisible(single && emulator_ == SystemId::MAME && g.kind != SetKind::Device);
    auto set = [&](const char* item, const QString& text, ParamsFor what, bool del) {
        QAction* a = menus_.action(item);
        if (!a) return;
        const QString file = customParamsFile(g, what);
        const QString name = QFileInfo(file).completeBaseName();
        a->setText(text.arg(name));
        a->setToolTip(QDir::toNativeSeparators(QDir(CustomParams::folder(fe_.userDir(), Frontend::fileBase(emulator_))).relativeFilePath(file)));
        a->setVisible(!file.isEmpty() && (!del || QFileInfo::exists(file)));
    };
    set("PopupEditGameCustomParameters", tr("Set Game Parameters [%1]"), ParamsGame, false);
    set("PopupDeleteGameCustomParameters", tr("Delete Game Parameters [%1]"), ParamsGame, true);
    set("PopupEditParentGameCustomParameters", tr("Set Parent Game Parameters [%1]"), ParamsParent, false);
    set("PopupDeleteParentGameCustomParameters", tr("Delete Parent Game Parameters [%1]"), ParamsParent, true);
    set("PopupEditSoftwareListCustomParameters", tr("Set Software List Parameters [%1]"), ParamsSoftwareList, false);
    set("PopupDeleteSoftwareListCustomParameters", tr("Delete Software List Parameters [%1]"), ParamsSoftwareList, true);
    set("PopupEditMAMEMachineCustomParameters", tr("Set MAME Machine Parameters [%1]"), ParamsMachine, false);
    set("PopupDeleteMAMEMachineCustomParameters", tr("Delete MAME Machine Parameters [%1]"), ParamsMachine, true);
    if (QAction* a = menus_.action("PopupPlayGameExtraParametersMAME"))
        a->setVisible(g.kind != SetKind::Device && g.kind != SetKind::Bios);
}

// The parameters file: custom_params\mame\<name>.txt; a software list game's are in a folder
// named after its list (<list>\<name>.txt, <list>\<list>.txt), except the machine's.
QString MainWindow::customParamsFile(const MameGame& g, ParamsFor what) const {
    const QDir d(CustomParams::folder(fe_.userDir(), Frontend::fileBase(emulator_)));
    const QString sub = g.isSoftware() ? g.softwareList + "/" : QString();
    switch (what) {
    case ParamsGame: return d.filePath(sub + g.name + ".txt");
    case ParamsParent: return g.cloneOf.isEmpty() ? QString() : d.filePath(sub + g.cloneOf + ".txt");
    case ParamsSoftwareList: return g.isSoftware() ? d.filePath(sub + g.softwareList + ".txt") : QString();
    case ParamsMachine: {
        const QString m = g.isSoftware() ? SoftwareLists::lastMachine(machinesUsedFile(), g.softwareList) : QString();
        return m.isEmpty() ? QString() : d.filePath(m + ".txt");
    }
    }
    return {};
}

// The tool bar's Parameters button: the selected game's custom parameters. MAME only, one game,
// not a device, as the games list's menu.
void MainWindow::customParametersButton() {
    const MameGame* g = currentGame();
    const bool single = list_->selectionModel()->selectedRows().size() <= 1;
    if (!g || !single || emulator_ != SystemId::MAME || g->kind == SetKind::Device) {
        QMessageBox::information(this, tr("Custom Parameters"),
                                 tr("Custom parameters are for one MAME game: select a game in the MAME games list."));
        return;
    }
    customParameters(ParamsGame, false);
}

// PopupEditGameCustomParametersClick / PopupDeleteGameCustomParametersClick (and the parent's,
// the software list's and the machine's)
void MainWindow::customParameters(ParamsFor what, bool remove) {
    const MameGame* g = currentGame();
    if (!g) return;
    const QString file = customParamsFile(*g, what);
    if (file.isEmpty()) return;
    if (remove) {
        QFileInfo fi(file);
        if (!fi.exists()) return;
        const QString size = sizeText(fi.size());
        if (QMessageBox::question(this, tr("Delete File"),
                                  tr("Delete custom parameters file.\n\nAre you sure you want to delete %1?\n\n"
                                     "File Size: %2\nDate/Time: %3")
                                      .arg(QDir::toNativeSeparators(file), size,
                                           QLocale().toString(fi.lastModified(), QLocale::ShortFormat))) == QMessageBox::Yes)
            moveToRecycleBin({file}, this);
        return;
    }
    MameGame target = *g;
    if (what == ParamsParent) {
        const QString key = g->isSoftware() ? g->softwareList + '\\' + g->cloneOf : g->cloneOf;
        if (const MameGame* p = db_.find(key)) target = *p;
        else { target = MameGame{}; target.name = g->cloneOf; target.title = g->cloneOf; target.softwareList = g->softwareList; }
    }
    CustomParametersDialog::Input in;
    in.what = what;
    if (what == ParamsMachine) {
        const QString m = QFileInfo(file).completeBaseName();
        if (const MameGame* p = db_.find(m)) target = *p;
        else { target = MameGame{}; target.name = m; target.title = m; }
        in.software = *g;
    }
    in.game = target;
    in.parent = what == ParamsParent;
    in.gameIcon = model_->icon(target);
    in.emuIcon = fe_.mainIcon(emulator_ == SystemId::HBMAME ? "emu_hbmame.ico" : "emu_mame.ico");
    in.file = file;
    if (g->isSoftware()) {
        in.machines = machinesFor(g->softwareList);
        in.machine = SoftwareLists::lastMachine(machinesUsedFile(), g->softwareList);
        if (what != ParamsMachine) {
            SoftwareLists::Requirements req;
            req.load(requirementFile());
            in.requirement = SoftwareLists::requirementArgs(req, softwareFolder(), g->softwareList, target.name).join(' ');
        }
        in.machineIcon = [this](const MameGame& m) { return model_->icon(m); };
    }
    CustomParametersDialog dlg(fe_, emulator_, in, this);
    dlg.exec();
}

} // namespace eld
