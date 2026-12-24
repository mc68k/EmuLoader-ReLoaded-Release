// GuideText - the user guide in the language it's read in.
//
// The guide (EmuLoader-ReLoaded-Guide.html, in English, with its pictures in guide-images) is next
// to the program. Its text in another language is a plain text file, lang\guide\<code>.txt, that
// anyone can correct: two lines for each text, the English and then "=" and the translation. The
// page is put together from the two each time the guide is opened, so a change in the file shows
// at once; a text that isn't in the file stays in English. [[Menu Options]] in a translation is the
// program's own text in that language, from lang\<code>.ini ([[Section|Text]]: from one section).
//
// The pictures in each language are in guide-pictures.7z (<picture>/<code>.bmp: bitmaps, which pack
// far smaller together than .png files do), a block for each picture. A language's pictures are
// unpacked as .png files the first time its guide is opened, and again after an update.
//
// tools/guide_translate.py puts a page together the same way and checks a translation.
#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <functional>

namespace eld {

namespace GuideText {

struct Guide {
    QString code; // the text file's name: "de", "pt_BR"
    QString name; // the language's own name for itself
    QString file; // the text file
    QString ini;  // the program's language file ("" when there's none)
};

// The guides there are, by name: lang\guide\*.txt in the folders' lang folders (the last folder's
// file wins when several have one). English, which is always there, isn't in the list.
QList<Guide> available(const QStringList& langFolders);
// The guide for a language ("de", "pt_BR", "pt-PT"): its own, else one of the same language. An
// empty code when there's none (English)
Guide forLanguage(const QList<Guide>& guides, const QString& locale);

// The guide's page in a language. missing: the texts still in English
QString page(const QString& english, const Guide& guide, int* missing = nullptr);

// The guide in a language made in `folder` (guide.html and its guide-images): the page's path, or
// "" and why (for the log). english: the guide next to the program.
QString write(const QString& english, const Guide& guide, const QString& folder, QString* error);
// Whether the folder has the language's pictures from this pack (true when there's no pack: the
// English pictures are used)
bool havePictures(const QString& pack, const QString& folder);
// The language's pictures unpacked into the folder. progress(done, total) returns false to stop.
// False and why ("" when stopped) when it didn't finish; the page then shows the English ones.
bool unpackPictures(const QString& pack, const QString& code, const QString& folder, QString* error,
                    const std::function<bool(int, int)>& progress = {});

} // namespace GuideText

} // namespace eld
