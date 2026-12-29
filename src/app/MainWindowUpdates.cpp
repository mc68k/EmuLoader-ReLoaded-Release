// MainWindow: is there a newer EmuLoader ReLoaded? Help > Check for Updates, and once a week a few
// seconds after EmuLoader starts (Settings > General > Check for Updates Once a Week, on by
// default). Only GitHub's latest release of the release repository is asked for (UpdateCheck,
// UpdateFetch). A newer version is offered with what's new, and two ways to get it:
//   Install Update      EmuLoader downloads the release's Windows zip (UpdateDownload), checks
//                       it, puts its files in the program folder (UpdateInstall: the files it
//                       replaces go to previous-version) and restarts on the new version
//   Download It Myself  the release's page, with the zip
// EmuLoaderRL.ini [EmuLoaderRL]: CheckForUpdates, LastUpdateCheck (when it last had an answer,
// UTC) and SkipUpdateVersion (the version the user said to skip).
#include "BuildRev.h"
#include "Language.h"
#include "MainWindow.h"
#include "TextFile.h"

#include "DiagnosticLog.h"
#include "ElWidgets.h"
#include "SplashScreen.h"
#include "UpdateCheck.h"
#include "UpdateDownload.h"
#include "UpdateFetch.h"
#include "UpdateInstall.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPointer>
#include <QProgressDialog>
#include <QPushButton>
#include <QScreen>
#include <QScrollBar>
#include <QTextDocument>
#include <QTextBrowser>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <functional>
#include <memory>

