#include "FileOps.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <sys/stat.h>
#endif

namespace eld {

#ifdef Q_OS_WIN
namespace {
// The volume and the file's number on it: the same for every way of writing its path
bool fileId(const QString& path, DWORD& volume, quint64& index) {
    const std::wstring p = QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath()).toStdWString();
    HANDLE h = CreateFileW(p.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                           FILE_FLAG_BACKUP_SEMANTICS, nullptr); // (the flag: folders too)
    if (h == INVALID_HANDLE_VALUE) return false;
    BY_HANDLE_FILE_INFORMATION info;
    const bool ok = GetFileInformationByHandle(h, &info);
    CloseHandle(h);
    if (!ok) return false;
    volume = info.dwVolumeSerialNumber;
    index = (quint64(info.nFileIndexHigh) << 32) | info.nFileIndexLow;
    return true;
}
} // namespace
#endif

bool sameFile(const QString& a, const QString& b) {
    if (a.isEmpty() || b.isEmpty()) return false;
    const QFileInfo fa(a), fb(b);
    if (!fa.exists() || !fb.exists()) return false;
#ifdef Q_OS_WIN
    DWORD va = 0, vb = 0;
    quint64 ia = 0, ib = 0;
    // (a file number of 0: a drive or a network share that doesn't number its files. Two files
    // there must not be taken for one, so the paths decide)
    if (fileId(a, va, ia) && fileId(b, vb, ib) && ia != 0 && ib != 0) return va == vb && ia == ib;
    // (couldn't be asked: by the paths, as Windows compares them)
    return fa.canonicalFilePath().compare(fb.canonicalFilePath(), Qt::CaseInsensitive) == 0;
#else
    struct stat sa, sb;
    if (::stat(QFile::encodeName(fa.absoluteFilePath()).constData(), &sa) == 0 &&
        ::stat(QFile::encodeName(fb.absoluteFilePath()).constData(), &sb) == 0)
        return sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
    return fa.canonicalFilePath() == fb.canonicalFilePath();
#endif
}

// A name next to the file that nothing has yet: <file><ending>, <file><ending>2 ...
static QString spareName(const QString& file, const QString& ending) {
    QString name = file + ending;
    for (int i = 2; QFileInfo::exists(name) && i < 1000; ++i) name = file + ending + QString::number(i);
    return name;
}

bool placeFile(const QString& from, const QString& to, bool move) {
    if (!QFileInfo::exists(from) || sameFile(from, to)) return false;
    const bool had = QFileInfo::exists(to);
    const QString aside = had ? spareName(to, QStringLiteral(".old")) : QString();
    if (move) { // on the same drive: no copy
        if (!had) {
            if (QFile::rename(from, to)) return true;
        } else {
            if (!QFile::rename(to, aside)) return false; // (in use)
            if (QFile::rename(from, to)) {
                QFile::remove(aside);
                return true;
            }
            if (!QFile::rename(aside, to)) return false; // (can't happen; the old file is at <to>.old then)
        }
    }
    // The copy is made under another name: the file at to is replaced by a whole file or not at all
    const QString part = spareName(to, QStringLiteral(".part"));
    if (!QFile::copy(from, part)) {
        QFile::remove(part);
        return false;
    }
    if (had && !QFile::rename(to, aside)) {
        QFile::remove(part);
        return false;
    }
    if (!QFile::rename(part, to)) {
        if (had) QFile::rename(aside, to);
        QFile::remove(part);
        return false;
    }
    if (move && !QFile::remove(from)) { // (read-only, in use): not moved, so as it was
        QFile::remove(to);
        if (had) QFile::rename(aside, to);
        return false;
    }
    if (had) QFile::remove(aside);
    return true;
}

bool renameFile(const QString& from, const QString& to) {
    if (from == to) return QFileInfo::exists(from);
    if (!QFileInfo::exists(to)) return QFile::rename(from, to);
    if (!sameFile(from, to)) return false; // another file has that name
    // only the capitals change
    const QString tmp = spareName(from, QStringLiteral(".tmp"));
    if (!QFile::rename(from, tmp)) return false;
    if (QFile::rename(tmp, to)) return true;
    QFile::rename(tmp, from);
    return false;
}

QString cleanFileName(const QString& typed) {
    QString n;
    n.reserve(typed.size());
    for (QChar ch : typed) {
        if (ch.unicode() < 0x20 || QStringLiteral("\\/:*?\"<>|;").contains(ch)) continue;
        n.append(ch);
    }
    n = n.trimmed();
    while (n.endsWith(QLatin1Char('.')) || n.endsWith(QLatin1Char(' '))) n.chop(1); // (Windows drops them)
    return n;
}

} // namespace eld
