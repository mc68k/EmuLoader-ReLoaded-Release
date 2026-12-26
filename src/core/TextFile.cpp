#include "TextFile.h"

#include <QCoreApplication>
#include <QDir>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSaveFile>
#include <QStringDecoder>
#include <QThread>
#include <algorithm>

namespace eld {

static QString decodeCp1252(const QByteArray& b) {
    static const char16_t hi[32] = {0x20AC, 0x81, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
                                    0x2039, 0x0152, 0x8D, 0x017D, 0x8F, 0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
                                    0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x9D, 0x017E, 0x0178};
    QString s;
    s.reserve(b.size());
    for (unsigned char c : b) s.append(QChar(c >= 0x80 && c < 0xA0 ? hi[c - 0x80] : char16_t(c)));
    return s;
}

static QByteArray encodeCp1252(const QString& s) {
    QByteArray b;
    b.reserve(s.size());
    for (QChar ch : s) {
        char16_t u = ch.unicode();
        if (u < 0x80 || (u >= 0xA0 && u < 0x100)) { b.append(char(u)); continue; }
        static const char16_t hi[32] = {0x20AC, 0x81, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
                                        0x2039, 0x0152, 0x8D, 0x017D, 0x8F, 0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
                                        0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x9D, 0x017E, 0x0178};
        int k = 0;
        while (k < 32 && hi[k] != u) ++k;
        b.append(k < 32 ? char(0x80 + k) : '?');
    }
    return b;
}

bool readTextFile(const QString& path, QString& out, bool* wasUtf8) {
    if (path.isEmpty()) return false; // e.g. the mame.ini of an emulator that isn't set up
    QFile f(path);
    // a file that's there but in use at this moment (a backup or sync program reading it): a few
    // more tries, half a second in all, before it's given up as unread
    for (int tries = 0; !f.open(QFile::ReadOnly); ++tries) {
        if (tries >= 5 || !QFileInfo(path).isFile()) return false;
        QThread::msleep(100);
    }
    out = decodeText(f.readAll(), wasUtf8);
    return true;
}

QString decodeText(const QByteArray& b, bool* wasUtf8) {
    if (b.startsWith("\xEF\xBB\xBF")) {
        if (wasUtf8) *wasUtf8 = true;
        return QString::fromUtf8(b.mid(3));
    }
    if (b.startsWith("\xFF\xFE")) { // UTF-16 LE (Delphi TEncoding.Unicode)
        if (wasUtf8) *wasUtf8 = true;
        return QString::fromUtf16(reinterpret_cast<const char16_t*>(b.constData() + 2), (b.size() - 2) / 2);
    }
    QStringDecoder dec(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    QString s = dec.decode(b);
    if (dec.hasError()) {
        if (wasUtf8) *wasUtf8 = false;
        return decodeCp1252(b);
    }
    // Plain ASCII counts as ANSI: that's what Delphi's TMemIniFile/TStringList write
    // when no encoding is given, and what the original EmuLoader expects to read.
    if (wasUtf8) *wasUtf8 = std::any_of(b.cbegin(), b.cend(), [](char c) { return (unsigned char)c >= 0x80; });
    return s;
}

QString decodeUtf8OrAnsi(const QByteArray& b) {
    QStringDecoder dec(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    QString s = dec.decode(b);
    return dec.hasError() ? decodeCp1252(b) : s;
}

QString decodeUtf8OrLocal(const QByteArray& b) {
    QStringDecoder dec(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    QString s = dec.decode(b);
    return dec.hasError() ? QString::fromLocal8Bit(b) : s;
}

bool thereButUnread(const QString& path) { return !path.isEmpty() && QFileInfo::exists(path); }

bool samePathText(const QString& a, const QString& b) {
    return QDir::cleanPath(toNative(a)).compare(QDir::cleanPath(toNative(b)), Qt::CaseInsensitive) == 0;
}

// Whether Windows-1252 has every character of the text
static bool fitsCp1252(const QString& s) {
    static const char16_t hi[27] = {0x20AC, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x017D, 0x2018,
                                    0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x017E, 0x0178};
    for (QChar ch : s) {
        const char16_t u = ch.unicode();
        if (u < 0x80 || (u >= 0xA0 && u < 0x100) || u == 0x81 || u == 0x8D || u == 0x8F || u == 0x90 || u == 0x9D) continue;
        if (std::find(std::begin(hi), std::end(hi), u) == std::end(hi)) return false;
    }
    return true;
}

bool writeTextFile(const QString& path, const QString& text, bool utf8, bool bom) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QFile::WriteOnly)) return false;
    f.write(encodeText(text, utf8, bom));
    return f.commit();
}

QByteArray encodeText(const QString& text, bool utf8, bool bom) {
    // An ANSI file can't hold every character (a folder named in Japanese, a Hungarian "\u0151"):
    // rather than a "?" in its place, the file is written as UTF-8 with its mark, which this
    // program, the original EmuLoader and MAME all read as UTF-8.
    if (!utf8 && !fitsCp1252(text)) utf8 = bom = true;
    if (!utf8) return encodeCp1252(text);
    return (bom ? QByteArray("\xEF\xBB\xBF") : QByteArray()) + text.toUtf8();
}

bool writeMameTextFile(const QString& path, const QString& text) {
    const bool ascii = std::all_of(text.cbegin(), text.cend(), [](QChar c) { return c.unicode() < 0x80; });
    return writeTextFile(path, text, true, !ascii);
}

QString toNative(const QString& p) { return QDir::fromNativeSeparators(QString(p).replace('\\', '/')); }

#ifndef Q_OS_WIN
// "~" at the start, $NAME and ${NAME} (MAME's osd_subst_env)
static QString expandVariables(const QString& p) {
    QString s = p;
    if (s == "~" || s.startsWith("~/")) s.replace(0, 1, QDir::homePath());
    if (!s.contains('$')) return s;
    static const QRegularExpression re("\\$(?:\\{([A-Za-z_][A-Za-z0-9_]*)\\}|([A-Za-z_][A-Za-z0-9_]*))");
    QString out;
    qsizetype done = 0;
    for (auto it = re.globalMatch(s); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        const QByteArray name = (m.capturedLength(1) > 0 ? m.captured(1) : m.captured(2)).toLatin1();
        if (!qEnvironmentVariableIsSet(name.constData())) continue;
        out += s.mid(done, m.capturedStart() - done) + qEnvironmentVariable(name.constData());
        done = m.capturedEnd();
    }
    return out + s.mid(done);
}
#endif

void setUserFolderVariables() {
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
    const QString home = QDir::homePath();
    const std::pair<const char*, const char*> folders[] = {{"XDG_CONFIG_HOME", "/.config"},
                                                           {"XDG_DATA_HOME", "/.local/share"},
                                                           {"XDG_STATE_HOME", "/.local/state"},
                                                           {"XDG_CACHE_HOME", "/.cache"}};
    for (const auto& [name, folder] : folders)
        if (qEnvironmentVariableIsEmpty(name)) qputenv(name, QFile::encodeName(home + QLatin1String(folder)));
#endif
}

QString resolvePath(const QString& base, const QString& p) {
    if (p.isEmpty()) return {};
    QString n = toNative(p);
#ifndef Q_OS_WIN
    n = expandVariables(n);
#endif
    if (QDir::isAbsolutePath(n) || (n.size() > 1 && n[1] == ':')) return QDir::cleanPath(n);
    return QDir::cleanPath(QDir(base).filePath(n));
}

bool inAppBundle(const QString& exeFolder) { return exeFolder.endsWith(".app/Contents/MacOS"); }

QString appImageFile() {
    static const QString file = [] {
        const QString image = qEnvironmentVariable("APPIMAGE"), mounted = qEnvironmentVariable("APPDIR");
        const QString exe = QCoreApplication::applicationDirPath();
        // (not when another program that is an AppImage started this one)
        if (image.isEmpty() || mounted.isEmpty() ||
            !(exe + '/').startsWith(QDir::cleanPath(QFileInfo(mounted).canonicalFilePath()) + '/'))
            return QString();
        for (const char* name : {"APPIMAGE", "APPDIR", "ARGV0", "OWD"}) qunsetenv(name);
        return image;
    }();
    return file;
}

QString userDataFolder() {
    // (where make install puts the program and its settings, so they're found by either)
    if (!appImageFile().isEmpty()) return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/EmuLoader-ReLoaded";
#ifdef Q_OS_MACOS
    return QDir::homePath() + "/Library/Application Support/EmuLoader";
#else
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
#endif
}

QString programFolder() {
    const QDir exe(QCoreApplication::applicationDirPath());
    if (inAppBundle(exe.absolutePath())) return QDir::cleanPath(exe.filePath("../Resources"));
    if (!exe.exists("data_template") && !exe.exists("lang") && QDir(exe.filePath("..")).exists("data_template"))
        return QDir::cleanPath(exe.filePath(".."));
    return exe.absolutePath();
}

} // namespace eld
