// ToolBarIcons - the main tool bar's pictures and captions.
//
// The original's tool bar icons (resources\main_icons\toolbar_filters\*.ico and others) have
// their caption drawn into the picture, in English. Here the caption strip is cut off and the
// caption is shown as text under the picture instead (ElButton::setCaption), so it can be
// translated and stays sharp at any display scaling. Each picture is taken from the icon file's
// best frame for the screen's scaling (the 128x128 frame at 200%), with the drop-down overlay
// drawn on it as before.
#pragma once

#include <QColor>
#include <QIcon>
#include <QSize>
#include <QString>

namespace eld::ToolBarIcons {

// The picture size for a tool bar icon size: 68x68 -> 68x58, 48x48 -> 48x40 (without the
// caption strip), 30x24 -> 30x24 (no caption in that size).
QSize pictureSize(QSize iconSize);

// The shared frame's colors: its backdrop from top to bottom, its edge, and how strong the shine is
struct Tile {
    QColor top{246, 248, 251}, bottom{214, 220, 229}, edge{0, 0, 0, 120};
    int shine = 60;
    bool night = false; // the pictures' own white backgrounds are cleared, so the dark tile shows
    // Night Mode's: a dark tile with a light edge, from two of the night profile's colors
    static Tile dark(const QColor& top, const QColor& bottom) { return {top, bottom, QColor(255, 255, 255, 60), 18, true}; }
};

// The picture of an icon file (without its caption strip when cropCaption), with the overlay file
// (or none) drawn on top, for every display scaling in use.
// frame: draw it in the shared frame when framed() is on (not the orb).
QIcon make(const QString& file, const QString& overlayFile, QSize pictureSize, bool cropCaption, bool frame = true,
           const Tile& tile = Tile());

// The framed pictures ([ToolBar] FramedIcons): each original picture in one shared rounded frame,
// with a soft backdrop, one edge and a light shine, centered with the same margin, so the pictures
// read as one set. The pictures themselves are not changed. Off shows them as the original does.
void setFramed(bool on);
bool framed();

// A plain chevron arrow (pointing right when right, else left) in color, for the picture tool
// bar's previous / next buttons: one arrow style for images, categories and layouts.
QIcon makeChevron(bool right, const QColor& color, QSize size);

// The caption for an icon file name ("favorites.ico" -> "Favorites"), translated; an empty
// string for icons that have none (the orb).
QString caption(const QString& fileName);

// The caption's font size in pixels for a tool bar icon size.
int captionPixelSize(QSize iconSize);

} // namespace eld::ToolBarIcons
