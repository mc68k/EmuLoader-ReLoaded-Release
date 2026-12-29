// UserCategories - the user's own Category and Version Added of MAME's machines, over catver.ini's
// (the original's first versions had "Custom Game Category", which came before catver.ini too).
//
// Kept in ini_files\my_categories.ini, written as catver.ini is ([Category] and [VerAdded], name=text);
// catver.ini itself is never written. A category ends with "* Mature *" for an adult game, as in
// catver.ini, which is what the Miscellaneous Filters' Mature looks for. The names of the categories
// stay in English in every language: the filters look for English words, and files are shared.
#pragma once

#include "ElDatabase.h"

#include <QMap>
#include <QString>
#include <QStringList>

namespace eld {

struct CategoryEntry {
    QString category, version; // "" = nothing of its own: catver.ini's
    bool isEmpty() const { return category.isEmpty() && version.isEmpty(); }
    bool operator==(const CategoryEntry& o) const { return category == o.category && version == o.version; }
};
using CategoryMap = QMap<QString, CategoryEntry>; // by set name (lower case)

class UserCategories {
public:
    bool load(const QString& file);  // false: there, but it can't be read (nothing is then saved over it)
    bool save(const QString& file) const; // without entries: the file goes
    CategoryMap entries;

    // One game's; "" for either goes back to catver.ini's. What is the same as catver.ini's isn't kept.
    void set(const QString& name, const CategoryEntry& e, const CategoryEntry& catver);

    // catver.ini's own format, for sharing
    QString toText(const QString& comment = {}) const;

    // Reads a file of categories:
    //   catver.ini and Export's files: [Category] / [VerAdded] with name=text (the original's
    //     GameCategory.ini and CustomCategory.ini too: name=text, in no section or in [mame])
    //   category.ini, genre.ini ...: a section for each category, with the names in it
    //   mature.ini: only names; matureOnly is then set, and their entries are empty
    static CategoryMap parse(const QString& text, bool* matureOnly = nullptr);
    static bool read(const QString& file, CategoryMap& out, bool* matureOnly = nullptr);

    // "Puzzle / Drop * Mature *"
    static bool isMature(const QString& category);
    static QString withMature(const QString& category, bool on);
    // ".284" and "0.284" are the same: written "0.284", as catver.ini does
    static QString versionText(const QString& typed);

    // How an entry compares with catver.ini
    enum Status { OnlyMine, Different, Same };
    static Status compare(const CategoryEntry& mine, const CategoryEntry& catver);
};

// Gives the database's machines their categories: the user's own, else catver.ini's, else (fromParent)
// their parent's. Can be used again after a change: catver.ini's are kept with each game.
void applyCategories(QVector<MameGame>& games, const UserCategories& mine, bool fromParent);

} // namespace eld
