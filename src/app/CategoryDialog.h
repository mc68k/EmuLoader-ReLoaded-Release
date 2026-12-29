// CategoryDialog - Set Category (games list's right-click menu, and Edit in the Category Manager): the
// Category, Mature and Version Added of one or more of MAME's machines. The user's own are kept apart
// from catver.ini (UserCategories). What the games don't have in common stays as it is unless changed.
#pragma once

#include "UserCategories.h"

#include <QDialog>
#include <QList>
#include <QStringList>

class QCheckBox;
class QLineEdit;
class QListWidget;

namespace eld {

class CategoryDialog : public QDialog {
    Q_OBJECT
public:
    struct Game {
        QString name, title;
        QString category, version; // as shown now
        CategoryFrom from = CategoryFrom::None;
        CategoryEntry catver; // what catver.ini says
    };
    // categories: the ones in use, to choose from
    CategoryDialog(const QList<Game>& games, const UserCategories& mine, const QStringList& categories, QWidget* parent = nullptr);

    // The user's categories with the changes made here (after Accepted)
    const UserCategories& result() const { return mine_; }

    // The categories to choose from: without "* Mature *" (the check box adds it), sorted, each once
    static QStringList choices(const QStringList& categories);

protected:
    bool eventFilter(QObject* o, QEvent* e) override;

private:
    void filter(const QString& typed);
    void accept() override;
    QList<Game> games_;
    UserCategories mine_;
    QStringList choices_;
    QLineEdit *category_ = nullptr, *version_ = nullptr;
    QListWidget* list_ = nullptr;
    QCheckBox* mature_ = nullptr;
    QString category0_, version0_; // as they were
    Qt::CheckState mature0_ = Qt::Unchecked;
};

} // namespace eld
