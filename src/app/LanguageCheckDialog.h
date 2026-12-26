// LanguageCheckDialog - Help > Check a Language File...: lists the texts of a language file that are
// too long for the places they have, for translators. The check itself (LangCheck.h) changes the
// program's language and fonts while it works, so another copy of the program does it
// (--langcheck), with no window, and this one shows what it says.
#pragma once

#include "Language.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QProcess;
class QPushButton;

namespace eld {

class LanguageCheckDialog : public QDialog {
    Q_OBJECT
public:
    // current: the language in use, chosen at first; picturesFolder: the one suggested for the pictures
    LanguageCheckDialog(const QList<LanguageFile::Info>& langs, const QString& current, const QString& picturesFolder, QWidget* parent = nullptr);
    ~LanguageCheckDialog() override;

private:
    void browse();
    void check();
    void ended(const QString& problem); // "": it ran, and results_ has its report

    QComboBox* file_ = nullptr;
    QCheckBox* pictures_ = nullptr;
    QLineEdit* folder_ = nullptr;
    QPushButton* folderButton_ = nullptr;
    QPushButton* check_ = nullptr;
    QPushButton* copy_ = nullptr;
    QLabel* status_ = nullptr;
    QPlainTextEdit* results_ = nullptr;
    QProcess* run_ = nullptr;
};

} // namespace eld
