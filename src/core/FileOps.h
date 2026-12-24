// File operations that can't lose a file: whether two paths are one file, putting a file in
// place of another, renaming, and a typed file name made safe.
#pragma once

#include <QString>

namespace eld {

// Whether the two paths are the same file (or folder) on disk, however each is written: other
// capitals, a mapped drive, a junction or a link. False when either isn't there.
bool sameFile(const QString& a, const QString& b);

// Copies or moves from to to. A file already at to stays until the new one is whole and in its
// place, and is put back when something fails. False changes nothing: both files as they were.
// (False too when from and to are the same file.)
bool placeFile(const QString& from, const QString& to, bool move);

// Renames a file, also when only the capitals of its name change (Windows takes the two names
// for one file: it goes by another name on the way, and back to its own when that fails).
// False when to is another file that exists, or the rename failed: the file keeps its name.
bool renameFile(const QString& from, const QString& to);

// A file name as typed, without what can't be in one or would lead to another folder
// (\ / : * ? " < > | ;), without spaces around it or dots and spaces after it.
// Empty when nothing is left (".." too).
QString cleanFileName(const QString& typed);

} // namespace eld
