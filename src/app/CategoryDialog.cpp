#include "CategoryDialog.h"

#include <QCheckBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>

namespace eld {

QStringList CategoryDialog::choices(const QStringList& categories) {
    QStringList out;
    for (const QString& c : categories)
        if (const QString plain = UserCategories::withMature(c, false); !plain.isEmpty()) out << plain;
    out.sort(Qt::CaseInsensitive);
    out.erase(std::unique(out.begin(), out.end(), [](const QString& a, const QString& b) { return a.compare(b, Qt::CaseInsensitive) == 0; }),
              out.end());
    return out;
}

CategoryDialog::CategoryDialog(const QList<Game>& games, const UserCategories& mine, const QStringList& categories, QWidget* parent)
    : QDialog(parent), games_(games), mine_(mine), choices_(choices(categories)) {
    setObjectName("CategoryDialog");
    setWindowTitle(tr("Set Category"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    auto* lay = new QVBoxLayout(this);
    lay->setSpacing(9);

    auto* head = new QLabel("<b>" + tr("Games selected: %1").arg(games_.size()) + "</b>");
    head->setObjectName("CategoryGamesCount");
    lay->addWidget(head);
    auto* table = new QTreeWidget;
    table->setObjectName("CategoryGames");
    table->setHeaderLabels({tr("Set"), tr("Title"), tr("Category Now")});
    table->setRootIsDecorated(false);
    table->setUniformRowHeights(true);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    table->setFocusPolicy(Qt::NoFocus);
    bool first = true, sameCategory = true, sameVersion = true, anyMine = false;
    int mature = 0;
    for (const Game& g : games_) {
        const QString now = g.category.isEmpty() ? tr("(none)")
                          : g.from == CategoryFrom::Parent ? tr("%1 (its parent's)").arg(g.category) : g.category;
        auto* it = new QTreeWidgetItem({g.name, g.title, now});
        it->setToolTip(1, g.title);
        it->setToolTip(2, now);
        table->addTopLevelItem(it);
        const QString plain = UserCategories::withMature(g.category, false);
        if (first) {
            category0_ = plain;
            version0_ = g.version;
        }
        sameCategory &= plain == category0_;
        sameVersion &= g.version == version0_;
        mature += UserCategories::isMature(g.category);
        anyMine |= mine_.entries.contains(g.name.toLower());
        first = false;
    }
    if (!sameCategory) category0_.clear();
    if (!sameVersion) version0_.clear();
    mature0_ = mature == 0 ? Qt::Unchecked : mature == games_.size() ? Qt::Checked : Qt::PartiallyChecked;
    table->header()->resizeSection(0, 105);
    table->header()->resizeSection(1, 235);
    const int rows = std::clamp(int(games_.size()), 1, 5);
    table->setFixedHeight(table->header()->sizeHint().height() + rows * std::max(18, table->sizeHintForRow(0)) + 8);
    lay->addWidget(table);

    const QString stays = tr("(not the same: stays as it is)");
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(7);
    category_ = new QLineEdit(category0_);
    category_->setObjectName("CategoryText");
    category_->setClearButtonEnabled(true);
    category_->installEventFilter(this);
    if (!sameCategory) category_->setPlaceholderText(stays);
    auto* categoryLabel = new QLabel(tr("Category:"));
    categoryLabel->setBuddy(category_);
    grid->addWidget(categoryLabel, 0, 0);
    grid->addWidget(category_, 0, 1);
    list_ = new QListWidget;
    list_->setObjectName("CategoryList");
    list_->setUniformItemSizes(true);
    list_->setMinimumHeight(165);
    list_->setLayoutDirection(Qt::LeftToRight); // (the names are English in every language)
    grid->addWidget(list_, 1, 1);
    grid->setRowStretch(1, 1);
    auto* note = new QLabel(tr("Type to search the categories already in use, or to add your own. Keep them in English: the "
                               "Miscellaneous Filters look for words such as \"casino\" or \"quiz\"."));
    note->setWordWrap(true);
    note->setMinimumHeight(note->heightForWidth(400));
    note->setForegroundRole(QPalette::PlaceholderText);
    grid->addWidget(note, 2, 1);
    mature_ = new QCheckBox(tr("Mature"));
    mature_->setObjectName("CategoryMatureGame");
    mature_->setToolTip(tr("An adult game: the Mature check box of the Miscellaneous Filters hides it"));
    mature_->setTristate(mature0_ == Qt::PartiallyChecked);
    mature_->setCheckState(mature0_);
    grid->addWidget(mature_, 3, 1);
    version_ = new QLineEdit(version0_);
    version_->setObjectName("CategoryVersion");
    version_->setFixedWidth(sameVersion ? 90 : 230);
    if (!sameVersion) version_->setPlaceholderText(stays);
    auto* versionLabel = new QLabel(tr("Version Added:"));
    versionLabel->setBuddy(version_);
    auto* versionNote = new QLabel(tr("The MAME version it first appeared in"));
    versionNote->setForegroundRole(QPalette::PlaceholderText);
    auto* versionRow = new QHBoxLayout;
    versionRow->addWidget(version_);
    versionRow->addSpacing(8);
    versionRow->addWidget(versionNote, 1);
    grid->addWidget(versionLabel, 4, 0);
    grid->addLayout(versionRow, 4, 1);
    grid->setColumnStretch(1, 1);
    lay->addLayout(grid, 1);

    auto* line = new QFrame;
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    lay->addWidget(line);
    auto* bottom = new QHBoxLayout;
    auto* revert = new QPushButton(tr("Revert to catver.ini"));
    revert->setObjectName("CategoryRevert");
    revert->setToolTip(tr("Takes away your own category and version of these games: catver.ini's are used again"));
    revert->setAutoDefault(false);
    revert->setEnabled(anyMine);
    connect(revert, &QPushButton::clicked, this, [this] {
        for (const Game& g : games_) mine_.entries.remove(g.name.toLower());
        QDialog::accept();
    });
    auto* ok = new QPushButton(tr("OK"));
    ok->setObjectName("CategoryOk");
    ok->setDefault(true);
    connect(ok, &QPushButton::clicked, this, &CategoryDialog::accept);
    auto* cancel = new QPushButton(tr("Cancel"));
    cancel->setObjectName("CategoryCancel");
    cancel->setAutoDefault(false);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    bottom->addWidget(revert);
    bottom->addStretch(1);
    bottom->addWidget(ok);
    bottom->addWidget(cancel);
    lay->addLayout(bottom);

    filter({}); // all of them, the one in use selected
    connect(category_, &QLineEdit::textEdited, this, &CategoryDialog::filter);
    connect(list_, &QListWidget::itemClicked, this, [this](QListWidgetItem* it) { category_->setText(it->text()); });
    connect(list_, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* it) {
        if (it && list_->hasFocus()) category_->setText(it->text()); // (the arrow keys)
    });
    connect(list_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* it) {
        category_->setText(it->text());
        accept();
    });
    resize(600, sizeHint().height());
    category_->setFocus();
    category_->selectAll();
}

// The categories with every word typed ("" = all), the one in the box selected.
void CategoryDialog::filter(const QString& typed) {
    const QStringList words = typed.toLower().split(' ', Qt::SkipEmptyParts);
    const QString now = category_->text().simplified();
    list_->clear();
    for (const QString& c : choices_)
        if (std::all_of(words.begin(), words.end(), [&](const QString& w) { return c.contains(w, Qt::CaseInsensitive); })) list_->addItem(c);
    const auto same = list_->findItems(now, Qt::MatchFixedString);
    if (now.isEmpty() || same.isEmpty()) return;
    list_->setCurrentItem(same.first());
    list_->scrollToItem(same.first(), QAbstractItemView::PositionAtCenter);
}

// Down from the box: into the list
bool CategoryDialog::eventFilter(QObject* o, QEvent* e) {
    if (o == category_ && e->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(e)->key() == Qt::Key_Down && list_->count()) {
        list_->setFocus();
        list_->setCurrentRow(std::max(0, list_->currentRow()));
        category_->setText(list_->currentItem()->text());
        return true;
    }
    return QDialog::eventFilter(o, e);
}

void CategoryDialog::accept() {
    QString typed = category_->text().simplified();
    if (UserCategories::isMature(typed)) { // (typed with catver.ini's mark)
        typed = UserCategories::withMature(typed, false);
        mature_->setCheckState(Qt::Checked);
    }
    if (typed != category0_ && !typed.isEmpty()) {
        const auto known = std::find_if(choices_.begin(), choices_.end(), [&](const QString& c) { return c.compare(typed, Qt::CaseInsensitive) == 0; });
        if (known != choices_.end()) {
            typed = *known;
        } else if (QMessageBox::question(this, windowTitle(),
                                         tr("\"%1\" isn't one of the categories in use. Add it as a new category?").arg(typed),
                                         QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
            category_->setFocus();
            return;
        }
    }
    const bool newCategory = typed != category0_, newMature = mature_->checkState() != mature0_;
    const bool newVersion = version_->text().simplified() != version0_;
    for (const Game& g : games_) {
        CategoryEntry e = mine_.entries.value(g.name.toLower());
        if (newCategory && typed.isEmpty() && !newMature) {
            e.category.clear(); // emptied: catver.ini's again
        } else if (newCategory || newMature) {
            const QString plain = newCategory ? typed : UserCategories::withMature(g.category, false);
            const bool on = newMature && mature_->checkState() != Qt::PartiallyChecked ? mature_->isChecked() : UserCategories::isMature(g.category);
            e.category = UserCategories::withMature(plain, on);
        }
        if (newVersion) e.version = version_->text();
        mine_.set(g.name, e, g.catver);
    }
    QDialog::accept();
}

} // namespace eld
