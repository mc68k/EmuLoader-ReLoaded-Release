// VideoPanel - EmuLoader's own video player: a game's video played in a picture panel, over the
// picture, with mpv's library (libmpv: mpv-2.dll, libmpv-2.dll or mpv.dll next to EmuLoader, or
// installed; libmpv.so.2 on Linux). The library is loaded when it's first needed, not linked:
// without it EmuLoader works as before, and the media player of Settings > Video is used.
//
// Windows: mpv draws into this widget's own window (its "wid" option), and mpv's window in it is
// turned off for the mouse, so its clicks go to this one (mpv doesn't take the mouse:
// input-cursor=no). Elsewhere mpv gives its pictures (the render API's software renderer) and this
// widget draws them: that works on Wayland, X11 and macOS alike, and with the LGPL build of mpv,
// whose X11 output is left out. Letterboxed, the panel's background around it. A click stops it
// (stopped(): the picture shows again); a right-click asks for the video's menu.
//
// For testing, setStandIn(true) plays nothing: it records the file and shows its name, so
// what EmuLoader asks of the player can be checked without the library.
#pragma once

#include <QImage>
#include <QString>
#include <QWidget>

#include <atomic>
#include <memory>

class QLabel;

namespace eld {

class VideoPanel : public QWidget {
    Q_OBJECT
public:
    explicit VideoPanel(QWidget* parent);
    ~VideoPanel() override;

    // The library: whether it can be loaded, its file and mpv's version ("" when not loaded)
    static bool available();
    static QString libraryFile();
    static QString version();
    static QString loadError(); // why it couldn't be loaded
    static QString libraryName(); // the file looked for first (mpv-2.dll)
    static void setStandIn(bool on);
    static bool standIn();

    struct Options { bool sound = true, loop = true; int volume = 50; bool paused = false; };
    // Plays file over the parent (it fills it, following its size). paused: shows its first
    // frame and waits for resume() (a Video panel, while the selection settles)
    bool play(const QString& file, const Options& o);
    void resume();
    void pause(); // stays on its picture
    // What a click does: stops the video (over a snapshot: it shows again), or pauses it and goes
    // on (a Video panel, which has nothing under it)
    void setClickPauses(bool on) { clickPauses_ = on; }
    void stop();
    bool playing() const { return playing_; }
    bool paused() const { return playing_ && paused_; }
    QString file() const { return file_; }

signals:
    void ended();   // to its end (without Loop), before stopped()
    void stopped(); // clicked, ended (without Loop) or failed: the picture again
    void failed(const QString& why);
    void contextMenuWanted(const QPoint& globalPos);

protected:
    bool eventFilter(QObject* o, QEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void contextMenuEvent(QContextMenuEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;
#ifndef Q_OS_WIN
    void paintEvent(QPaintEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
#endif

private:
    bool ensureMpv();
    void drainEvents();
    void command(const QStringList& args);
    void passMouseToPanel();
    static void wakeup(void* self);

#ifndef Q_OS_WIN
    static void frameReady(void* self);
    void takeFrame(bool again = false); // mpv's next picture (again: the same one, at a new size)
    struct Unaligned { void operator()(void* p) const { qFreeAligned(p); } };
    void* render_ = nullptr;
    std::unique_ptr<void, Unaligned> pixels_; // frame_'s
    size_t pixelBytes_ = 0;
    QImage frame_;                       // null: none yet (black)
    std::atomic<bool> frameAsked_{false}; // one takeFrame() waiting at a time
#endif
    void* mpv_ = nullptr;
    bool playing_ = false;
    bool paused_ = false;
    bool clickPauses_ = false;
    QString file_;
    QLabel* standInLabel_ = nullptr;
};

} // namespace eld
