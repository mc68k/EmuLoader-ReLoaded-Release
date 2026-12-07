#pragma once
// Text that keeps its own direction in a right-to-left window: a game's title, name or
// manufacturer in English stays left to right, punctuation and all ("Mr. Lo!", "pacman [puckman]"),
// while its place follows the window. Unicode's first strong isolate (FSI ... PDI) around it;
// left to right the text is unchanged.
#include <QGuiApplication>
#include <QString>

namespace eld {

inline QString ownDirection(const QString& text, Qt::LayoutDirection d = QGuiApplication::layoutDirection()) {
    if (d != Qt::RightToLeft || text.isEmpty()) return text;
    return QChar(0x2068) + text + QChar(0x2069);
}

// Text at the start of its box: the left edge, or the right one right to left. Given outright
// (AlignAbsolute), as a painter follows the program's direction rather than its widget's.
inline Qt::Alignment startAlign(Qt::LayoutDirection d = QGuiApplication::layoutDirection()) {
    return (d == Qt::RightToLeft ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignAbsolute;
}

} // namespace eld
