// Text file helpers. EmuLoader's Delphi 7 heritage means many of its files are
// Windows-1252 ("ANSI"), while newer ones may be UTF-8 (with or without BOM).
// readTextFile detects which; writeTextFile writes back the same encoding.
#pragma once

#include <QByteArray>
#include <QString>

namespace eld {

bool readTextFile(const QString& path, QString& out, bool* wasUtf8 = nullptr);
// The same rules for a file's bytes read or written by the caller (who wants the error's text):
// decodeText as readTextFile reads them, encodeText as writeTextFile writes them.
QString decodeText(const QByteArray& bytes, bool* wasUtf8 = nullptr);
QByteArray encodeText(const QString& text, bool utf8 = true, bool bom = false);
// Text with no mark to say what it is in: UTF-8 when it is valid UTF-8, else
//   decodeUtf8OrAnsi   Windows-1252 (a line of an old text file: curly quotes and dashes too)
//   decodeUtf8OrLocal  the computer's own code page (what another program wrote; MAME writes UTF-8)
QString decodeUtf8OrAnsi(const QByteArray& bytes);
QString decodeUtf8OrLocal(const QByteArray& bytes);
// After readTextFile said false: whether the file is there all the same (in use by another
// program, or not allowed). What was read as nothing for that reason must not be saved over it.
bool thereButUnread(const QString& path);
// Whether two paths are written the same but for their capitals and separators (no disk access)
bool samePathText(const QString& a, const QString& b);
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
