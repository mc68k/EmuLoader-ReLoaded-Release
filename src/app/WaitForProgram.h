#pragma once
// Runs a program (MAME, mostly) and waits for its answer without freezing EmuLoader's windows:
// they keep drawing, and after a moment a small window says what it's waiting for, with Cancel.
// Clicks and keys meanwhile wait until it's done, as they would for the frozen window, so
// nothing else starts in between.
#include <QByteArray>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <functional>

class QWidget;

namespace eld {

struct ProgramAnswer {
    bool started = false;   // the program could be started
    bool finished = false;  // and ended by itself, in time
    bool canceled = false;  // Cancel was clicked
    int exitCode = -1;
    QByteArray output;      // its standard output (with its error output when merged)
    QString error;          // why it couldn't be started
};

struct ProgramCall {
    QString program;
    QStringList arguments;
    QString workingDirectory;
    int timeoutMs = 30000;
    QProcess::ProcessChannelMode channels = QProcess::SeparateChannels;
    std::function<void(QProcess*)> prepare; // (the MAME console window hidden, ...)
};

// parent: the window the waiting window goes over; label: what it's waiting for
ProgramAnswer waitForProgram(QWidget* parent, const QString& label, const ProgramCall& call);

} // namespace eld
