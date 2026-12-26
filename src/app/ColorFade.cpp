#include "ColorFade.h"

#include <QApplication>
#include <QEvent>
#include <QPainter>
#include <QStyle>
#include <algorithm>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace eld {
namespace {
int gDuration = 250;

bool animationsOn() {
#ifdef Q_OS_WIN
    // Settings > Accessibility > Visual effects > Animation effects
    BOOL on = TRUE;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0) && !on) return false;
    return true;
#else
    // (Qt::UI_General is off on every GNOME desktop: it says nothing here)
    return QApplication::style()->styleHint(QStyle::SH_Widget_Animation_Duration) > 0;
#endif
}
} // namespace

void ColorFade::setDuration(int ms) { gDuration = std::max(0, ms); }

void ColorFade::run(QWidget* window, const std::function<void()>& change) {
    if (!window || !window->isVisible() || window->isMinimized() || gDuration <= 0 || !animationsOn()) {
        change();
        return;
    }
    // (in the middle of a fade: from the colors reached)
    const QPixmap from = window->grab();
    delete window->findChild<ColorFade*>(QString(), Qt::FindDirectChildrenOnly);
    window->setUpdatesEnabled(false); // the new colors aren't shown before the fade is over them
    change();
    window->setUpdatesEnabled(true);
    const QPixmap to = window->grab();
    if (from.isNull() || to.isNull() || from.size() != to.size()) return; // (no memory for them, or another size)
    new ColorFade(window, from, to); // (the window's: it goes by itself)
}

ColorFade::ColorFade(QWidget* window, const QPixmap& from, const QPixmap& to) : QWidget(window), from_(from), to_(to) {
    setObjectName("ColorFade");
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_OpaquePaintEvent); // the window under it isn't drawn for each step
    setFocusPolicy(Qt::NoFocus);
    setGeometry(window->rect());
    window->installEventFilter(this);
    connect(&tick_, &QTimer::timeout, this, [this] {
        if (clock_.isValid() && clock_.elapsed() >= gDuration) {
            tick_.stop();
            hide();
            deleteLater();
        } else {
            update();
        }
    });
    show();
    raise();
    tick_.setTimerType(Qt::PreciseTimer);
    tick_.start(15);
}

void ColorFade::paintEvent(QPaintEvent*) {
    if (!clock_.isValid()) clock_.start(); // from its first picture, however long the colors took
    const double t = std::clamp(gDuration > 0 ? double(clock_.elapsed()) / gDuration : 1.0, 0.0, 1.0);
    QPainter p(this);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.drawPixmap(0, 0, to_);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    p.setOpacity(1.0 - t * t * (3 - 2 * t)); // (slow at both ends)
    p.drawPixmap(0, 0, from_);
}

// The window resized (or closed) meanwhile: its own picture, at once
bool ColorFade::eventFilter(QObject* o, QEvent* e) {
    if (o == parent() && (e->type() == QEvent::Resize || e->type() == QEvent::Hide)) {
        tick_.stop();
        hide();
        deleteLater();
    }
    return QWidget::eventFilter(o, e);
}

} // namespace eld
