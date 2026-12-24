#include "GuideText.h"

#include "Language.h"
#include "SevenZip.h"

#include <QBuffer>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QImage>
#include <QLocale>
#include <QMap>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUrl>
#include <algorithm>

namespace eld::GuideText {

namespace {
constexpr auto kDotAll = QRegularExpression::DotMatchesEverythingOption;
constexpr auto kNoCase = QRegularExpression::CaseInsensitiveOption;
constexpr auto kUnicode = QRegularExpression::UseUnicodePropertiesOption;

QString readAll(const QString& file, bool* ok = nullptr) {
    QFile f(file);
    const bool opened = f.open(QIODevice::ReadOnly);
    if (ok) *ok = opened;
    QByteArray data = opened ? f.readAll() : QByteArray();
    if (data.startsWith("\xEF\xBB\xBF")) data.remove(0, 3);
    QString s = QString::fromUtf8(data);
    s.replace("\r\n", "\n");
    return s;
}

bool writeAll(const QString& file, const QByteArray& data) {
    QSaveFile f(file);
    return f.open(QIODevice::WriteOnly) && f.write(data) == data.size() && f.commit();
}

// \\ a backslash, \n a new line
QString unescape(const QString& s) {
    QString out;
    out.reserve(s.size());
    for (qsizetype i = 0; i < s.size(); ++i) {
        if (s[i] != '\\' || i + 1 >= s.size()) {
            out += s[i];
            continue;
        }
        ++i;
        out += s[i] == 'n' ? QChar('\n') : s[i];
    }
    return out;
}

// {English: translation}
QHash<QString, QString> readTexts(const QString& file) {
    QHash<QString, QString> out;
    QString key;
    bool have = false;
    for (const QString& line : readAll(file).split('\n')) {
        if (line.startsWith('=') && have) {
            out.insert(key, unescape(line.mid(1)).trimmed());
            have = false;
        } else if (!line.isEmpty() && !line.startsWith('#')) {
            key = unescape(line);
            have = true;
        }
    }
    return out;
}

// The page as pieces, in order: (a text to translate, the piece). A text has no block tags in it.
QVector<QPair<bool, QString>> split(const QString& page) {
    static const QRegularExpression tag(
        "<!--.*?-->|</?(?:nav|main|div|h[1-6]|p|ul|ol|li|table|thead|tbody|tr|td|th|figure|figcaption|pre|img|body|br)\\b[^>]*>",
        kDotAll | kNoCase);
    static const QRegularExpression link("<a [^>]*>|</a>|<b>|</b>"), alt("(alt=\")([^\"]*)(\")"), notWords("<[^>]*>|&\\w+;", kUnicode),
        letters("[A-Za-z]{2}");
    QVector<QPair<bool, QString>> out;
    const qsizetype title = page.indexOf("<title>") + 7, titleEnd = page.indexOf("</title>"), body = page.indexOf("<body");
    if (title < 7 || titleEnd < title || body < titleEnd) return {{false, page}};
    out << qMakePair(false, page.left(title)) << qMakePair(true, page.mid(title, titleEnd - title))
        << qMakePair(false, page.mid(titleEnd, body - titleEnd));
    bool nav = false;
    auto text = [&](const QString& p) {
        const QString t = p.trimmed();
        if (t.isEmpty() || (nav && t.startsWith('<')) || !QString(t).replace(notWords, " ").contains(letters)) {
            if (!p.isEmpty()) out << qMakePair(false, p);
            return;
        }
        const qsizetype lead = p.indexOf(t);
        out << qMakePair(false, p.left(lead)) << qMakePair(true, t) << qMakePair(false, p.mid(lead + t.size()));
    };
    auto between = [&](const QString& p) {
        if (!nav) return text(p);
        qsizetype at = 0;
        for (auto it = link.globalMatch(p); it.hasNext();) {
            const auto m = it.next();
            text(p.mid(at, m.capturedStart() - at));
            out << qMakePair(false, m.captured());
            at = m.capturedEnd();
        }
        text(p.mid(at));
    };
    qsizetype at = body;
    for (auto it = tag.globalMatch(page, body); it.hasNext();) {
        const auto m = it.next();
        between(page.mid(at, m.capturedStart() - at));
        at = m.capturedEnd();
        const QString part = m.captured();
        if (part.startsWith("<nav", Qt::CaseInsensitive)) nav = true;
        else if (part.startsWith("</nav", Qt::CaseInsensitive)) nav = false;
        const auto a = part.startsWith("<img", Qt::CaseInsensitive) ? alt.match(part) : QRegularExpressionMatch();
        if (a.hasMatch() && !a.captured(2).isEmpty())
            out << qMakePair(false, part.left(a.capturedStart(2))) << qMakePair(true, a.captured(2))
                << qMakePair(false, part.mid(a.capturedEnd(2)));
        else out << qMakePair(false, part);
    }
    between(page.mid(at));
    return out;
}

// A text as the translation's file has it: on one line (<pre>'s keep theirs)
QString norm(const QString& t) { return t.contains('\n') && t.startsWith("<code>") ? t : t.simplified(); }

QString plain(QString t) { // (HTML's own signs)
    return t.replace("&lt;", "<").replace("&gt;", ">").replace("&quot;", "\"").replace("&#39;", "'").replace("&amp;", "&");
}

// The program's texts in a language: how the windows and menus have them, without their & and (&X)
class ProgramTexts {
public:
    explicit ProgramTexts(const QString& ini) {
        QHash<QString, QMap<QString, QPair<int, int>>> count; // text -> translation -> (times, first)
        int n = 0;
        if (ini.isEmpty()) return;
        LanguageFile::forEachText(ini, [&](const QString& section, int places, const QString& text, const QString& translation) {
            const QString k = clean(text), v = clean(translation);
            bySection_.insert(section + QChar(1) + k, v);
            auto& c = count[k][v];
            if (c.first == 0) c.second = n++;
            c.first += places + (section == "Menus" ? 2 : 0);
        });
        // the one used most, the first of them when several are
        for (auto it = count.cbegin(); it != count.cend(); ++it) {
            QPair<int, int> best(0, 0);
            for (auto t = it->cbegin(); t != it->cend(); ++t)
                if (t->first > best.first || (t->first == best.first && t->second < best.second)) {
                    best = *t;
                    texts_[it.key()] = t.key();
                }
        }
        // the About window, not a game's "About" (its page's heading)
        if (QString about = bySection_.value(QString("Menus") + QChar(1) + "About..."); !about.isEmpty()) {
            while (about.endsWith('.')) about.chop(1);
            texts_["About"] = about;
        }
    }
    // [[Text]] and [[Section|Text]] filled in (a text the program doesn't have stays English)
    QString fill(const QString& t) const {
        static const QRegularExpression name("\\[\\[(.+?)\\]\\](?!\\])");
        QString out;
        qsizetype at = 0;
        for (auto it = name.globalMatch(t); it.hasNext();) {
            const auto m = it.next();
            out += t.mid(at, m.capturedStart() - at);
            at = m.capturedEnd();
            const QString w = plain(m.captured(1));
            const qsizetype bar = w.lastIndexOf('|');
            const QString text = w.mid(bar + 1);
            QString v = bar > 0 ? bySection_.value(w.left(bar) + QChar(1) + text) : texts_.value(text);
            if (v.isEmpty() && text.endsWith("...")) v = texts_.value(text.chopped(3));
            out += v.isEmpty() ? (bar > 0 ? text.toHtmlEscaped() : m.captured(1))
                               : v.section('|', 0, 0).replace('&', "&amp;").replace('<', "&lt;").replace('>', "&gt;");
        }
        return out + t.mid(at);
    }

private:
    static QString clean(QString t) {
        static const QRegularExpression keys("\\(&\\w\\)|&", kUnicode);
        return t.replace(keys, "").trimmed();
    }
    QHash<QString, QString> texts_, bySection_;
};

// The spaces French puts before : ; ? ! and inside its quotation marks don't break (not in code)
QString french(const QString& t) {
    static const QRegularExpression tag("<[^>]*>"), before(" (?=[:;?!%\u00bb]|&raquo;)"), after("(\u00ab|&laquo;) ");
    QString out;
    qsizetype at = 0;
    int code = 0;
    auto text = [&](QString p) {
        if (!code) p.replace(before, QString(QChar(0xA0))).replace(after, QString("\\1") + QChar(0xA0));
        out += p;
    };
    for (auto it = tag.globalMatch(t); it.hasNext();) {
        const auto m = it.next();
        text(t.mid(at, m.capturedStart() - at));
        at = m.capturedEnd();
        const QString p = m.captured();
        if (p.startsWith("<code") || p.startsWith("<kbd")) ++code;
        else if (p.startsWith("</code") || p.startsWith("</kbd")) --code;
        out += p;
    }
    text(t.mid(at));
    return out;
}

QString stamp(const QString& pack) {
    const QFileInfo f(pack);
    return QString("%1 %2").arg(f.size()).arg(f.lastModified().toSecsSinceEpoch());
}
QString stampFile(const QString& folder) { return QDir(folder).filePath("guide-images/pictures.txt"); }
} // namespace

QList<Guide> available(const QStringList& langFolders) {
    QMap<QString, Guide> byCode;
    for (const QString& dir : langFolders)
        for (const QFileInfo& fi : QDir(QDir(dir).filePath("guide")).entryInfoList({"*.txt"}, QDir::Files, QDir::Name)) {
            Guide g;
            g.code = fi.completeBaseName();
            g.file = fi.absoluteFilePath();
            byCode.insert(g.code.toLower(), g);
        }
    QList<Guide> out;
    for (Guide g : std::as_const(byCode)) {
        for (const QString& dir : langFolders)
            if (const QString ini = QDir(dir).filePath(g.code + ".ini"); QFileInfo::exists(ini)) g.ini = ini;
        if (!g.ini.isEmpty()) g.name = LanguageFile::readInfo(g.ini).name;
        if (g.name.isEmpty()) g.name = QLocale(g.code).nativeLanguageName();
        if (g.name.isEmpty()) g.name = g.code;
        out << g;
    }
    std::sort(out.begin(), out.end(), [](const Guide& a, const Guide& b) { return a.name.localeAwareCompare(b.name) < 0; });
    return out;
}

Guide forLanguage(const QList<Guide>& guides, const QString& locale) {
    const QString want = QString(locale).replace('-', '_').toLower();
    if (want.isEmpty()) return {};
    for (const Guide& g : guides)
        if (g.code.toLower() == want) return g;
    for (const Guide& g : guides)
        if (g.code.section('_', 0, 0).toLower() == want.section('_', 0, 0)) return g;
    return {};
}

QString page(const QString& english, const Guide& guide, int* missing) {
    const QHash<QString, QString> texts = readTexts(guide.file);
    const ProgramTexts names(guide.ini);
    const bool fr = guide.code.section('_', 0, 0) == "fr";
    QString out;
    out.reserve(english.size() * 2);
    int left = 0;
    for (const auto& [isText, piece] : split(english)) {
        if (!isText) {
            out += piece;
            continue;
        }
        const QString t = texts.value(norm(piece));
        if (t.isEmpty()) {
            if (!piece.startsWith("Build: ")) ++left; // (the program's own build)
            out += piece;
            continue;
        }
        out += fr ? french(names.fill(t)) : names.fill(t);
    }
    if (missing) *missing = left;
    const qsizetype at = out.indexOf("<html lang=\"en\">");
    if (at >= 0)
        out.replace(at, 16, QString("<html lang=\"%1\"%2>")
                                .arg(QString(guide.code).replace('_', '-'),
                                     QLocale(guide.code).textDirection() == Qt::RightToLeft ? QStringLiteral(" dir=\"rtl\"") : QString()));
    return out;
}

QString write(const QString& english, const Guide& guide, const QString& folder, QString* error) {
    bool ok = false;
    const QString source = readAll(english, &ok);
    if (!ok) {
        if (error) *error = QDir::toNativeSeparators(english) + " can\'t be read";
        return {};
    }
    QString html = page(source, guide);
    // a picture this language doesn't have: the English one, where it is
    static const QRegularExpression picture("(src|href)=\"(guide-images/[^\"]+)\"");
    const QDir here(folder), there(QFileInfo(english).absolutePath());
    QString out;
    qsizetype at = 0;
    for (auto it = picture.globalMatch(html); it.hasNext();) {
        const auto m = it.next();
        out += html.mid(at, m.capturedStart() - at);
        at = m.capturedEnd();
        out += here.exists(m.captured(2)) ? m.captured()
                                         : QString("%1=\"%2\"").arg(m.captured(1), QUrl::fromLocalFile(there.filePath(m.captured(2))).toString(QUrl::FullyEncoded));
    }
    out += html.mid(at);
    const QString file = here.filePath("guide.html");
    if (!QDir().mkpath(folder) || !writeAll(file, out.toUtf8())) {
        if (error) *error = QDir::toNativeSeparators(file) + " can\'t be written";
        return {};
    }
    return file;
}

bool havePictures(const QString& pack, const QString& folder) {
    return !QFileInfo::exists(pack) || readAll(stampFile(folder)) == stamp(pack);
}

bool unpackPictures(const QString& pack, const QString& code, const QString& folder, QString* error,
                    const std::function<bool(int, int)>& progress) {
    if (error) error->clear();
    auto fail = [error](const QString& why) {
        if (error) *error = why;
        return false;
    };
    SevenZip z;
    if (!z.open(pack)) return fail(z.error());
    const QString images = QDir(folder).filePath("guide-images");
    if (!QDir().mkpath(images))
        return fail(QDir::toNativeSeparators(images) + " can\'t be written");
    QFile::remove(stampFile(folder)); // (until they're all there)
    // <picture>/<code>.bmp
    static const QRegularExpression name("^([\\w-]+)/([\\w-]+)\\.bmp$");
    QVector<QPair<int, QString>> files;
    for (int i = 0; i < z.entries().size(); ++i)
        if (const auto m = name.match(z.entries()[i].name); m.hasMatch() && m.captured(2).compare(code, Qt::CaseInsensitive) == 0)
            files << qMakePair(i, m.captured(1));
    bool stopped = false;
    for (int n = 0; n < files.size(); ++n) {
        auto go = [&] {
            if (progress && !progress(n, int(files.size()))) stopped = true;
            return !stopped;
        };
        if (!go()) return false; // (a small block is read without asking)
        const QByteArray bmp = z.read(files[n].first, go);
        if (stopped) return false;
        const QImage image = QImage::fromData(bmp, "BMP");
        if (image.isNull()) return fail(z.error().isEmpty() ? z.entries()[files[n].first].name : z.error());
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        const QString file = QDir(images).filePath(files[n].second + ".png");
        if (!image.convertToFormat(QImage::Format_RGB888).save(&buffer, "PNG", 60) || !writeAll(file, png))
            return fail(QDir::toNativeSeparators(file) + " can\'t be written");
    }
    // (none for this language, such as English (UK): the English ones are shown)
    if (progress) progress(int(files.size()), int(files.size()));
    writeAll(stampFile(folder), stamp(pack).toUtf8());
    return true;
}

} // namespace eld::GuideText
