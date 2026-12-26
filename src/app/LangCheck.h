// LangCheck - for translators: EmuLoader-ReLoaded --langcheck <lang.ini> [--grab <folder>]
// lists the texts of a language file that are too long for the places they have. No window shows,
// and no data folder is opened. (Up to 1.3.3 this was a program of its own, langcheck.exe.)
#pragma once

#include <QString>

namespace eld {

// grab: also saves a picture of every window with the translation there ("": no pictures).
// Returns the number of texts that are too long (254 at most), 255 when the file can't be read.
int checkLanguageFile(const QString& file, const QString& grab);

} // namespace eld
