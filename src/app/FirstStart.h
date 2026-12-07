// FirstStart - the question a clean install asks when there's no EmuLoader in its own folder:
// whether there's one, or an earlier copy of this version, in a different folder.
#pragma once

#include <QString>

namespace eld {

class Frontend;

// A clean install with no EmuLoader to bring data from in this folder: asked once whether
// there's one elsewhere. Its data is copied (Frontend::importFrom); MainWindow then says so
// and makes the games list. Skip starts fresh. Not asked again either way.
void askImportElsewhere(Frontend& fe);

// The MAME chosen in the setup program: EmuLoader-ReLoaded-Setup.ini next to the program
// ([Setup] MAME=<its file>), written by tools/installer.nsi.
QString setupHintFile(const QString& programDir);
// Sets that MAME up (as Settings > Emulators does: its version asked for, mame.ini made when
// missing) when no emulator is set up for it yet, e.g. not brought over from another EmuLoader.
// The file is deleted either way: it's used once. True when MAME was set up from it.
bool useSetupHint(Frontend& fe, const QString& hintFile);

} // namespace eld
