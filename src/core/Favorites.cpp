#include "Favorites.h"
#include "TextFile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

namespace eld {

// TStringList.SaveToFile: ANSI as the original EmuLoader writes and reads it; UTF-8 with its
// mark when a title has a character ANSI can't hold (both programs read that too)
static bool writeLines(const QString& path, const QStringList& lines) {
    QString out;
    for (const QString& line : lines) out += line + "\r\n";
    return writeTextFile(path, out, false);
}

bool Favorites::load(const QString& file, const QString& system) {
    file_ = file;
    system_ = system.toLower();
    lines_.clear();
    names_.clear();
    // TStringList.LoadFromFile: ANSI, or UTF-8 (with a BOM or not). Game names are plain ASCII;
    // a profile's title may have any character.
    QString text;
    unread_ = false;
    if (!readTextFile(file, text)) {
        unread_ = thereButUnread(file);
        return false;
    }
    text.replace("\r\n", "\n");
    lines_ = text.split('\n');
    if (!lines_.isEmpty() && lines_.last().isEmpty()) lines_.removeLast(); // the final line break
    for (const QString& line : lines_) {
        int eq = line.indexOf('=');
        if (eq <= 0 || line.mid(eq + 1).compare(system_, Qt::CaseInsensitive) != 0) continue;
        QString name = line.left(eq);
        if (!name.contains('\\')) names_.insert(name); // software list entries aren't listed here
    }
    return true;
}

bool Favorites::save() const {
    if (unread_) return false; // (in use when it was read: the games in it would be lost)
    return writeLines(file_, lines_);
}

bool Favorites::add(const QString& name) {
    if (names_.contains(name)) return false;
    names_.insert(name);
    lines_ << entry(name);
    return true;
}

bool Favorites::remove(const QString& name) {
    if (!names_.remove(name)) return false;
    for (int i = 0; i < lines_.size(); ++i) {
        int eq = lines_[i].indexOf('=');
        if (eq > 0 && lines_[i].left(eq) == name && lines_[i].mid(eq + 1).compare(system_, Qt::CaseInsensitive) == 0) {
            lines_.removeAt(i);
            break;
        }
    }
    return true;
}

// ------------------------------------------------------------ profiles

namespace FavoriteProfiles {

static QStringList readLines(const QString& path, bool* ok = nullptr) {
    QString text;
    const bool read = readTextFile(path, text);
    if (ok) *ok = read;
    if (!read) return {};
    text.replace("\r\n", "\n");
    QStringList lines = text.split('\n');
    while (!lines.isEmpty() && lines.last().isEmpty()) lines.removeLast();
    return lines;
}

static bool writeLines(const QString& path, const QStringList& lines) {
    return eld::writeLines(path, lines);
}

static int titleLine(const QStringList& lines) {
    for (int i = 0; i < lines.size(); ++i)
        if (lines[i].startsWith("favorite_title=", Qt::CaseInsensitive)) return i;
    return -1;
}

static bool isDefaultFile(const QString& file) { return file.compare("favorites.txt", Qt::CaseInsensitive) == 0; }

Profile read(const QString& folder, const QString& file) {
    Profile p;
    p.file = file;
    QString path = QDir(folder).filePath(file);
    bool ok = false;
    QStringList lines = readLines(path, &ok);
    int t = titleLine(lines);
    if (isDefaultFile(file)) {
        p.title = QStringLiteral("Default");
    } else {
        if (t >= 0) p.title = lines[t].mid(lines[t].indexOf('=') + 1);
        if (p.title.isEmpty()) p.title = QFileInfo(file).completeBaseName();
        if (ok && t < 0) { // "favorites profile have no title so, give it one"
            lines.prepend("favorite_title=" + p.title);
            writeLines(path, lines);
            t = 0;
        }
    }
    if (ok) {
        p.games = int(lines.size()) - (t >= 0 ? 1 : 0);
        p.modified = QFileInfo(path).lastModified();
    }
    return p;
}

QList<Profile> list(const QString& folder) {
    QDir d(folder);
    QStringList files = d.entryList({"*.txt"}, QDir::Files, QDir::Name | QDir::IgnoreCase);
    if (files.isEmpty()) {
        if (writeLines(d.filePath("favorites.txt"), {})) files << "favorites.txt";
    }
    QList<Profile> out;
    for (const QString& f : files) out << read(folder, f);
    return out;
}

QString title(const QString& folder, const QString& file) { return read(folder, file).title; }

QString create(const QString& folder, const QString& copyOf) {
    QDir d(folder);
    d.mkpath(".");
    QString base = copyOf.isEmpty() ? QStringLiteral("favorites") : QFileInfo(copyOf).completeBaseName();
    if (copyOf.isEmpty() && !d.exists("favorites.txt")) {
        if (!writeLines(d.filePath("favorites.txt"), {})) return {};
        return QStringLiteral("favorites.txt");
    }
    for (int i = 1; i <= 1000; ++i) {
        QString name = base + QString::number(i) + ".txt";
        if (d.exists(name)) continue;
        QStringList lines;
        if (!copyOf.isEmpty()) {
            bool read = false;
            lines = readLines(d.filePath(copyOf), &read);
            if (!read) return {}; // (not an empty copy of a profile that couldn't be read)
            int t = titleLine(lines);
            if (t >= 0) lines.removeAt(t);
        }
        lines.prepend("favorite_title=" + base + QString::number(i));
        return writeLines(d.filePath(name), lines) ? name : QString();
    }
    return {};
}

bool setTitle(const QString& folder, const QString& file, const QString& title) {
    if (isDefaultFile(file) || title.trimmed().isEmpty()) return false; // "Default" is fixed
    QString path = QDir(folder).filePath(file);
    bool ok = false;
    QStringList lines = readLines(path, &ok);
    if (!ok) return false;
    int t = titleLine(lines);
    if (t >= 0) lines[t] = "favorite_title=" + title.trimmed();
    else lines.prepend("favorite_title=" + title.trimmed());
    return writeLines(path, lines);
}

bool rename(const QString& folder, const QString& from, const QString& to) {
    if (isDefaultFile(from) || to.isEmpty()) return false;
    QDir d(folder);
    if (from.compare(to, Qt::CaseInsensitive) != 0 && d.exists(to)) return false;
    return d.rename(from, to);
}

bool clear(const QString& folder, const QString& file) {
    QString path = QDir(folder).filePath(file);
    bool ok = false;
    QStringList lines = readLines(path, &ok);
    if (!ok) return false;
    int t = titleLine(lines);
    QStringList kept;
    if (t >= 0 && !isDefaultFile(file)) kept << lines[t];
    return writeLines(path, kept);
}

bool remove(const QString& folder, const QString& file) {
    if (isDefaultFile(file)) return false; // there must always be the default profile
    return QFile::remove(QDir(folder).filePath(file));
}

QStringList entries(const QString& folder, const QString& file) {
    QStringList lines = readLines(QDir(folder).filePath(file));
    int t = titleLine(lines);
    if (t >= 0) lines.removeAt(t);
    lines.removeAll(QString());
    return lines;
}

int removeEntries(const QString& folder, const QString& file, const QStringList& gone) {
    QString path = QDir(folder).filePath(file);
    bool ok = false;
    QStringList lines = readLines(path, &ok);
    if (!ok) return 0;
    QSet<QString> drop(gone.begin(), gone.end());
    int before = int(lines.size());
    QStringList kept;
    for (const QString& line : lines)
        if (!drop.contains(line) || line.startsWith("favorite_title=", Qt::CaseInsensitive)) kept << line;
    int n = before - int(kept.size());
    if (n > 0 && !writeLines(path, kept)) return 0;
    return n;
}

bool addEntries(const QString& folder, const QString& file, const QStringList& add) {
    QString path = QDir(folder).filePath(file);
    bool ok = false;
    QStringList lines = readLines(path, &ok);
    if (!ok) return false;
    QSet<QString> have(lines.begin(), lines.end());
    for (const QString& line : add)
        if (!line.isEmpty() && !have.contains(line)) {
            lines << line;
            have.insert(line);
        }
    return writeLines(path, lines);
}

} // namespace FavoriteProfiles

} // namespace eld
