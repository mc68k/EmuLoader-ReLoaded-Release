#include "LanguageCheckDialog.h"

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

namespace eld {

LanguageCheckDialog::LanguageCheckDialog(const QList<LanguageFile::Info>& langs, const QString& current, const QString& picturesFolder, QWidget* parent)
    : QDialog(parent) {
    setObjectName("LanguageCheckDialog");
    setWindowTitle(tr("Check a Language File"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    auto* lay = new QVBoxLayout(this);
    lay->setSpacing(10);
    auto* about = new QLabel(tr("Lists the translated texts that are too long for the places they have."));
    about->setWordWrap(true);
    lay->addWidget(about);

    auto button = [this](const QString& text, const char* name) {
        auto* b = new QPushButton(text, this);
        b->setObjectName(name);
        b->setAutoDefault(false);
        return b;
    };
    auto* grid = new QGridLayout;
    auto* label = new QLabel(tr("Language file:"));
    file_ = new QComboBox;
    file_->setObjectName("LangCheckFile");
    file_->setMinimumWidth(320);
    label->setBuddy(file_);
    for (const auto& l : langs) {
        if (l.file.isEmpty() || l.id == "English") continue; // (English is what the others are compared with)
        file_->addItem(l.name + " (" + QFileInfo(l.file).fileName() + ")", l.file);
        file_->setItemData(file_->count() - 1, QDir::toNativeSeparators(l.file), Qt::ToolTipRole);
        if (l.matches(current)) file_->setCurrentIndex(file_->count() - 1);
    }
    auto* browseFile = button("...", "LangCheckBrowse");
    connect(browseFile, &QPushButton::clicked, this, [this] { browse(); });
    browseFile->setFixedWidth(40);
    grid->addWidget(label, 0, 0);
    grid->addWidget(file_, 0, 1);
    grid->addWidget(browseFile, 0, 2);
    pictures_ = new QCheckBox(tr("Save a picture of each window in this folder:"));
    pictures_->setObjectName("LangCheckPictures");
    folder_ = new QLineEdit(QDir::toNativeSeparators(picturesFolder));
    folder_->setObjectName("LangCheckFolder");
    folderButton_ = button("...", "LangCheckFolderBrowse");
    folderButton_->setFixedWidth(40);
    connect(folderButton_, &QPushButton::clicked, this, [this] {
        const QString d = QFileDialog::getExistingDirectory(this, tr("Select Folder"), folder_->text());
        if (!d.isEmpty()) folder_->setText(QDir::toNativeSeparators(d));
    });
    for (QWidget* w : {static_cast<QWidget*>(folder_), static_cast<QWidget*>(folderButton_)}) {
        w->setEnabled(false);
        connect(pictures_, &QCheckBox::toggled, w, &QWidget::setEnabled);
    }
    grid->addWidget(pictures_, 1, 0, 1, 3);
    grid->addWidget(folder_, 2, 0, 1, 2);
    grid->addWidget(folderButton_, 2, 2);
    grid->setColumnStretch(1, 1);
    lay->addLayout(grid);

    status_ = new QLabel;
    status_->setObjectName("LangCheckStatus");
    status_->setWordWrap(true);
    status_->setTextFormat(Qt::RichText);
    status_->setOpenExternalLinks(true);
    lay->addWidget(status_);
    results_ = new QPlainTextEdit;
    results_->setObjectName("LangCheckResults");
    results_->setReadOnly(true);
    results_->setLineWrapMode(QPlainTextEdit::NoWrap);
    results_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    results_->setMinimumHeight(200);
    results_->setLayoutDirection(Qt::LeftToRight); // (the report is in English)
    lay->addWidget(results_, 1);

    auto* bottom = new QHBoxLayout;
    copy_ = button(tr("Copy"), "LangCheckCopy");
    copy_->setEnabled(false);
    connect(copy_, &QPushButton::clicked, this, [this] { QGuiApplication::clipboard()->setText(results_->toPlainText()); });
    check_ = button(tr("Check"), "LangCheckRun");
    check_->setDefault(true);
    check_->setEnabled(file_->count() > 0);
    connect(check_, &QPushButton::clicked, this, [this] { check(); });
    auto* close = button(tr("Close"), "LangCheckClose");
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
    bottom->addWidget(copy_);
    bottom->addStretch(1);
    bottom->addWidget(check_);
    bottom->addWidget(close);
    lay->addLayout(bottom);
    resize(640, 460);
}

LanguageCheckDialog::~LanguageCheckDialog() {
    if (!run_) return;
    run_->disconnect(this);
    run_->kill(); // (closed while it was checking)
    run_->waitForFinished(2000);
}

void LanguageCheckDialog::browse() {
    const QString now = file_->currentData().toString();
    const QString f = QFileDialog::getOpenFileName(this, tr("Check a Language File"), now.isEmpty() ? QString() : QFileInfo(now).absolutePath(),
                                                   tr("Language files (*.ini)"));
    if (f.isEmpty()) return;
    int i = file_->findData(f);
    if (i < 0) {
        file_->addItem(QDir::toNativeSeparators(f), f);
        i = file_->count() - 1;
    }
    file_->setCurrentIndex(i);
    check_->setEnabled(!run_);
}

void LanguageCheckDialog::check() {
    if (run_ || file_->currentIndex() < 0) return;
    QStringList args{"--langcheck", file_->currentData().toString()};
    if (pictures_->isChecked() && !folder_->text().trimmed().isEmpty())
        args << "--grab" << QDir::fromNativeSeparators(folder_->text().trimmed());
    results_->clear();
    copy_->setEnabled(false);
    check_->setEnabled(false);
    status_->setText(tr("Checking..."));
    run_ = new QProcess(this);
    run_->setStandardErrorFile(QProcess::nullDevice());
    connect(run_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) ended(tr("The check couldn't be run."));
    });
    connect(run_, &QProcess::finished, this, [this, args](int code, QProcess::ExitStatus how) {
        if (how != QProcess::NormalExit) return ended(tr("The check couldn't be run."));
        if (code == 255) return ended(tr("The language file can't be read."));
        const QString report = QString::fromUtf8(run_->readAllStandardOutput()).replace("\r\n", "\n").trimmed();
        if (report.isEmpty()) return ended(tr("The check couldn't be run."));
        results_->setPlainText(report);
        ended({});
        QString said = (code == 0 ? tr("Every text fits.") : tr("Texts that are too long: %1").arg(code)).toHtmlEscaped();
        if (args.size() > 3) // the pictures' folder, to open
            said += QStringLiteral("<br><a href=\"%1\">%2</a>")
                        .arg(QUrl::fromLocalFile(QDir(args[3]).absolutePath()).toString(QUrl::FullyEncoded).toHtmlEscaped(), QDir::toNativeSeparators(args[3]).toHtmlEscaped());
        status_->setText(said);
    });
    run_->start(QCoreApplication::applicationFilePath(), args);
}

void LanguageCheckDialog::ended(const QString& problem) {
    status_->setText(problem.toHtmlEscaped());
    copy_->setEnabled(problem.isEmpty());
    check_->setEnabled(true);
    if (run_) run_->deleteLater();
    run_ = nullptr;
}

} // namespace eld
