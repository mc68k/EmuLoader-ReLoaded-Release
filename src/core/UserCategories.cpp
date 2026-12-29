#include "UserCategories.h"

#include "TextFile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>

namespace eld {

namespace {
const QString kMature = QStringLiteral("* Mature *");
}

bool UserCategories::isMature(const QString& category) { return category.contains(kMature, Qt::CaseInsensitive); }

QString UserCategories::withMature(const QString& category, bool on) {
    QString c = category;
    c.remove(kMature, Qt::CaseInsensitive);
    c = c.simplified();
    if (!on) return c;
    return c.isEmpty() ? kMature : c + ' ' + kMature;
}

QString UserCategories::versionText(const QString& typed) {
    const QString v = typed.simplified();
    return v.startsWith('.') ? '0' + v : v;
}

UserCategories::Status UserCategories::compare(const CategoryEntry& mine, const CategoryEntry& catver) {
    bool same = false, only = false;
    for (const auto& [m, c] : {std::make_pair(mine.category, catver.category),
                               std::make_pair(versionText(mine.version), versionText(catver.version))}) {
        if (m.isEmpty()) continue;
        if (c.isEmpty()) only = true;
        else if (m.compare(c, Qt::CaseInsensitive) == 0) same = true;
        else return Different;
    }
    return same && !only ? Same : OnlyMine;
}

void UserCategories::set(const QString& name, const CategoryEntry& e, const CategoryEntry& catver) {
    CategoryEntry n{e.category.simplified(), versionText(e.version)};
    if (n.category == catver.category) n.category.clear();
    if (n.version == versionText(catver.version)) n.version.clear();
    if (n.isEmpty()) entries.remove(name.toLower());
    else entries.insert(name.toLower(), n);
}

CategoryMap UserCategories::parse(const QString& text, bool* matureOnly) {
    CategoryMap out, names;
    QString section;
    enum { Settings, Categories, Versions, Names, Listed } kind = Categories;
    bool comment = false; // ";; MATURE.ini 0.282 ..."
    static const QRegularExpression matureIni("^;+\\s*mature\\.ini\\b", QRegularExpression::CaseInsensitiveOption);
    for (QStringView raw : QStringView(text).split('\n')) {
        const QString line = raw.trimmed().toString();
        if (line.isEmpty()) continue;
        if (line.startsWith(';') || line.startsWith('#')) {
            if (matureIni.match(line).hasMatch()) comment = true;
            continue;
        }
        if (line.startsWith('[') && line.endsWith(']')) {
            section = line.mid(1, line.size() - 2).trimmed();
            const QString s = section.toLower();
            kind = s == "folder_settings" ? Settings : s == "root_folder" ? Names
                 : s == "veradded" ? Versions : s == "category" || s == "mame" || s == "hbmame" ? Categories : Listed;
            continue;
        }
        const int eq = line.indexOf('=');
        if (kind == Settings) continue;
        if (kind == Categories || kind == Versions) {
            if (eq <= 0) continue;
            const QString name = line.left(eq).trimmed().toLower(), value = line.mid(eq + 1).simplified();
            if (name.isEmpty() || name.contains(' ') || value.isEmpty()) continue;
            if (kind == Categories) out[name].category = value;
            else out[name].version = versionText(value);
        } else if (eq < 0 && !line.contains(' ')) {
            if (kind == Names) names.insert(line.toLower(), {});
            else if (CategoryEntry& e = out[line.toLower()]; e.category.isEmpty()) e.category = section.simplified();
        }
    }
    // only names, in a file that says it is mature.ini
    const bool mature = comment && out.isEmpty() && !names.isEmpty();
    if (matureOnly) *matureOnly = mature;
    return mature ? names : out;
}

bool UserCategories::read(const QString& file, CategoryMap& out, bool* matureOnly) {
    QString text;
    if (!readTextFile(file, text)) return false;
    out = parse(text, matureOnly);
    return true;
}

bool UserCategories::load(const QString& file) {
    entries.clear();
    if (read(file, entries)) return true;
    return !thereButUnread(file);
}

QString UserCategories::toText(const QString& comment) const {
    QString cat, ver;
    for (auto it = entries.begin(); it != entries.end(); ++it) {
        if (!it->category.isEmpty()) cat += it.key() + '=' + it->category + "\r\n";
        if (!it->version.isEmpty()) ver += it.key() + '=' + it->version + "\r\n";
    }
    return (comment.isEmpty() ? QString() : ";; " + comment + " ;;\r\n\r\n") + "[Category]\r\n" + cat + "\r\n[VerAdded]\r\n" + ver;
}

bool UserCategories::save(const QString& file) const {
    if (entries.isEmpty()) return !QFile::exists(file) || QFile::remove(file);
    QDir().mkpath(QFileInfo(file).absolutePath());
    return writeTextFile(file, toText("EmuLoader ReLoaded: my categories, used before catver.ini's"));
}

void applyCategories(QVector<MameGame>& games, const UserCategories& mine, bool fromParent) {
    QHash<QString, int> at;
    if (fromParent) at.reserve(games.size());
    for (int i = 0; i < games.size(); ++i) {
        MameGame& g = games[i];
        if (g.isSoftware()) continue; // (its category is its software list)
        const CategoryEntry own = mine.entries.value(g.name.toLower());
        g.category = own.category.isEmpty() ? g.catverCategory : own.category;
        g.versionAdded = own.version.isEmpty() ? g.catverVersion : own.version;
        g.categoryFrom = !own.category.isEmpty() ? CategoryFrom::User : g.category.isEmpty() ? CategoryFrom::None : CategoryFrom::Catver;
        if (fromParent && g.cloneOf.isEmpty() && !g.category.isEmpty()) at.insert(g.name, i);
    }
    if (!fromParent) return;
    for (MameGame& g : games) {
        if (g.isSoftware() || g.cloneOf.isEmpty() || !g.category.isEmpty()) continue;
        const int p = at.value(g.cloneOf, -1);
        if (p < 0) continue;
        g.category = games[p].category;
        g.categoryFrom = CategoryFrom::Parent;
    }
}

} // namespace eld
