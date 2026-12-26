// OldRuntime - the files that versions up to 1.3.3 had beside the program on Windows and this one
// doesn't need: Qt's DLLs with their platforms, styles and imageformats folders and the compiler's
// (all in the program now), and langcheck.exe (now EmuLoader-ReLoaded.exe --langcheck). An update
// never deletes files, and it's the version being replaced that installs it, so the new version moves
// them itself, at its first start: to previous-version, where the update has put the rest of the version
// it replaced (going back to that one needs them).
//
// Only a DLL that is one of those shipped is moved, by its contents: another program's Qt in a folder
// it shares with EmuLoader ReLoaded stays, and so does one the user built.
#pragma once

#include <QByteArray>
#include <QString>

namespace eld {

// Returns how many were moved (0 from the second start on). One that can't be moved is left for the
// next start.
int moveOldRuntime(const QString& programDir);

// A Windows program file's SHA-256 without its date and checksum, which each packaging wrote anew
// in the same DLL. "" when it isn't one.
QByteArray programFileSha256(QByteArray bytes);

} // namespace eld
