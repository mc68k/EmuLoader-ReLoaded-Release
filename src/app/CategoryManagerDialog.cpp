#include "CategoryManagerDialog.h"
#include "FileProblem.h"
#include "TextFile.h"
#include "WinIni.h"

#include <QComboBox>
#include <QDate>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>
#include <QStandardPaths>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace eld {

namespace {
constexpr int NotListed = UserCategories::Same + 1; // after UserCategories::Status
constexpr int kWidths[] = {100, 210, 200, 200, 95, 140};
const char* const kIniSection = "CategoryManager";

QPushButton* button(const QString& text, const char* name) {
    auto* b = new QPushButton(text);
    b->setObjectName(name);
    b->setAutoDefault(false);
    return b;
}
} // namespace

CategoryManagerDialog::CategoryManagerDialog(const Setup& setup, QWidget* parent) : QDialog(parent), s_(setup) {
    setObjectName("CategoryManagerDialog");
    setWindowTitle(tr("Category Manager"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    setWindowFlag(Qt::WindowMaximizeButtonHint, true);
    auto* lay = new QVBoxLayout(this);
    lay->setSpacing(9);

    auto* top = new QHBoxLayout;
    auto* showLabel = new QLabel(tr("Show:"));
    which_ = new QComboBox;
    which_->setObjectName("CategoryManagerShow");
    which_->addItem(tr("All My Changes"), -1);
    for (int s : {int(UserCategories::OnlyMine), int(UserCategories::Different), int(UserCategories::Same), NotListed}) which_->addItem(statusText(s), s);
    showLabel->setBuddy(which_);
    search_ = new QLineEdit;
    search_->setObjectName("CategoryManagerSearch");
    search_->setPlaceholderText(tr("Search"));
    search_->setClearButtonEnabled(true);
    search_->setFixedWidth(200);
    auto* import = button(tr("Import..."), "CategoryManagerImport");
    import->setToolTip(tr("Add categories from another user's file, catver.ini, category.ini or mature.ini"));
    export_ = button(tr("Export..."), "CategoryManagerExport");
    cleanUp_ = button(tr("Clean Up..."), "CategoryManagerCleanUp");
    connect(import, &QPushButton::clicked, this, &CategoryManagerDialog::importFile);
    connect(export_, &QPushButton::clicked, this, &CategoryManagerDialog::exportFile);
    connect(cleanUp_, &QPushButton::clicked, this, &CategoryManagerDialog::cleanUp);
    top->addWidget(showLabel);
    top->addWidget(which_);
    top->addWidget(search_);
    top->addStretch(1);
    for (QPushButton* b : {import, export_, cleanUp_}) top->addWidget(b);
    lay->addLayout(top);

    list_ = new QTreeWidget;
    list_->setObjectName("CategoryManagerList");
    list_->setHeaderLabels({tr("Set"), tr("Title"), tr("My Category"), tr("In catver.ini"), tr("My Version"), tr("Status")});
    list_->setRootIsDecorated(false);
    list_->setUniformRowHeights(true);
    list_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    list_->setSortingEnabled(true);
    list_->sortByColumn(Set, Qt::AscendingOrder);
    lay->addWidget(list_, 1);
    summary_ = new QLabel;
    summary_->setObjectName("CategoryManagerSummary");
    summary_->setWordWrap(true);
    lay->addWidget(summary_);

    auto* bottom = new QHBoxLayout;
    edit_ = button(tr("Edit..."), "CategoryManagerEdit");
    remove_ = button(tr("Remove"), "CategoryManagerRemove");
    connect(edit_, &QPushButton::clicked, this, &CategoryManagerDialog::edit);
    connect(remove_, &QPushButton::clicked, this, &CategoryManagerDialog::remove);
    connect(new QShortcut(QKeySequence::Delete, list_, nullptr, nullptr, Qt::WidgetShortcut), &QShortcut::activated, this, &CategoryManagerDialog::remove);
    auto* ok = button(tr("OK"), "CategoryManagerOk");
    ok->setDefault(true);
    auto* cancel = button(tr("Cancel"), "CategoryManagerCancel");
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    bottom->addWidget(edit_);
    bottom->addWidget(remove_);
    bottom->addStretch(1);
    bottom->addWidget(ok);
    bottom->addWidget(cancel);
    lay->addLayout(bottom);

    connect(which_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] { showRows(); });
    connect(search_, &QLineEdit::textChanged, this, [this] { showRows(); });
    connect(list_, &QTreeWidget::itemDoubleClicked, this, [this] { edit(); });
    connect(list_, &QTreeWidget::itemSelectionChanged, this, [this] {
        const bool any = !list_->selectedItems().isEmpty();
        edit_->setEnabled(any);
        remove_->setEnabled(any);
    });

    WinIni ini;
    ini.load(s_.extrasIni);
    resize(ini.readInteger(kIniSection, "ScreenWidth", 1000), ini.readInteger(kIniSection, "ScreenHeight", 480));
    for (int c = 0; c < State; ++c) list_->setColumnWidth(c, ini.readInteger(kIniSection, QString("ListColWidth_%1").arg(c), kWidths[c]));
    fill();
    list_->setFocus();
}

void CategoryManagerDialog::done(int r) {
    WinIni ini;
    ini.load(s_.extrasIni);
    if (!isMaximized()) {
        ini.writeInteger(kIniSection, "ScreenWidth", width());
        ini.writeInteger(kIniSection, "ScreenHeight", height());
    }
    for (int c = 0; c < State; ++c) ini.writeInteger(kIniSection, QString("ListColWidth_%1").arg(c), list_->columnWidth(c));
    ini.save();
    QDialog::done(r);
}

CategoryEntry CategoryManagerDialog::catverOf(const QString& name) const {
    const MameGame* g = s_.find(name);
    return g ? CategoryEntry{g->catverCategory, g->catverVersion} : CategoryEntry{};
}

int CategoryManagerDialog::statusOf(const QString& name) const {
    return s_.find(name) ? int(UserCategories::compare(s_.mine.entries.value(name), catverOf(name))) : NotListed;
}

QString CategoryManagerDialog::statusText(int s) {
    switch (s) {
    case UserCategories::OnlyMine: return tr("Only mine");
    case UserCategories::Different: return tr("Different");
    case UserCategories::Same: return tr("Same: not needed");
    default: return tr("Not in the games list");
    }
}

void CategoryManagerDialog::fill() {
    const QStringList keep = selected();
    const int scroll = list_->topLevelItemCount() ? list_->indexOfTopLevelItem(list_->currentItem()) : -1;
    list_->setSortingEnabled(false);
    list_->clear();
    QList<QTreeWidgetItem*> rows;
    int same = 0;
    for (auto it = s_.mine.entries.begin(); it != s_.mine.entries.end(); ++it) {
        const MameGame* g = s_.find(it.key());
        const CategoryEntry c = catverOf(it.key());
        const int st = statusOf(it.key());
        same += st == UserCategories::Same;
        // a version only: the category beside it is what the game has
        auto* row = new QTreeWidgetItem({it.key(), g ? g->title : QString(), it->category,
                                         c.category.isEmpty() ? g ? tr("(not listed)") : QString() : c.category, it->version, statusText(st)});
        row->setData(State, Qt::UserRole, st);
        const bool dark = palette().color(QPalette::Base).lightness() < 128;
        if (st == UserCategories::Same) row->setForeground(State, QColor(dark ? "#81c784" : "#2e7d32"));
        else if (st == UserCategories::Different) row->setForeground(State, QColor(dark ? "#ffb74d" : "#b26a00"));
        for (int col : {int(Title), int(Mine), int(Catver)}) row->setToolTip(col, row->text(col));
        if (!it->version.isEmpty() && !c.version.isEmpty()) row->setToolTip(Version, "catver.ini: " + c.version);
        rows << row;
    }
    list_->addTopLevelItems(rows);
    list_->setSortingEnabled(true);
    for (QTreeWidgetItem* r : rows)
        if (keep.contains(r->text(Set))) r->setSelected(true);
    if (list_->selectedItems().isEmpty() && scroll >= 0 && list_->topLevelItemCount())
        list_->setCurrentItem(list_->topLevelItem(std::min(scroll, list_->topLevelItemCount() - 1)));
    const int n = s_.mine.entries.size();
    QString text = n == 0 ? tr("You haven't changed any categories. Right-click a game and choose Set Category to start.")
                        : tr("Changes: %1. No longer needed: %2.").arg(n).arg(same);
    text += ' ' + (s_.catverText.isEmpty() ? tr("There's no catver.ini in arcade\\filters to compare with.")
                                           : tr("Compared with %1, which is never changed.").arg(s_.catverText));
    summary_->setText(text);
    export_->setEnabled(n > 0);
    cleanUp_->setEnabled(n > 0);
    const bool any = !list_->selectedItems().isEmpty();
    edit_->setEnabled(any);
    remove_->setEnabled(any);
    showRows();
}

void CategoryManagerDialog::showRows() {
    const int st = which_->currentData().toInt();
    const QString text = search_->text().simplified();
    for (int i = 0; i < list_->topLevelItemCount(); ++i) {
        QTreeWidgetItem* r = list_->topLevelItem(i);
        bool found = text.isEmpty();
        for (int c = Set; c <= Version && !found; ++c) found = r->text(c).contains(text, Qt::CaseInsensitive);
        const bool hide = !found || (st >= 0 && r->data(State, Qt::UserRole).toInt() != st);
        r->setHidden(hide);
        if (hide) r->setSelected(false);
    }
}

QStringList CategoryManagerDialog::selected() const {
    QStringList out;
    for (QTreeWidgetItem* r : list_->selectedItems()) out << r->text(Set);
    return out;
}

void CategoryManagerDialog::edit() {
    QList<CategoryDialog::Game> games;
    for (const QString& n : selected()) {
        const MameGame* g = s_.find(n);
        const CategoryEntry mine = s_.mine.entries.value(n), catver = catverOf(n);
        CategoryDialog::Game x;
        x.name = n;
        x.title = g ? g->title : QString();
        x.catver = catver;
        x.category = !mine.category.isEmpty() ? mine.category : !catver.category.isEmpty() || !g ? catver.category
                   : g->categoryFrom == CategoryFrom::Parent ? g->category : QString();
        x.version = mine.version.isEmpty() ? catver.version : mine.version;
        x.from = !mine.category.isEmpty() ? CategoryFrom::User : !catver.category.isEmpty() ? CategoryFrom::Catver
               : x.category.isEmpty() ? CategoryFrom::None : CategoryFrom::Parent;
        games << x;
    }
    if (games.isEmpty()) return;
    QStringList categories = s_.categories;
    for (const CategoryEntry& e : s_.mine.entries) categories << e.category;
    CategoryDialog dlg(games, s_.mine, categories, this);
    if (dlg.exec() != QDialog::Accepted) return;
    s_.mine = dlg.result();
    fill();
}

void CategoryManagerDialog::remove() {
    const QStringList names = selected();
    if (names.isEmpty()) return;
    for (const QString& n : names) s_.mine.entries.remove(n);
    fill();
}

QStringList CategoryManagerDialog::choose(const QString& objectName, const QString& title, const QString& text, const QStringList& columns, const QList<Choice>& rows) {
    QDialog d(this);
    d.setObjectName(objectName);
    d.setWindowTitle(title);
    d.setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    auto* lay = new QVBoxLayout(&d);
    lay->setSpacing(9);
    auto* about = new QLabel(text);
    about->setObjectName("CategoryChoiceText");
    about->setWordWrap(true);
    lay->addWidget(about);
    auto* list = new QTreeWidget;
    list->setObjectName("CategoryChoiceList");
    list->setHeaderLabels(columns);
    list->setRootIsDecorated(false);
    list->setUniformRowHeights(true);
    QList<QTreeWidgetItem*> items;
    for (const Choice& c : rows) {
        const MameGame* g = s_.find(c.name);
        auto* it = new QTreeWidgetItem({c.name, g ? g->title : QString(), c.was, c.now, c.state});
        it->setCheckState(0, c.checked ? Qt::Checked : Qt::Unchecked);
        for (int col = 1; col < 4; ++col) it->setToolTip(col, it->text(col));
        items << it;
    }
    list->addTopLevelItems(items);
    for (int c = 0; c < 4; ++c) list->setColumnWidth(c, QList<int>{120, 190, 190, 190}[c]);
    lay->addWidget(list, 1);
    auto* bottom = new QHBoxLayout;
    auto* all = button(tr("Check All"), "CategoryChoiceAll");
    auto* none = button(tr("Uncheck All"), "CategoryChoiceNone");
    connect(all, &QPushButton::clicked, &d, [items] { for (auto* i : items) i->setCheckState(0, Qt::Checked); });
    connect(none, &QPushButton::clicked, &d, [items] { for (auto* i : items) i->setCheckState(0, Qt::Unchecked); });
    auto* ok = button(tr("OK"), "CategoryChoiceOk");
    ok->setDefault(true);
    auto* cancel = button(tr("Cancel"), "CategoryChoiceCancel");
    connect(ok, &QPushButton::clicked, &d, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, &d, &QDialog::reject);
    bottom->addWidget(all);
    bottom->addWidget(none);
    bottom->addStretch(1);
    bottom->addWidget(ok);
    bottom->addWidget(cancel);
    lay->addLayout(bottom);
    d.resize(860, 440);
    QStringList out;
    if (d.exec() != QDialog::Accepted) return out;
    for (auto* i : items)
        if (i->checkState(0) == Qt::Checked) out << i->text(0);
    return out;
}

void CategoryManagerDialog::cleanUp() {
    QList<Choice> rows;
    for (const int wanted : {int(UserCategories::Same), int(UserCategories::Different), NotListed})
        for (auto it = s_.mine.entries.begin(); it != s_.mine.entries.end(); ++it) {
            const int st = statusOf(it.key());
            if (st != wanted) continue;
            const CategoryEntry c = catverOf(it.key());
            auto both = [](const CategoryEntry& e) { return e.category.isEmpty() || e.version.isEmpty() ? e.category + e.version : e.category + "  [" + e.version + ']'; };
            rows << Choice{it.key(), both(*it), both({it->category.isEmpty() ? QString() : c.category, it->version.isEmpty() ? QString() : c.version}),
                           statusText(st), st == UserCategories::Same};
        }
    if (rows.isEmpty()) {
        QMessageBox::information(this, tr("Clean Up"), tr("There's nothing to clean up: catver.ini doesn't have any of the games you changed yet."));
        return;
    }
    const QStringList gone = choose("CategoryCleanUp", tr("Clean Up"),
                                    tr("The checked changes are removed, and those games then have what catver.ini says. Unchecked ones stay yours."),
                                    {tr("Set"), tr("Title"), tr("My Category"), tr("In catver.ini"), tr("Status")}, rows);
    if (gone.isEmpty()) return;
    for (const QString& n : gone) s_.mine.entries.remove(n);
    backup_ = true;
    fill();
}

void CategoryManagerDialog::importFile() {
    const QString file = QFileDialog::getOpenFileName(this, tr("Import Categories"), s_.filtersFolder, tr("Category files (*.ini)"));
    if (file.isEmpty()) return;
    CategoryMap in;
    bool mature = false;
    if (!UserCategories::read(file, in, &mature) || in.isEmpty()) {
        QMessageBox::information(this, tr("Import Categories"), tr("No categories were found in %1.").arg(QFileInfo(file).fileName()));
        return;
    }
    QList<Choice> added, differ;
    CategoryMap merged;
    int same = 0, unknown = 0;
    for (auto it = in.begin(); it != in.end(); ++it) {
        const MameGame* g = s_.find(it.key());
        if (!g) { ++unknown; continue; }
        const CategoryEntry catver = catverOf(it.key()), mine = s_.mine.entries.value(it.key());
        const CategoryEntry now{mine.category.isEmpty() ? catver.category.isEmpty() ? g->category : catver.category : mine.category,
                                mine.version.isEmpty() ? catver.version : mine.version};
        CategoryEntry e = *it;
        if (mature) e.category = UserCategories::withMature(now.category, true);
        // what the file changes; what it doesn't say, or says as catver.ini does, changes nothing
        const bool category = !e.category.isEmpty() && e.category != catver.category && e.category != mine.category;
        const bool version = !e.version.isEmpty() && e.version != UserCategories::versionText(catver.version) && e.version != mine.version;
        if (!category && !version) { ++same; continue; }
        const bool conflict = !mature && ((category && !mine.category.isEmpty()) || (version && !mine.version.isEmpty()));
        merged[it.key()] = {category ? e.category : mine.category, version ? e.version : mine.version};
        QStringList was, will;
        if (category) { was << (now.category.isEmpty() ? tr("(none)") : now.category); will << e.category; }
        if (version) { was << (now.version.isEmpty() ? tr("(none)") : now.version); will << e.version; }
        (conflict ? differ : added) << Choice{it.key(), was.join("  "), will.join("  "), conflict ? tr("Differs from yours") : tr("New"), !conflict};
    }
    QStringList about;
    if (same) about << tr("Already as in the file: %1.").arg(same);
    if (unknown) about << tr("Not in the games list, left out: %1.").arg(unknown);
    if (added.isEmpty() && differ.isEmpty()) {
        QMessageBox::information(this, tr("Import Categories"), (QStringList{tr("The file has nothing new for you.")} + about).join("\n\n"));
        return;
    }
    QString text = tr("The checked games get the file's category. Where the file differs from your own, yours is kept unless you check it.");
    if (!about.isEmpty()) text += "\n\n" + about.join(' ');
    const QStringList take = choose("CategoryImport", tr("Import Categories"), text,
                                    {tr("Set"), tr("Title"), tr("Now"), tr("In the File"), tr("Status")}, differ + added);
    if (take.isEmpty()) return;
    for (const QString& n : take) s_.mine.set(n, merged.value(n), catverOf(n));
    backup_ = true;
    fill();
}

void CategoryManagerDialog::exportFile() {
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    QString file = QFileDialog::getSaveFileName(this, tr("Export Categories"), QDir(folder).filePath("my_categories.ini"), tr("Category files (*.ini)"));
    if (file.isEmpty()) return;
    if (QFileInfo(file).suffix().isEmpty()) file += ".ini";
    if (!writeTextFile(file, s_.mine.toText("Categories from EmuLoader ReLoaded / " + QDate::currentDate().toString(Qt::ISODate)))) {
        FileProblem::cantSave(this, tr("Export Categories"), file);
        return;
    }
    QMessageBox::information(this, tr("Export Categories"), tr("Saved: %1").arg(QDir::toNativeSeparators(file)));
}

} // namespace eld
