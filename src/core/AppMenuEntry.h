// AppMenuEntry - the AppImage's entry in the desktop's applications menu (Linux): a .desktop file and
// the icon in ~/.local/share, the same ones "make install" makes, so there's one entry, for either.
#pragma once

#include <QString>

namespace eld {

namespace AppMenuEntry {

// dataHome: ~/.local/share
QString file(const QString& dataHome);
// The program the entry starts, "" when there's none
QString program(const QString& dataHome);
// The entry starting image, written over one that's there. from: the folder with the AppImage's own
// .desktop file and icon. "" when done, else the file that couldn't be written.
QString add(const QString& dataHome, const QString& image, const QString& from);
void remove(const QString& dataHome);

} // namespace AppMenuEntry

} // namespace eld
