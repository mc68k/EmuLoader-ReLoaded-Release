#include "AppMenuEntry.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

namespace eld {

namespace AppMenuEntry {

namespace {
const QString kId = QStringLiteral("io.github.mc68k.EmuLoader-ReLoaded");

QString icon(const QString& dataHome) { return QDir(dataHome).filePath("icons/hicolor/256x256/apps/" + kId + ".png"); }

// A path as Exec= takes it (Desktop Entry Specification: quoted, " ` $ \ escaped, % doubled; and \ again,
// as in every value)
QString quoted(const QString& path) {
    QString s;
    for (const QChar c : path) {
        if (c == '\\') s += "\\\\\\\\";
        else if (c == '"' || c == '`' || c == '$') s += QStringLiteral("\\\\") + c;
        else if (c == '%') s += "%%";
        else s += c;
    }
    return '"' + s + '"';
}

QString unquoted(QString s) {
    s = s.trimmed();
    s.replace("\\\\", "\\");
    if (!s.startsWith('"')) return s.section(' ', 0, 0).replace("%%", "%");
    QString out;
    for (int i = 1; i < s.size() && s[i] != '"'; ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) ++i;
        else if (s[i] == '%' && i + 1 < s.size() && s[i + 1] == '%') ++i;
        out += s[i];
    }
    return out;
}
} // namespace

QString file(const QString& dataHome) { return QDir(dataHome).filePath("applications/" + kId + ".desktop"); }

QString program(const QString& dataHome) {
    QFile f(file(dataHome));
    if (!f.open(QIODevice::ReadOnly)) return {};
    for (const QString& line : QString::fromUtf8(f.readAll()).split('\n'))
        if (line.startsWith("Exec=")) return unquoted(line.mid(5));
    return {};
}

QString add(const QString& dataHome, const QString& image, const QString& from) {
    const QString entry = file(dataHome), picture = icon(dataHome);
    QFile own(QDir(from).filePath(kId + ".desktop"));
    if (!own.open(QIODevice::ReadOnly)) return own.fileName();
    QStringList lines = QString::fromUtf8(own.readAll()).split('\n');
    for (QString& line : lines)
        if (line.startsWith("Exec=")) line = "Exec=" + quoted(image);
    QDir().mkpath(QFileInfo(picture).absolutePath());
    QFile::remove(picture);
    if (!QFile::copy(QDir(from).filePath(kId + ".png"), picture)) return picture;
    QFile::setPermissions(picture, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup | QFileDevice::ReadOther);
    QDir().mkpath(QFileInfo(entry).absolutePath());
    QSaveFile out(entry);
    if (!out.open(QIODevice::WriteOnly) || out.write(lines.join('\n').toUtf8()) < 0 || !out.commit()) return entry;
    return {};
}

void remove(const QString& dataHome) {
    QFile::remove(file(dataHome));
    QFile::remove(icon(dataHome));
}

} // namespace AppMenuEntry

} // namespace eld
