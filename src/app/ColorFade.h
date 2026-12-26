// ColorFade - Night Mode turned on or off: the window goes from its old colors to the new ones in a
// quarter of a second, instead of all at once.
//
// The colors themselves change once. What fades is a picture of the window as it was over one of it
// as it is, drawn on top of it meanwhile: smooth however long the games list is. A playing video
// isn't in it: mpv draws it in a window of its own, which stays above this one, playing on.
#pragma once

#include <QElapsedTimer>
#include <QPixmap>
#include <QTimer>
#include <QWidget>
#include <functional>

namespace eld {

class ColorFade : public QWidget {
    Q_OBJECT
public:
    // Runs change(), which gives the window its new colors, and fades to them. At once when the
    // window isn't shown, or the system's animations are turned off.
    static void run(QWidget* window, const std::function<void()>& change);
    static void setDuration(int ms); // 0: none

protected:
    void paintEvent(QPaintEvent* e) override;
    bool eventFilter(QObject* o, QEvent* e) override;

private:
    ColorFade(QWidget* window, const QPixmap& from, const QPixmap& to);
    QPixmap from_, to_;
    QElapsedTimer clock_;
    QTimer tick_;
};

} // namespace eld
