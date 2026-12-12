// Text file helpers. EmuLoader's Delphi 7 heritage means many of its files are
// Windows-1252 ("ANSI"), while newer ones may be UTF-8 (with or without BOM).
// readTextFile detects which; writeTextFile writes back the same encoding.
#pragma once

#include <QString>

namespace eld {

bool readTextFile(const QString& path, QString& out, bool* wasUtf8 = nullptr);
bool writeTextFile(const QString& path, const QString& text, bool utf8 = true, bool bom = false);
// (utf8 false: Windows-1252, unless the text has a character it can't hold; the file is then
// UTF-8 with its mark (BOM), so nothing is lost.)

// A file MAME reads (mame.ini, ui.ini, plugin.ini, a game's settings): MAME takes a file with the
// UTF-8 mark as UTF-8, and one without as text in Windows' own code page, whatever that is on the
// computer. So: plain ASCII as it is, anything else as UTF-8 with the mark.
bool writeMameTextFile(const QString& path, const QString& text);

// Delphi paths use backslashes and may be relative to a base folder.
QString resolvePath(const QString& base, const QString& p);
QString toNative(const QString& p);

// The program's folder (EmuLoader-ReLoaded.exe, lang\, data_template\, the guide): the
// executable's folder, or the one above it for a program in a subfolder.
QString programFolder();

} // namespace eld
