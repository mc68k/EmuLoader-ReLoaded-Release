// PictureShape - the proportions a game's screen pictures (snapshots, titles, bosses...) are shown
// in. MAME saves them pixel for pixel (Street Fighter II: 384x224), but the monitors stretched every
// game to 4:3 (3:4 when it stood upright), so on a PC's square pixels many look squashed.
// Automatic corrects that; the user can choose the proportions of one game, kept in
// ini_files\picture_proportions.ini. The files themselves are never changed.
#pragma once

#include "ElDatabase.h"

#include <QHash>
#include <QSize>

namespace eld {

struct PictureShape {
    enum Choice { Automatic, FourThree, SixteenNine, AsStored };

    Choice choice = AsStored;
    qint8 screenType = -1, orientation = -1; // as in MameGame
    QSize screen;           // the game's first screen, its own pixels, not rotated ({}: not known)
    bool software = false;  // a software list game: always one screen, in modes of many sizes

    // turned: the list has upright games' screens as they stand (listTurned)
    static PictureShape of(const MameGame& g, Choice c, bool turned = false);
    // A games list has an upright game's screen as the game draws it (Ms. Pac-Man: 288x224), as MAME
    // says it, but some lists have it as it stands (224x288): then most upright games' are tall.
    static bool listTurned(const QVector<MameGame>& games);
    // The size a picture this big is shown in: one side made longer, so no detail is lost.
    QSize corrected(const QSize& picture) const;

    // The picture categories (ImageFinder) that show the game's screen
    static bool isScreen(int category);
};

// The games' own choices: "sf2" or, for a software list game, "nes\smb"
class PictureChoices {
public:
    bool load(const QString& file); // true when there's no file; false: it can't be read
    bool save(const QString& file) const;
    // A game's: its own, else its parent's, else Automatic
    PictureShape::Choice of(const MameGame& g) const;
    // Only what differs from what the game has anyway is kept
    void set(const MameGame& g, PictureShape::Choice c);
    bool isEmpty() const { return map_.isEmpty(); }

private:
    static QString parentKey(const MameGame& g);
    QHash<QString, PictureShape::Choice> map_;
};

} // namespace eld
