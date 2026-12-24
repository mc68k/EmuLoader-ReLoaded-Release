#include "Plurals.h"

#include <QHash>
#include <QStringList>

namespace eld {

namespace {

// The languages' rules (CLDR's, for whole numbers), by language code without the country
enum Rule { One, English, French, Russian, Polish, Czech, Lithuanian, Latvian, Romanian, Slovenian, Arabic, Icelandic };

Rule ruleOf(const QString& lang) {
    QString code = lang.toLower();
    code.replace('-', '_');
    if (code == "pt_br") return French; // (Brazilian Portuguese: 0 and 1 alike, as French)
    code = code.section('_', 0, 0);
    static const QHash<QString, Rule> rules = {
        {"ja", One}, {"zh", One}, {"ko", One}, {"vi", One}, {"th", One}, {"id", One}, {"ms", One}, {"lo", One},
        {"my", One}, {"km", One},
        {"fr", French}, {"hy", French},
        {"ru", Russian}, {"uk", Russian}, {"be", Russian}, {"sr", Russian}, {"hr", Russian}, {"bs", Russian},
        {"pl", Polish},
        {"cs", Czech}, {"sk", Czech},
        {"lt", Lithuanian},
        {"lv", Latvian},
        {"ro", Romanian}, {"mo", Romanian},
        {"sl", Slovenian},
        {"ar", Arabic},
        {"is", Icelandic}, {"mk", Icelandic},
    };
    return rules.value(code, English);
}

bool between(qlonglong v, int from, int to) { return v >= from && v <= to; }

} // namespace

int pluralForm(const QString& lang, qlonglong n) {
    if (n < 0) n = -n;
    const qlonglong d = n % 10, h = n % 100;
    switch (ruleOf(lang)) {
    case One: return 0;
    case English: return n == 1 ? 0 : 1;
    case French: return n <= 1 ? 0 : 1;
    case Russian: return d == 1 && h != 11 ? 0 : between(d, 2, 4) && !between(h, 12, 14) ? 1 : 2;
    case Polish: return n == 1 ? 0 : between(d, 2, 4) && !between(h, 12, 14) ? 1 : 2;
    case Czech: return n == 1 ? 0 : between(n, 2, 4) ? 1 : 2;
    case Lithuanian: return d == 1 && !between(h, 11, 19) ? 0 : d >= 2 && !between(h, 11, 19) ? 1 : 2;
    case Latvian: return d == 1 && h != 11 ? 0 : d == 0 || between(h, 11, 19) ? 1 : 2;
    case Romanian: return n == 1 ? 0 : n == 0 || between(h, 1, 19) ? 1 : 2;
    case Slovenian: return h == 1 ? 0 : h == 2 ? 1 : between(h, 3, 4) ? 2 : 3;
    case Icelandic: return d == 1 && h != 11 ? 0 : 1;
    case Arabic: return n == 0 ? 0 : n == 1 ? 1 : n == 2 ? 2 : between(h, 3, 10) ? 3 : between(h, 11, 99) ? 4 : 5;
    }
    return n == 1 ? 0 : 1;
}

int pluralCount(const QString& lang) {
    switch (ruleOf(lang)) {
    case One: return 1;
    case English:
    case French:
    case Icelandic: return 2;
    case Slovenian: return 4;
    case Arabic: return 6;
    default: return 3;
    }
}

QString pluralHint(const QString& lang) {
    switch (ruleOf(lang)) {
    case One: return QStringLiteral("every number");
    case English: return QStringLiteral("1 | 0, 2, 3 ...");
    case French: return QStringLiteral("0, 1 | 2, 3 ...");
    case Russian: return QStringLiteral("1, 21, 31 ... | 2-4, 22-24 ... | 0, 5-20, 25-30 ...");
    case Polish: return QStringLiteral("1 | 2-4, 22-24 ... | 0, 5-21, 25-31 ...");
    case Czech: return QStringLiteral("1 | 2-4 | 0, 5 ...");
    case Lithuanian: return QStringLiteral("1, 21, 31 ... | 2-9, 22-29 ... | 0, 10-20, 30 ...");
    case Latvian: return QStringLiteral("1, 21, 31 ... | 0, 10-20, 30 ... | 2-9, 22-29 ...");
    case Romanian: return QStringLiteral("1 | 0, 2-19, 101-119 ... | 20-100 ...");
    case Slovenian: return QStringLiteral("1, 101 ... | 2, 102 ... | 3, 4, 103, 104 ... | 0, 5-100 ...");
    case Icelandic: return QStringLiteral("1, 21, 31 ... | 0, 2-20, 22-30 ...");
    case Arabic: return QStringLiteral("0 | 1 | 2 | 3-10, 103-110 ... | 11-99, 111-199 ... | 100-102, 200-202 ...");
    }
    return {};
}

QString pluralText(const QString& translated, const char* one, const char* other, qlonglong n) {
    if (translated != QLatin1String(other)) return translated; // the language file's form
    return QString::fromUtf8(n == 1 ? one : other);
}

} // namespace eld
