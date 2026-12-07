// Plurals - texts with a count in the forms a language needs.
//
// English has two forms ("1 game", "2 games"); Russian three (1, 21: игра; 2-4, 22-24: игры;
// 5-20, 25: игр); Japanese one; Arabic six. In a language file, a counted text's translation
// gives its forms in the order pluralHint lists them, separated by | ("%1 игра|%1 игры|%1 игр");
// a translation with one form is used for every count.
//
// In the program, a counted text is written trp("%1 games", "%1 game", n) in a class with tr():
// the first text is the language file's key (and English for any count but 1), the second is
// English for 1. The %1 is still there for .arg(). lupdate reads trp as tr (source, comment, n),
// so the template marks the text as counted.
#pragma once

#include <QString>

namespace eld {

// The language's forms: which of them a count takes (0 for the first), and how many it has.
// lang: a language code ("ru", "pt_BR"); unknown ones go by English's rule.
int pluralForm(const QString& lang, qlonglong n);
int pluralCount(const QString& lang);
// For translators: the numbers each form is for, "1, 21, 31 ... | 2-4, 22-24 ... | 0, 5-20, 25 ..."
QString pluralHint(const QString& lang);

// trp's English: the translation found (tr's answer), or when there's none (tr gave back the
// first text) the English form for n.
QString pluralText(const QString& translated, const char* one, const char* other, qlonglong n);

} // namespace eld

#define trp(other, one, n) ::eld::pluralText(tr(other, one, int(n)), one, other, qlonglong(n))
