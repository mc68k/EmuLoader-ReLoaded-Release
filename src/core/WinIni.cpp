#include "WinIni.h"
#include "TextFile.h"

#include <QFile>
#include <QSaveFile>

namespace eld {

bool WinIni::load(const QString& path) {
    path_ = path;
    lines_.clear();
    QString text;
    utf8_ = false;
    unread_ = false;
    if (!readTextFile(path, text, &utf8_)) {
        unread_ = thereButUnread(path);
        return false;
    }
    QString section;
    for (const QString& raw : text.split('\n')) {
        Line line;
        line.raw = raw.endsWith('\r') ? raw.chopped(1) : raw;
        QString t = line.raw.trimmed();
        if (t.startsWith('[') && t.endsWith(']')) section = t.mid(1, t.size() - 2);
        line.section = section; // blank lines and comments belong to the section they are in
        if (t.startsWith('[') && t.endsWith(']')) {
        } else if (!t.isEmpty() && !t.startsWith(';') && !t.startsWith('#')) {
            int eq = t.indexOf('=');
            if (eq > 0) {
                line.isKey = true;
                line.section = section;
                line.key = t.left(eq).trimmed();
                line.value = t.mid(eq + 1); // TMemIniFile keeps value whitespace after '='
            }
        }
        lines_.push_back(line);
    }
    if (!lines_.isEmpty() && lines_.last().raw.isEmpty()) lines_.removeLast();
    return true;
}

bool WinIni::save(const QString& path) const {
    QString out;
    for (const Line& line : lines_) {
        out += line.isKey ? line.key + "=" + line.value : line.raw;
        out += "\r\n";
    }
    const QString& to = path.isEmpty() ? path_ : path;
    if (unread_ && samePathText(to, path_)) return false; // (its settings would be lost: see unread())
    return writeTextFile(to, out, utf8_, utf8_); // (UTF-8: with its mark, for the original EmuLoader)
}

int WinIni::find(const QString& section, const QString& key) const {
    for (int i = 0; i < lines_.size(); ++i)
        if (lines_[i].isKey && lines_[i].key.compare(key, Qt::CaseInsensitive) == 0 &&
            lines_[i].section.compare(section, Qt::CaseInsensitive) == 0)
            return i;
    return -1;
}

QString WinIni::readString(const QString& section, const QString& key, const QString& def) const {
    int i = find(section, key);
    return i < 0 ? def : lines_[i].value;
}

int WinIni::readInteger(const QString& section, const QString& key, int def) const {
    bool ok = false;
    QString s = readString(section, key).trimmed();
    int v = s.startsWith('$') ? s.mid(1).toInt(&ok, 16) : s.toInt(&ok);
    return ok ? v : def;
}

bool WinIni::readBool(const QString& section, const QString& key, bool def) const {
    return readInteger(section, key, def ? 1 : 0) != 0;
}

void WinIni::writeString(const QString& section, const QString& key, const QString& text) {
    // a value is one line: a line break in it would be read back as other lines (a key, a section)
    QString value = text;
    value.replace(QLatin1String("\r\n"), QLatin1String(" ")).replace('\r', ' ').replace('\n', ' ');
    int i = find(section, key);
    if (i >= 0) { lines_[i].value = value; return; }
    // Append at the end of the section (or create it).
    int last = -1;
    for (int k = 0; k < lines_.size(); ++k)
        if (lines_[k].section.compare(section, Qt::CaseInsensitive) == 0) last = k;
    Line line;
    line.isKey = true; line.section = section; line.key = key; line.value = value;
    if (last < 0) {
        // As TMemIniFile writes it: "[section]", the keys, then an empty line.
        if (!lines_.isEmpty() && (lines_.last().isKey || !lines_.last().raw.trimmed().isEmpty())) {
            Line blank; blank.section = lines_.last().section; lines_.push_back(blank);
        }
        Line hdr; hdr.raw = "[" + section + "]"; hdr.section = section;
        lines_.push_back(hdr);
        lines_.push_back(line);
        Line blank; blank.section = section;
        lines_.push_back(blank);
    } else {
        // insert after the last key/header of the section, before trailing blank lines
        int pos = last;
        while (pos > 0 && !lines_[pos].isKey && lines_[pos].raw.trimmed().isEmpty()) --pos;
        lines_.insert(pos + 1, line);
    }
}

bool WinIni::sectionExists(const QString& section) const {
    for (const Line& line : lines_)
        if (!line.isKey && line.raw.trimmed().startsWith('[') && line.section.compare(section, Qt::CaseInsensitive) == 0) return true;
    return false;
}

QStringList WinIni::sections() const {
    QStringList s;
    for (const Line& line : lines_)
        if (!line.isKey && line.raw.trimmed().startsWith('[')) s << line.section;
    return s;
}

QStringList WinIni::keys(const QString& section) const {
    QStringList k;
    for (const Line& line : lines_)
        if (line.isKey && line.section.compare(section, Qt::CaseInsensitive) == 0) k << line.key;
    return k;
}

void WinIni::eraseSection(const QString& section) {
    lines_.erase(std::remove_if(lines_.begin(), lines_.end(),
                                [&](const Line& line) { return line.section.compare(section, Qt::CaseInsensitive) == 0; }),
                 lines_.end());
}

void WinIni::deleteKey(const QString& section, const QString& key) {
    int i = find(section, key);
    if (i >= 0) lines_.removeAt(i);
}

} // namespace eld
