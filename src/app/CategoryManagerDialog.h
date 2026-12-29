// CategoryManagerDialog - Category Manager (Menu Options > Games List > Category Manager): the user's own
// categories (UserCategories) beside catver.ini's. Edit, Remove, Import (catver.ini, category.ini, mature.ini
// ... or another user's export), Export (catver.ini's format) and Clean Up (the ones a newer catver.ini has made
// unnecessary). Nothing is changed until OK.
#pragma once

#include "CategoryDialog.h"
#include "UserCategories.h"

#include <QDialog>
#include <functional>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;

namespace eld {

class CategoryManagerDialog : public QDialog {
    Q_OBJECT
public:
    struct Setup {
        UserCategories mine;
        std::function<const MameGame*(const QString& name)> find; // a machine of the games list
        QStringList categories;   // the ones in use
        QString catverText;       // "catver.ini 0.282 / 10-Nov-25", "" = there's none
        QString filtersFolder;    // arcade\filters, where Import starts
        QString extrasIni;        // the window's size and columns
    };
    explicit CategoryManagerDialog(const Setup& setup, QWidget* parent = nullptr);

    const UserCategories& result() const { return s_.mine; }
    bool wantsBackup() const { return backup_; } // Import or Clean Up was used
    void cleanUp();

protected:
    void done(int r) override;

private:
    enum Column { Set, Title, Mine, Catver, Version, State, ColumnCount };
    CategoryEntry catverOf(const QString& name) const;
    int statusOf(const QString& name) const; // UserCategories::Status, or NotListed
    static QString statusText(int s);
    void fill();
    void showRows(); // the rows for the Show box and the search
    QStringList selected() const;
    void edit();
    void remove();
    void importFile();
    void exportFile();
    // A list to choose from: the checked ones' names; one run of a small window
    struct Choice { QString name, was, now, state; bool checked; };
    QStringList choose(const QString& objectName, const QString& title, const QString& text, const QStringList& columns, const QList<Choice>& rows);
    Setup s_;
    bool backup_ = false;
    QComboBox* which_ = nullptr;
    QLineEdit* search_ = nullptr;
    QTreeWidget* list_ = nullptr;
    QLabel* summary_ = nullptr;
    QPushButton *edit_ = nullptr, *remove_ = nullptr, *export_ = nullptr, *cleanUp_ = nullptr;
};

} // namespace eld
