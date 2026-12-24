// RetiredDocs - the documents of the original Emu Loader that versions before 1.3.1 came with and
// this one doesn't (or has rewritten). An update never deletes files, and it's the version being
// replaced that installs it, so the new version moves them itself, at its first start: to
// previous-version, where the update has put the rest of the version it replaced.
//
// Only a file that is exactly as it was shipped is moved (by its SHA-256): one that was changed
// stays. A data folder that is the original Emu Loader's own (EmuLoader.exe is in it) isn't touched.
#pragma once

#include <QString>

namespace eld {

// Moves them out of <program>/data_template/docs and <data>/docs, and gives <data>/docs the
// documents of this version it doesn't have. Returns how many were moved (0 from the second
// start on). One that can't be moved is left for the next start.
int moveRetiredDocs(const QString& programDir, const QString& dataDir);

} // namespace eld
