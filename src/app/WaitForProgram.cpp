#include "WaitForProgram.h"

#include <QApplication>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QPointer>
#include <QProgressDialog>
#include <QTimer>

namespace eld {

namespace {
const int kShowAfterMs = 500; // a quick answer shows no window at all
}

ProgramAnswer waitForProgram(QWidget* parent, const QString& label, const ProgramCall& call) {
    ProgramAnswer a;
    QProcess p;
    if (!call.workingDirectory.isEmpty()) p.setWorkingDirectory(call.workingDirectory);
    p.setProcessChannelMode(call.channels);
    if (call.prepare) call.prepare(&p);

    // (while it waits: qApp's elWaitingForProgram, for a test that drives the windows on a timer
    // to wait its turn)
    struct Waiting {
        Waiting() { qApp->setProperty("elWaitingForProgram", qApp->property("elWaitingForProgram").toInt() + 1); }
        ~Waiting() { qApp->setProperty("elWaitingForProgram", qApp->property("elWaitingForProgram").toInt() - 1); }
    } waiting;
    QEventLoop loop;
    bool done = false;
    QObject::connect(&p, &QProcess::finished, &loop, [&] { done = true; loop.quit(); });
    QObject::connect(&p, &QProcess::errorOccurred, &loop, [&](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) { done = true; loop.quit(); }
    });
    QTimer timeout;
    timeout.setSingleShot(true);
    QObject::connect(&timeout, &QTimer::timeout, &loop, [&] { done = true; loop.quit(); });

    p.start(call.program, call.arguments);
    timeout.start(call.timeoutMs);

    // First the moment before the window: no clicks or keys (they wait), the windows still drawn
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QTimer showSoon;
    showSoon.setSingleShot(true);
    QObject::connect(&showSoon, &QTimer::timeout, &loop, [&] { loop.quit(); });
    showSoon.start(kShowAfterMs);
    loop.exec(QEventLoop::ExcludeUserInputEvents);
    QApplication::restoreOverrideCursor();

    // Then, still waiting: the window with Cancel, over the others (they take no clicks)
    if (!done) {
        QWidget* over = parent && parent->isVisible() ? parent : (parent ? parent->window() : nullptr);
        QProgressDialog wait(label, QCoreApplication::translate("eld::WaitForProgram", "Cancel"), 0, 0,
                             over && over->isVisible() ? over : nullptr);
        wait.setObjectName("WaitForProgram");
        wait.setWindowTitle(QStringLiteral(EL_PRODUCT_NAME));
        wait.setWindowModality(Qt::ApplicationModal);
        wait.setMinimumDuration(0);
        wait.setAutoClose(false);
        wait.setAutoReset(false);
        wait.setWindowFlag(Qt::WindowContextHelpButtonHint, false);
        QObject::connect(&wait, &QProgressDialog::canceled, &loop, [&] { a.canceled = true; done = true; loop.quit(); });
        wait.show();
        if (!done) loop.exec();
        wait.hide();
    }

    a.started = p.state() != QProcess::NotRunning || p.error() != QProcess::FailedToStart;
    if (p.error() == QProcess::FailedToStart) {
        a.started = false;
        a.error = p.errorString();
        return a;
    }
    if (p.state() != QProcess::NotRunning) { // canceled, or no answer in time
        p.kill();
        p.waitForFinished(3000);
        a.output = p.readAllStandardOutput();
        return a;
    }
    a.finished = true;
    a.exitCode = p.exitCode();
    a.output = p.readAllStandardOutput();
    return a;
}

} // namespace eld