namespace eld {

namespace {
constexpr qint64 kWeekSeconds = 7 * 24 * 3600;
const char* kReleasesPage = "https://github.com/mc68k/EmuLoader-ReLoaded-Release/releases";
QString shownVersion(const QString& tag) {
    QString v = tag;
    if (v.startsWith('v') || v.startsWith('V')) v.remove(0, 1);
    return v;
}
// Install Update is for the Windows version and the AppImage, from a release that has its download
bool canInstall(const UpdateCheck::Release& r) {
#ifdef Q_OS_WIN
    return !r.zip.url.isEmpty();
#else
    return !r.zip.url.isEmpty() && (!appImageFile().isEmpty() || qEnvironmentVariableIsSet("EMULOADER_UPDATE_URL")); // (an answer from a file)
#endif
}
// On Linux it's built from the source: the commands that do that, in place of a download
bool showsCommands() {
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    return false;
#else
    return appImageFile().isEmpty();
#endif
}
} // namespace

void MainWindow::setupUpdateCheck() {
    // Help > Check for Updates..., after the guide
    if (QAction* before = menus_.action("MenuHelpViewQuickSetupGuide")) {
        auto* check = new QAction(tr("Check for Updates..."), before->parent());
        check->setObjectName("MenuCheckForUpdates");
        check->setToolTip(tr("Asks GitHub whether there's a newer version of EmuLoader ReLoaded"));
        connect(check, &QAction::triggered, this, [this] { checkForUpdates(true); });
        if (auto* m = qobject_cast<QMenu*>(before->parent())) m->insertAction(before, check);
    }
    // started by Install Update: says so
    if (QCoreApplication::arguments().contains("--after-update")) {
        DiagnosticLog::write("update", "Started after an update: " EL_VERSION_LABEL);
        whenNothingShown([this] {
            QMessageBox box(QMessageBox::Information, tr("Update Installed"),
                            tr("EmuLoader ReLoaded has been updated to %1.").arg(QStringLiteral(EL_VERSION_LABEL)),
                            QMessageBox::Ok, this);
            box.setObjectName("UpdateInstalled");
            box.setInformativeText(tr("The version it replaced is kept in the previous-version folder, "
                                      "in case you want to go back to it."));
            box.exec();
        });
    }
    // the weekly check: a few seconds after the start, so it never holds it up
    QTimer::singleShot(5000, this, [this] { autoCheckForUpdates(); });
}

void MainWindow::whenNothingShown(std::function<void()> fn) {
    // (each wait holds it; it holds itself only weakly, so it's gone once it has run)
    auto run = std::make_shared<std::function<void()>>();
    std::weak_ptr<std::function<void()>> self = run;
    *run = [this, fn, self] {
        if (StartupSplash::active() || !isVisible() || QApplication::activeModalWidget() || QApplication::activePopupWidget()) {
            if (auto again = self.lock()) QTimer::singleShot(500, this, [again] { (*again)(); });
            return;
        }
        fn();
    };
    (*run)();
}

void MainWindow::autoCheckForUpdates() {
    WinIni& ini = fe_.ini();
    if (!ini.readBool("EmuLoaderRL", "CheckForUpdates", false)) return; // (asked at the first start: askUpdateCheck)
    const QDateTime last = QDateTime::fromString(ini.readString("EmuLoaderRL", "LastUpdateCheck"), Qt::ISODate);
    const QDateTime now = QDateTime::currentDateTimeUtc();
    // (a date in the future: the clock was changed; checked again)
    if (last.isValid() && last <= now && last.secsTo(now) < kWeekSeconds) return;
    checkForUpdates(false);
}

void MainWindow::checkForUpdates(bool manual) {
    if (updateChecking_) return;
    updateChecking_ = true;
    const QString url = UpdateCheck::url();
    DiagnosticLog::write("update", QString("Checking for updates%1: %2").arg(manual ? " (Help menu)" : "").arg(url));
    fetchUpdateInfo(url, this, [this, manual](const FetchResult& r) {
        updateChecking_ = false;
        const QString running = QStringLiteral(EL_VERSION_LABEL);
        UpdateCheck::Release release;
        QString why;
        UpdateCheck::Answer answer = UpdateCheck::Answer::Unreadable;
        if (r.status == 404) answer = UpdateCheck::Answer::NoneYet;
        else if (r.status == 200) answer = UpdateCheck::parse(r.body, &release, &why, appImageFile().isEmpty() ? UpdateCheck::kWindowsDownload : UpdateCheck::kAppImageDownload);
        else if (r.status == 403 || r.status == 429) why = tr("GitHub is limiting how often it can be asked; try again in an hour");
        else if (r.status != 0) why = tr("GitHub answered with an error (%1)").arg(r.status);
        else why = r.error;
        DiagnosticLog::write("update", QString("Update check: status %1, %2").arg(r.status)
                                           .arg(answer == UpdateCheck::Answer::Release ? "latest " + release.tag
                                                : answer == UpdateCheck::Answer::NoneYet ? QString("no release yet")
                                                                                         : "no answer: " + why));
        WinIni& ini = fe_.ini();
        if (answer != UpdateCheck::Answer::Unreadable) { // an answer: the next weekly check a week from now
            ini.writeString("EmuLoaderRL", "LastUpdateCheck", QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
            fe_.saveIni();
        }
        const bool isNewer = answer == UpdateCheck::Answer::Release && UpdateCheck::newer(release.tag, running);
        if (!manual) {
            // the weekly check speaks up only about a newer version, and not one the user skipped
            if (!isNewer || release.tag.compare(ini.readString("EmuLoaderRL", "SkipUpdateVersion"), Qt::CaseInsensitive) == 0) return;
        }
        auto show = [this, manual, isNewer, answer, why, running](const UpdateCheck::Release& release) {
            whenNothingShown([this, manual, isNewer, answer, release, why, running] {
                const QString product = QStringLiteral(EL_PRODUCT_NAME);
                if (!isNewer) {
                    if (answer == UpdateCheck::Answer::Release)
                        QMessageBox::information(this, tr("Check for Updates"),
                                                 tr("You have the latest version: %1 %2.").arg(product, running));
                    else if (answer == UpdateCheck::Answer::NoneYet)
                        QMessageBox::information(this, tr("Check for Updates"),
                                                 tr("No release of %1 has been published yet. You have %2.").arg(product, running));
                    else
                        QMessageBox::warning(this, tr("Check for Updates"),
                                             tr("EmuLoader ReLoaded couldn't check for updates: %1.").arg(why) + "\n\n" +
                                                 tr("Check the internet connection and try again later."));
                    return;
                }
                // the offer: the versions, what's new, and the ways to get it
                const bool install = canInstall(release), commands = !install && showsCommands();
                QDialog box(this);
                box.setObjectName("UpdateAvailable");
                box.setWindowTitle(tr("Update Available"));
                auto* lay = new QVBoxLayout(&box);
                auto* head = new QLabel(tr("%1 %2 is available. You have %3.").arg(product, shownVersion(release.tag), running));
                QFont hf = head->font();
                hf.setBold(true);
                hf.setPointSizeF(hf.pointSizeF() * 1.15);
                head->setFont(hf);
                lay->addWidget(head);
                if (!release.notes.trimmed().isEmpty()) {
                    lay->addWidget(new QLabel(tr("What's new:")));
                    auto* notes = new QTextBrowser;
                    notes->setObjectName("UpdateNotes");
                    notes->setOpenExternalLinks(true);
                    QFont nf = notes->font(); // (larger than the window's text: it's there to be read)
                    nf.setPointSizeF(nf.pointSizeF() * 1.2);
                    notes->setFont(nf);
                    notes->document()->setDefaultFont(nf);
                    notes->setMarkdown(release.notes);
                    notes->setMinimumSize(560, 240);
                    lay->addWidget(notes, 1);
                }
                QString info = install ? tr("Install Update downloads the new version and installs it, then restarts EmuLoader ReLoaded. "
                                            "Your settings, games lists and favorites stay as they are, and this version is kept "
                                            "in the previous-version folder.") + "\n\n" +
                                             (appImageFile().isEmpty() ? tr("Download It Myself opens the release's page, with the zip.")
                                                                       : tr("Download It Myself opens the release's page, with the download."))
                               : commands ? tr("To update, run these commands in a terminal. They get the new version, build it and "
                                               "install it, which takes a few minutes. Then start EmuLoader ReLoaded again. Your settings, "
                                               "games lists and favorites stay as they are.")
                                       : tr("Download It Myself opens the release's page, with the download.");
                if (!manual) info += "\n\n" + tr("Turn Off stops the weekly check. It can be turned on again in Settings > General.");
                auto* infoLabel = new QLabel(info);
                infoLabel->setWordWrap(true);
                infoLabel->setMinimumWidth(580); // (a dialog doesn't make room for wrapped lines by itself)
                infoLabel->setMinimumHeight(infoLabel->heightForWidth(580));
                lay->addWidget(infoLabel);
                const QString toRun = commands ? UpdateInstall::buildCommands(QCoreApplication::applicationDirPath()).join('\n') : QString();
                if (commands) {
                    auto* shown = new QPlainTextEdit(toRun);
                    shown->setObjectName("UpdateCommands");
                    shown->setReadOnly(true);
                    shown->setLineWrapMode(QPlainTextEdit::NoWrap);
                    shown->setLayoutDirection(Qt::LeftToRight);
                    shown->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
                    const int lines = int(toRun.count('\n')) + 1;
                    shown->setFixedHeight(QFontMetrics(shown->font()).lineSpacing() * lines + 2 * shown->frameWidth() +
                                          2 * int(shown->document()->documentMargin()) + shown->horizontalScrollBar()->sizeHint().height());
                    lay->addWidget(shown);
                }
                auto* buttons = new QDialogButtonBox;
                enum Choice { None, Install, Page, Skip, Later, Off };
                auto choice = std::make_shared<Choice>(Later);
                auto add = [&](const QString& text, const char* name, Choice c, QDialogButtonBox::ButtonRole role) {
                    QPushButton* b = buttons->addButton(text, role);
                    b->setObjectName(name);
                    connect(b, &QPushButton::clicked, &box, [&box, choice, c] {
                        *choice = c;
                        box.accept();
                    });
                    return b;
                };
                QPushButton* first = nullptr;
                if (install) first = add(tr("Install Update"), "UpdateInstall", Install, QDialogButtonBox::AcceptRole);
                if (commands) { // (the window stays, for the commands to be read)
                    first = buttons->addButton(tr("Copy Commands"), QDialogButtonBox::ActionRole);
                    first->setObjectName("UpdateCopyCommands");
                    connect(first, &QPushButton::clicked, &box, [first, toRun] {
                        QGuiApplication::clipboard()->setText(toRun + '\n');
                        first->setText(tr("Copied"));
                    });
                }
                QPushButton* page = add(commands ? tr("Release Page") : tr("Download It Myself"), "UpdateDownloadMyself", Page, QDialogButtonBox::AcceptRole);
                add(tr("Skip This Version"), "UpdateSkip", Skip, QDialogButtonBox::ActionRole);
                add(tr("Remind Me Later"), "UpdateLater", Later, QDialogButtonBox::RejectRole);
                if (!manual) add(tr("Turn Off"), "UpdateTurnOff", Off, QDialogButtonBox::DestructiveRole);
                (first ? first : page)->setDefault(true);
                lay->addWidget(buttons);
                // room for the notes: a good part of the screen, and it can be made larger
                if (box.findChild<QTextBrowser*>("UpdateNotes")) {
                    box.setSizeGripEnabled(true);
                    const QRect room = screen() ? screen()->availableGeometry() : QRect(0, 0, 1024, 768);
                    box.resize(box.sizeHint().expandedTo(QSize(900, 680)).boundedTo(room.size() * 9 / 10));
                }
                box.exec(); // (Esc or the window's X: Remind Me Later)
                WinIni& settings = fe_.ini();
                switch (*choice) {
                case Install: installUpdate(release); break;
                case Page:
                    QDesktopServices::openUrl(QUrl(release.page.isEmpty() ? QString::fromLatin1(kReleasesPage) : release.page));
                    break;
                case Skip:
                    settings.writeString("EmuLoaderRL", "SkipUpdateVersion", release.tag);
                    fe_.saveIni();
                    break;
                case Off:
                    settings.writeInteger("EmuLoaderRL", "CheckForUpdates", 0);
                    fe_.saveIni();
                    break;
                default: break;
                }
            });
        };
        // what's new in EmuLoader's language, when it has been translated (else in English)
        const QString translated = isNewer ? UpdateCheck::notesUrl(release.tag, installedLanguage()) : QString();
        if (translated.isEmpty()) return show(release);
        updateChecking_ = true;
        fetchUpdateInfo(translated, this, [this, release, show](const FetchResult& n) mutable {
            updateChecking_ = false;
            const QString text = QString::fromUtf8(n.body).trimmed();
            DiagnosticLog::write("update", QString("What's new in %1: status %2").arg(installedLanguage()).arg(n.status));
            if (n.status == 200 && !text.isEmpty()) release.notes = text;
            show(release);
        });
    });
}

void MainWindow::installUpdate(const UpdateCheck::Release& release) {
    const QString image = appImageFile(); // ("": the program folder)
    const QString programDir = image.isEmpty() ? QCoreApplication::applicationDirPath() : QFileInfo(image).absolutePath();
    const QString version = shownVersion(release.tag);
    // when it can't: why, and the release's page instead
    auto cantInstall = [this, release](const QString& why) {
        DiagnosticLog::write("update", "Install Update failed: " + why);
        QMessageBox box(QMessageBox::Warning, tr("Install Update"), tr("The update couldn't be installed: %1.").arg(why),
                        QMessageBox::NoButton, this);
        box.setObjectName("UpdateFailed");
        box.setInformativeText(tr("Nothing was changed. You can download the update yourself from its page."));
        QPushButton* page = box.addButton(tr("Download It Myself"), QMessageBox::AcceptRole);
        box.addButton(QMessageBox::Cancel);
        box.setDefaultButton(page);
        box.exec();
        if (box.clickedButton() == page)
            QDesktopServices::openUrl(QUrl(release.page.isEmpty() ? QString::fromLatin1(kReleasesPage) : release.page));
    };
    if (!UpdateInstall::canWrite(programDir)) {
        cantInstall(tr("EmuLoader ReLoaded isn't allowed to change the files in its folder (%1)").arg(QDir::toNativeSeparators(programDir)));
        return;
    }
    // GitHub gives each download's checksum, and the download is checked against it; without
    // one, a damaged or changed download can't be told apart, so it's the user's choice
    if (release.zip.sha256.isEmpty()) {
        DiagnosticLog::write("update", "Install Update: the release has no checksum");
        QMessageBox box(QMessageBox::Warning, tr("Install Update"),
                        tr("GitHub didn't give a checksum for this download, so EmuLoader ReLoaded can't check that it arrives whole "
                           "and unchanged."),
                        QMessageBox::Ok | QMessageBox::Cancel, this);
        box.setObjectName("UpdateUnverified");
        box.setInformativeText(tr("Install it anyway? Cancel changes nothing; you can download the update yourself from "
                                  "its page instead."));
        box.setDefaultButton(QMessageBox::Cancel);
        if (box.exec() != QMessageBox::Ok) {
            DiagnosticLog::write("update", "Install Update: not installed without a checksum");
            return;
        }
    }
    const QString work = UpdateInstall::workFolder(programDir);
    QDir(work).removeRecursively();
    QDir().mkpath(work);
    const QString zip = QDir(work).filePath(release.zip.name.isEmpty() ? QStringLiteral("update.zip") : release.zip.name);
    DiagnosticLog::write("update", "Install Update: downloading " + release.zip.url);

    auto* progress = new QProgressDialog(tr("Downloading %1 %2...").arg(QStringLiteral(EL_PRODUCT_NAME), version), tr("Cancel"), 0,
                                         release.zip.size > 0 ? 1000 : 0, this);
    progress->setObjectName("UpdateDownloading");
    progress->setWindowTitle(tr("Install Update"));
    progress->setWindowModality(Qt::WindowModal);
    progress->setMinimumDuration(0);
    progress->setAutoClose(false);
    progress->setAutoReset(false);
    progress->setValue(0);
    const QString large = QLocale().formattedDataSize(qint64(888.88 * 1024 * 1024)); // (as wide as a size gets)
    steadyProgress(progress, {tr("Downloading %1 %2... %3 of %4").arg(QStringLiteral(EL_PRODUCT_NAME), version, large, large)});
    progress->show();
    auto stop = std::make_shared<std::atomic_bool>(false);
    connect(progress, &QProgressDialog::canceled, this, [stop] { *stop = true; });
    const QLocale loc;
    downloadUpdate(
        release.zip.url, zip, stop, progress,
        [progress, loc, release](DownloadProgress p) {
            const qint64 total = p.total > 0 ? p.total : release.zip.size;
            if (total > 0) {
                progress->setMaximum(1000);
                progress->setValue(int(qMin<qint64>(1000, p.received * 1000 / total)));
                progress->setLabelText(tr("Downloading %1 %2... %3 of %4")
                                           .arg(QStringLiteral(EL_PRODUCT_NAME), shownVersion(release.tag),
                                                loc.formattedDataSize(p.received), loc.formattedDataSize(total)));
            }
        },
        [this, progress, stop, release, zip, work, image, programDir, version, large, cantInstall](const QString& error) {
            progress->deleteLater();
            if (*stop) { // Cancel: nothing changed, nothing to say
                DiagnosticLog::write("update", "Install Update: download stopped");
                QDir(work).removeRecursively();
                return;
            }
            if (!error.isEmpty()) {
                QDir(work).removeRecursively();
                cantInstall(tr("the download failed (%1)").arg(error));
                return;
            }
            const QString bad = UpdateInstall::verify(zip, release.zip.size, release.zip.sha256);
            if (!bad.isEmpty()) {
                QDir(work).removeRecursively();
                cantInstall(bad);
                return;
            }
            const QString replaced = tr("EmuLoader ReLoaded %1 (build %2): the version that was replaced by %3 on %4.")
                                         .arg(QStringLiteral(EL_VERSION_LABEL), QStringLiteral(EL_BUILD_REV), version,
                                              QLocale().toString(QDate::currentDate(), QLocale::LongFormat));
            if (!image.isEmpty()) { // the AppImage: one file for the other
                QString why;
                const bool ok = UpdateInstall::installAppImage(zip, image, UpdateInstall::previousFolder(fe_.dataDir()), replaced + "\n", &why);
                QDir(work).removeRecursively();
                if (ok) restartAfterUpdate(version, programDir);
                else cantInstall(why);
                return;
            }
            // unpacked and put in place on another thread (half a minute on some computers: the
            // window keeps showing how far it is)
            auto* busy = new QProgressDialog(tr("Installing %1 %2...").arg(QStringLiteral(EL_PRODUCT_NAME), version), QString(), 0, 0, this);
            busy->setObjectName("UpdateInstalling");
            busy->setWindowTitle(tr("Install Update"));
            busy->setWindowModality(Qt::WindowModal);
            busy->setMinimumDuration(0);
            busy->setAutoClose(false);
            busy->setAutoReset(false);
            busy->setWindowFlag(Qt::WindowCloseButtonHint, false);
            steadyProgress(busy, {tr("Installing %1 %2... unpacking file %3 of %4").arg(QStringLiteral(EL_PRODUCT_NAME), version, "8888", "8888"),
                                  tr("Downloading %1 %2... %3 of %4").arg(QStringLiteral(EL_PRODUCT_NAME), version, large, large)}); // (as wide as the download's)
            busy->show();
            const QString unpacked = QDir(work).filePath("files");
            const QString about = replaced +
                "\n\n" + tr("To go back to it, close EmuLoader ReLoaded and copy these files over the ones in the program folder.") + "\n";
            QPointer<QProgressDialog> shown(busy);
            QPointer<MainWindow> self(this);
            QThreadPool::globalInstance()->start([=] {
                QString why;
                auto tell = [shown, version](int done, int total) {
                    QMetaObject::invokeMethod(shown, [shown, version, done, total] {
                        if (!shown) return;
                        shown->setMaximum(total);
                        shown->setValue(done);
                        shown->setLabelText(tr("Installing %1 %2... unpacking file %3 of %4")
                                                .arg(QStringLiteral(EL_PRODUCT_NAME), version).arg(done).arg(total));
                    }, Qt::QueuedConnection);
                };
                const bool ok = UpdateInstall::unpack(zip, unpacked, &why, tell) &&
                                UpdateInstall::install(unpacked, programDir, UpdateInstall::previousFolder(programDir), about, &why);
                QMetaObject::invokeMethod(qApp, [self, shown, ok, why, work, version, cantInstall, programDir] {
                    if (shown) shown->deleteLater();
                    if (!self) return;
                    if (!ok) {
                        QDir(work).removeRecursively();
                        cantInstall(why);
                        return;
                    }
                    self->restartAfterUpdate(version, programDir);
                }, Qt::QueuedConnection);
            });
        });
}

void MainWindow::restartAfterUpdate(const QString& version, const QString& programDir) {
    DiagnosticLog::write("update", "Install Update: " + version + " installed; restarting");
    // the new version starts once this one has closed (it waits for it: --after-update)
    QStringList args = QCoreApplication::arguments().mid(1);
    args.removeAll("--after-update");
    args << "--after-update";
    // the program the update put in place (not this copy, if it's been renamed: that's still the old one)
    QString program = appImageFile().isEmpty() ? UpdateInstall::programFile(programDir) : appImageFile();
    if (!QFileInfo::exists(program)) program = QDir(programDir).filePath(QFileInfo(QCoreApplication::applicationFilePath()).fileName());
    connect(qApp, &QCoreApplication::aboutToQuit, qApp, [program, args, programDir] {
        QProcess::startDetached(program, args, programDir);
    });
    close();
    QTimer::singleShot(0, qApp, [] { QApplication::quit(); });
}

} // namespace eld
