// The play statistics, the startup game, Last Played, favorites, the game files window and the
// special list.
#include "MainWindow.h"

#include "FileProblem.h"
#include "DiagnosticLog.h"
#include "TextFile.h"
#include "ui_FormMain.h"
#include "Favorites.h"
#include "LastPlayedDialog.h"
#include "FavoritesManagerDialog.h"
#include "GameFilesDialog.h"

#include <QApplication>
#include <QDir>
#include <QMessageBox>
#include <QFileInfo>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace eld {

// Our own settings inside EmuLoader.ini
static const char* kSection = "EmuLoaderRL";
// ------------------------------------------------------------ play statistics
// arcade\played_games\mame.txt (GetGamesPlayedIniFile), shared with Delphi EmuLoader.

QString MainWindow::playedFile(SystemId s) const {
    return fe_.userFile("arcade/played_games/" + Frontend::fileBase(s) + ".txt");
}

// The games list's Played, Last Played and Playtime columns.
void MainWindow::loadPlayStats() {
    playStats_.load(playedFile(emulator_));
    for (MameGame& g : db_.games()) {
        PlayStat s = playStats_.value(g.key());
        g.played = s.times;
        g.lastPlayed = s.lastPlayed;
        g.playtime = s.playtime;
    }
}

// ResetPlayGameInfo: all, the total playtime, the last played date or the times played.
void MainWindow::resetPlayInfo(PlayReset what) {
    QStringList names;
    QList<int> rows;
    for (const QModelIndex& i : list_->selectionModel()->selectedRows()) {
        int r = filter_->mapToSource(i).row();
        rows << r;
        names << db_.games()[r].name;
    }
    if (names.isEmpty()) return;
    QString why;
    if (!playStats_.reset(playedFile(emulator_), names, what, &why)) {
        DiagnosticLog::write("error", "Play history not changed in " + QDir::toNativeSeparators(playedFile(emulator_)) + ": " + why);
        QMessageBox box(QMessageBox::Warning, tr("Play History"),
                        tr("The play history couldn't be changed, so nothing was reset."), QMessageBox::Ok, this);
        box.setObjectName("PlayResetFailedMessage");
        box.setInformativeText(tr("The file: %1\nThe reason: %2").arg(QDir::toNativeSeparators(playedFile(emulator_)), why));
        box.exec();
        return;
    }
    for (int r : rows) {
        MameGame& g = db_.games()[r];
        if (what == PlayReset::All || what == PlayReset::Playtime) g.playtime = 0;
        if (what == PlayReset::All || what == PlayReset::LastPlayed) g.lastPlayed = 0;
        if (what == PlayReset::All || what == PlayReset::TimesPlayed) g.played = 0;
        model_->refreshRow(r);
    }
    updateStatus();
}

// FindGameName + SelectEasyItem: the game in the games list as it's filtered now.
QString MainWindow::startupGame() const {
    const QString soft = fe_.ini().readString(kStartupSection, "SoftwareName");
    const QString name = fe_.ini().readString(kStartupSection, "GameName");
    return soft.isEmpty() ? name : soft + '\\' + name;
}

