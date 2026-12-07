#pragma once
// A file's size as EmuLoader shows it: "512 Bytes", "1.5 KB", "12.34 MB" (two decimals at most,
// no trailing zeros; KB is 1024 bytes), with the language's decimal point.
#include <QString>

namespace eld {

QString sizeText(qint64 bytes);

} // namespace eld
