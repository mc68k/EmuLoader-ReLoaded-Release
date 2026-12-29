// The user's own categories (UserCategories): Set Category in the games list's menu, the Category
// Manager in Menu Options > Games List, and the word about a new catver.ini.
#include "MainWindow.h"
#include "CategoryDialog.h"
#include "CategoryManagerDialog.h"
#include "DiagnosticLog.h"
#include "FileProblem.h"
#include "GamesModel.h"
#include "TextFile.h"
#include "ui_FormMain.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QItemSelectionModel>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QTreeView>

namespace eld {

namespace {
const char* const kSection = "EmuLoaderRL";
}

QString MainWindow::catverFile() const { return QDir(fe_.dataDir()).filePath("arcade/filters/catver.ini"); }
QString MainWindow::userCategoriesFile() const { return fe_.iniFilesFolder() + "my_categories.ini"; }
bool MainWindow::categoryFromParent() const { return fe_.ini().readBool(kSection, "CategoryFromParent", true); }

// The machines' categories again, after a change
void MainWindow::refreshCategories() {
    rememberSelection();
    applyCategories(db_.games(), userCategories_, categoryFromParent());
    model_->reload();
    afterFilterChange();
    applyColumns(); // a model reset clears the header layout
}

// What Set Category and the Category Manager made, saved and shown
void MainWindow::saveCategories(const UserCategories& changed, bool backup) {
    if (changed.entries == userCategories_.entries) return;
    const QString file = userCategoriesFile();
    if (backup && QFile::exists(file)) { // before an import or a clean-up: the file as it was, the last ten
        const QDir folder(fe_.iniFilesFolder() + "my_categories backups");
        folder.mkpath(".");
        QFile::copy(file, folder.filePath("my_categories " + QDateTime::currentDateTime().toString("yyyy-MM-dd HHmmss") + ".ini"));
        const QStringList old = folder.entryList({"my_categories *.ini"}, QDir::Files, QDir::Name);
        for (int i = 0; i < old.size() - 10; ++i) QFile::remove(folder.filePath(old[i]));
    }
    if (!changed.save(file)) {
        FileProblem::cantSave(this, tr("Category Manager"), file);
        return;
    }
    userCategories_ = changed;
    DiagnosticLog::write("games", QString("Categories: %1 of the user's own").arg(changed.entries.size()));
    refreshCategories();
}

// The file is there but another program keeps it from being read: read again, or nothing is changed
bool MainWindow::categoriesReady() {
    if (categoriesRead_) return true;
    UserCategories again;
    if (!again.load(userCategoriesFile())) {
        QMessageBox::warning(this, tr("Category Manager"),
                             tr("Your categories can't be read right now, so they can't be changed. Another program may have the file open:") + "\n\n" +
                                 QDir::toNativeSeparators(userCategoriesFile()));
        return false;
    }
    userCategories_ = again;
    categoriesRead_ = true;
    refreshCategories();
    return true;
}

QStringList MainWindow::categoriesInUse() const {
    QSet<QString> all;
    for (const MameGame& g : db_.games())
        if (!g.isSoftware() && !g.category.isEmpty()) all.insert(g.category);
    return all.values();
}

// Games list menu > Set Category...
void MainWindow::openSetCategory() {
    if (!categoriesReady()) return;
    QList<CategoryDialog::Game> games;
    bool software = false;
    for (const QModelIndex& i : list_->selectionModel()->selectedRows()) {
        const MameGame& g = model_->game(filter_->mapToSource(i).row());
        if (g.isSoftware()) { software = true; continue; }
        games << CategoryDialog::Game{g.name, g.title, g.category, g.versionAdded, g.categoryFrom, {g.catverCategory, g.catverVersion}};
    }
    if (games.isEmpty()) {
        if (software)
            QMessageBox::information(this, tr("Set Category"),
                                     tr("A software list game's category is its software list, so it can't be changed."));
        return;
    }
    CategoryDialog dlg(games, userCategories_, categoriesInUse(), this);
    if (dlg.exec() == QDialog::Accepted) saveCategories(dlg.result(), false);
    gamesView()->setFocus(); // FocusGamesList
}

// ";; catver.ini 0.282 / 10-Nov-25 / MAME 0.282 ;;" -> "catver.ini 0.282 / 10-Nov-25"
QString MainWindow::catverText() const {
    QFile f(catverFile());
    if (!f.open(QIODevice::ReadOnly)) return {};
    for (const QByteArray& l : f.read(4096).split('\n')) {
        QString s = QString::fromLatin1(l).trimmed();
        if (!s.startsWith(';') || !s.contains("catver.ini", Qt::CaseInsensitive)) continue;
        while (s.startsWith(';')) s.remove(0, 1);
        while (s.endsWith(';')) s.chop(1);
        return s.section('/', 0, 1).simplified();
    }
    return QStringLiteral("catver.ini");
}

void MainWindow::openCategoryManager(bool cleanUp) {
    if (!categoriesReady()) return;
    CategoryManagerDialog::Setup st;
    st.mine = userCategories_;
    st.find = [this](const QString& name) { return db_.find(name); };
    st.categories = categoriesInUse();
    st.catverText = catverText();
    st.filtersFolder = QDir(fe_.dataDir()).filePath("arcade/filters");
    st.extrasIni = extrasIni();
    CategoryManagerDialog dlg(st, this);
    if (cleanUp) QMetaObject::invokeMethod(&dlg, [&dlg] { dlg.cleanUp(); }, Qt::QueuedConnection);
    if (dlg.exec() == QDialog::Accepted) saveCategories(dlg.result(), dlg.wantsBackup());
    gamesView()->setFocus(); // FocusGamesList
}

// A new catver.ini: said once when it has some of the games the user gave a category, to clean up.
void MainWindow::checkNewCatver() {
    const QFileInfo f(catverFile());
    if (!f.exists()) return;
    const QString now = QString("%1 %2").arg(f.size()).arg(f.lastModified().toSecsSinceEpoch());
    const QString seen = fe_.ini().readString(kSection, "CatverSeen");
    if (seen == now) return;
    fe_.ini().writeString(kSection, "CatverSeen", now);
    if (seen.isEmpty() || userCategories_.entries.isEmpty()) return;
    int listed = 0;
    for (auto it = userCategories_.entries.begin(); it != userCategories_.entries.end(); ++it)
        if (const MameGame* g = db_.find(it.key()))
            listed += UserCategories::compare(*it, {g->catverCategory, g->catverVersion}) != UserCategories::OnlyMine;
    if (!listed) return;
    whenNothingShown([this, listed] {
        QMessageBox box(QMessageBox::Information, tr("New catver.ini"),
                        tr("The new catver.ini has games you changed: %1.").arg(listed),
                        QMessageBox::NoButton, this);
        box.setObjectName("NewCatver");
        box.setInformativeText(tr("Yours are still used. Clean Up shows both, and removes the ones you don't need any more."));
        QPushButton* clean = box.addButton(tr("Clean Up..."), QMessageBox::AcceptRole);
        box.setEscapeButton(box.addButton(tr("Not Now"), QMessageBox::RejectRole));
        box.exec();
        if (box.clickedButton() == clean) openCategoryManager(true);
    });
}

} // namespace eld