bool MainWindow::selectGameByName(const QString& name) {
    for (int r = 0; r < filter_->rowCount(); ++r) {
        QModelIndex i = filter_->index(r, 0);
        if (model_->game(filter_->mapToSource(i).row()).key().compare(name, Qt::CaseInsensitive) == 0) {
            list_->selectionModel()->setCurrentIndex(i, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
            gamesView()->scrollTo(i, QAbstractItemView::PositionAtCenter);
            return true;
        }
    }
    return false;
}

// Tool bar > Last Played Games (ButtonGamesMRUClick)
void MainWindow::showLastPlayed() {
    QList<LastPlayedDialog::System> systems;
    const bool hidePlayed = model_->options().hideSecondsPlayed, hidePlaytime = model_->options().hideSecondsPlaytime;
    const QString icons = fe_.resourcesFolder() + "main_icons/";
    for (SystemId id : {SystemId::MAME, SystemId::HBMAME}) {
        PlayedGames pg;
        if (!pg.load(playedFile(id)) || pg.order().isEmpty()) continue;
        Favorites fav;
        fav.load(fe_.userFile("favorites/" +
                                              fe_.ini().readString("Preferences", "FavoriteFile", "favorites.txt")),
                 Frontend::fileBase(id));
        LastPlayedDialog::System s;
        s.id = id;
        s.title = id == SystemId::MAME ? "MAME" : "HBMAME";
        s.icon = QIcon(fe_.mainIcon(id == SystemId::MAME ? "emu_mame.ico" : "emu_hbmame.ico"));
        s.star = QIcon(fe_.mainIcon("favorite_game.ico"));
        QHash<QString, const MameGame*> byName; // FillGameDataFromMainGamesList: titles of this system's list
        if (id == emulator_)
            for (const MameGame& g : db_.games()) byName.insert(g.key().toLower(), &g);
        for (const QString& n : pg.order().mid(0, LastPlayedDialog::kTop)) {
            PlayStat st = pg.value(n);
            LastPlayedDialog::Game g;
            g.name = n;
            g.title = n.section('\\', -1);
            g.lastPlayed = PlayedGames::dateText(st.lastPlayed, hidePlayed);
            g.playtime = PlayedGames::playtimeText(st.playtime, hidePlaytime);
            g.played = st.times;
            g.favorite = fav.contains(n);
            if (const MameGame* m = byName.value(n.toLower())) {
                g.title = m->title;
                g.icon = model_->icon(*m);
            }
            s.games << g;
        }
        systems << s;
    }
    if (systems.isEmpty()) {
        QMessageBox::information(this, tr("Last Played Games"), tr("There are no games to show on any available system."));
        return;
    }
    LastPlayedDialog dlg(systems, emulator_, [this](SystemId id, const QString& name) {
        return id == emulator_ && selectGameByName(name);
    }, this);
    dlg.exec();
    gamesView()->setFocus(); // FocusGamesList
}

// ------------------------------------------------------------ favorites
// The original's favorites file (favorites\favorites.txt, or the profile in
// [Preferences] FavoriteFile), shared with Delphi EmuLoader.

void MainWindow::loadFavorites() {
    WinIni& ini = fe_.ini();
    QString file = fe_.userFile("favorites/" + ini.readString("Preferences", "FavoriteFile", "favorites.txt"));
    favorites_.load(file, Frontend::fileBase(emulator_));
    // Early builds of this port kept favorites in [EmuLoaderQt] (now [EmuLoaderRL]) Favorites: move them to the file.
    QString old = ini.readString(kSection, "Favorites");
    if (!old.isEmpty()) {
        bool added = false;
        for (const QString& f : old.split(',', Qt::SkipEmptyParts)) added |= favorites_.add(f);
        if (added) favorites_.save();
    }
    ini.deleteKey(kSection, "Favorites");
    model_->favorites() = favorites_.names();
}

// Favorites button's menu > More... (PopupFavoritesManagerClick)
void MainWindow::openFavoritesManager() {
    FavoritesManagerDialog::Setup st;
    st.folder = fe_.userFile("favorites");
    QDir().mkpath(st.folder);
    st.activeFile = fe_.ini().readString("Preferences", "FavoriteFile", "favorites.txt");
    st.extrasIni = extrasIni();
    st.selectOnly = filter_->favoritesOnly();
    st.activeIcon = QIcon(fe_.mainIcon("favorite_game.ico"));
    st.settingsIcon = QIcon(fe_.mainIcon("settings.ico"));
    // Cleanse: MAME and HBMAME entries are checked against their games lists; other systems and
    // software list entries are kept (this version can't tell whether they're still valid).
    QHash<QString, std::shared_ptr<ElDatabase>> lists;
    st.isValid = [this, lists](const QString& line) mutable {
        int eq = line.lastIndexOf('=');
        if (eq <= 0) return true;
        QString name = line.left(eq), sys = line.mid(eq + 1).toLower();
        if (sys != "mame" && sys != "hbmame") return true;
        SystemId id = sys == "mame" ? SystemId::MAME : SystemId::HBMAME;
        // software list entries ("nes\smb"): checked when this system's software list games are loaded
        if (name.contains('\\')) return id != emulator_ || db_.softwareCount() == 0 || db_.find(name) != nullptr;
        if (id == emulator_) return db_.find(name) != nullptr;
        auto& other = lists[sys];
        if (!other) {
            other = std::make_shared<ElDatabase>();
            if (!QFileInfo::exists(fe_.databaseFile(id))) return true; // no list for that system here
            other->load(fe_.databaseFile(id), fe_.statusFile(id));
        }
        return other->games().isEmpty() || other->find(name) != nullptr;
    };
    st.systemOf = [](const QString& line) {
        QString sys = line.mid(line.lastIndexOf('=') + 1);
        return sys.compare("mame", Qt::CaseInsensitive) == 0 ? QStringLiteral("MAME")
             : sys.compare("hbmame", Qt::CaseInsensitive) == 0 ? QStringLiteral("HBMAME") : sys;
    };
    FavoritesManagerDialog dlg(st, this);
    dlg.exec();
    bool switched = dlg.activeFile().compare(st.activeFile, Qt::CaseInsensitive) != 0;
    if (switched) fe_.ini().writeString("Preferences", "FavoriteFile", dlg.activeFile());
    if (switched || dlg.activeChanged()) {
        rememberSelection();
        loadFavorites();
        model_->reload();
        if (filter_->favoritesOnly()) afterFilterChange();
        else applyColumns();
    }
    gamesView()->setFocus(); // FocusGamesList
}

// Delete / copy / move the selected games' files (PopupDeleteSelectedGamesClick)
void MainWindow::openGameFiles(FileAction action) {
    QList<const MameGame*> games;
    for (const QModelIndex& i : list_->selectionModel()->selectedRows())
        games << &model_->game(filter_->mapToSource(i).row());
    if (games.isEmpty()) return;
    // Protect Game Files (DisableDeleteSelectedGames): a message instead of grayed-out menu items
    if (fe_.ini().readBool("Preferences", "DisableDeleteSelectedGames", false)) {
        DiagnosticLog::write("files", "Protect Game Files is on: nothing deleted, copied or moved");
        QMessageBox::information(this, tr("Game Files Are Protected"),
                                 tr("Deleting, copying and moving game files is turned off, so nothing was changed.") + "\n\n" +
                                     tr("To allow it again, turn off Protect Game Files in Menu Options > Settings, "
                                        "on the General tab."));
        return;
    }
    QString caption = action == FileAction::Delete ? tr("Delete Selected Games Files")
                    : action == FileAction::Copy ? tr("Copy Selected Games Files to Folder")
                                                 : tr("Move Selected Games Files to Folder");
    const QStringList roms = fe_.romFolders(emulator_);
    if (roms.isEmpty() && action != FileAction::Delete) {
        QMessageBox::information(this, caption, tr("There is nothing to do: no ROM folders are set for MAME."));
        return;
    }
    // LoadFolders_ConfigFiles: MAME's cfg and nvram folders
    MameIniFile mi;
    mi.load(fe_.mameIniPath(emulator_));
    auto folder = [&](const char* key, const char* def) {
        QStringList l = splitPathList(mi.get(key, def));
        return l.isEmpty() || fe_.mameFolder(emulator_).isEmpty() ? QString() : resolvePath(fe_.mameFolder(emulator_), l.first());
    };
    const QString cfgDir = folder("cfg_directory", "cfg"), nvramDir = folder("nvram_directory", "nvram");
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QList<GameFilesDialog::Game> list;
    for (const MameGame* g : games) {
        if (g->isSoftware()) {
            // roms\<list>\<name>.zip and roms\<list>\<name>\ (CHDs); its settings are its machine's
            MameGame soft = *g;
            soft.name = g->imageName();
            soft.cloneOf = g->imageParent();
            list.append({g->key(), g->title, findGameFiles(soft, roms, {}, {})});
            continue;
        }
        list.append({g->name, g->title, findGameFiles(*g, roms, cfgDir, nvramDir)});
    }
    QApplication::restoreOverrideCursor();
    GameFilesDialog dlg(action, caption, list, extrasIni(), Frontend::section(emulator_), this);
    dlg.exec();
    if (dlg.changedFiles()) rescanRoms(); // the sets that are gone show as missing
    gamesView()->setFocus();
}

QList<const MameGame*> MainWindow::selectedGames() const {
    QList<const MameGame*> games;
    for (const QModelIndex& i : list_->selectionModel()->selectedRows())
        games << &model_->game(filter_->mapToSource(i).row());
    if (games.isEmpty())
        if (const MameGame* g = currentGame()) games << g;
    return games;
}

bool MainWindow::changeList(Favorites& list, bool add, const QString& caption, const QString& notRemoved) {
    QList<const MameGame*> games = selectedGames();
    if (games.isEmpty()) return false;
    bool changed = false;
    for (const MameGame* g : games) changed |= add ? list.add(g->key()) : list.remove(g->key());
    if (!changed) {
        const QString file = QDir::toNativeSeparators(list.file());
        QMessageBox::information(this, caption,
                                 add ? tr("The selected games are already in the list, so none were added.\n\nFile: %1").arg(file)
                                     : QString(notRemoved).arg(file));
        return false;
    }
    if (!list.save()) {
        FileProblem::cantSave(this, caption, list.file());
        return false;
    }
    return true;
}

void MainWindow::changeFavorite(bool add) {
    if (!changeList(favorites_, add, add ? tr("Add Games To Favorites") : tr("Remove Games From Favorites"),
                    tr("No games were removed from the favorites list.\n\nFile: %1")))
        return;
    rememberSelection();
    model_->favorites() = favorites_.names();
    model_->reload();
    applyColumns(); // a model reset clears the header layout
    afterFilterChange();
}

// ------------------------------------------------------------ Special List
// A second list of games, like favorites but with no profiles (ini_files\special.txt, "pacman=mame"
// lines, shared with the original). Misc > Special List shows only these games, or hides them.

void MainWindow::loadSpecial() {
    special_.load(fe_.iniFilesFolder() + "special.txt", Frontend::fileBase(emulator_));
    model_->special() = special_.names();
}

void MainWindow::changeSpecial(bool add) {
    if (!changeList(special_, add, add ? tr("Add Games To Special List") : tr("Remove Games From Special List"),
                    tr("No games were removed from the special list.\n\nFile: %1")))
        return;
    rememberSelection();
    model_->special() = special_.names();
    model_->reload();
    applyColumns();
    afterFilterChange();
}

} // namespace eld
