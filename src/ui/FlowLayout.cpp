#include "FlowLayout.h"

#include <QStyle>
#include <QWidget>

#include <algorithm>

namespace eld {

FlowLayout::FlowLayout(QWidget* parent) : QLayout(parent) {}

FlowLayout::~FlowLayout() {
    while (QLayoutItem* i = takeAt(0)) delete i;
}

void FlowLayout::addItem(QLayoutItem* item) {
    items_.append(item);
    invalidate();
}

QLayoutItem* FlowLayout::takeAt(int index) {
    if (index < 0 || index >= items_.size()) return nullptr;
    invalidate();
    return items_.takeAt(index);
}

Qt::Orientations FlowLayout::expandingDirections() const {
    for (QLayoutItem* i : items_)
        if (i->expandingDirections() & Qt::Horizontal) return Qt::Horizontal;
    return {};
}

// the spacing, as a row of buttons has it (the style's, when none is set)
int FlowLayout::gapAcross() const {
    if (spacing() >= 0) return spacing();
    const QWidget* w = parentWidget();
    return w ? w->style()->layoutSpacing(QSizePolicy::PushButton, QSizePolicy::PushButton, Qt::Horizontal, nullptr, w) : 6;
}

int FlowLayout::gapDown() const {
    if (spacing() >= 0) return spacing();
    const QWidget* w = parentWidget();
    return w ? w->style()->layoutSpacing(QSizePolicy::PushButton, QSizePolicy::PushButton, Qt::Vertical, nullptr, w) : 6;
}

int FlowLayout::heightForWidth(int width) const {
    return arrange(QRect(0, 0, width, 0), false);
}

QSize FlowLayout::minimumSize() const {
    QSize s;
    for (QLayoutItem* i : items_)
        if (!i->isEmpty()) s = s.expandedTo(i->minimumSize());
    const QMargins m = contentsMargins();
    return s + QSize(m.left() + m.right(), m.top() + m.bottom());
}

QSize FlowLayout::sizeHint() const {
    // all on one line
    int w = 0, h = 0, n = 0;
    for (QLayoutItem* i : items_) {
        if (i->isEmpty()) continue;
        const QSize s = i->sizeHint();
        w += s.width() + (n++ ? gapAcross() : 0);
        h = std::max(h, s.height());
    }
    const QMargins m = contentsMargins();
    return QSize(w + m.left() + m.right(), h + m.top() + m.bottom());
}

void FlowLayout::setGeometry(const QRect& rect) {
    QLayout::setGeometry(rect);
    arrange(rect, true);
}

int FlowLayout::arrange(const QRect& rect, bool place) const {
    const QMargins m = contentsMargins();
    const QRect area = rect.adjusted(m.left(), m.top(), -m.right(), -m.bottom());
    const int across = gapAcross(), down = gapDown();
    QList<QLayoutItem*> shown;
    for (QLayoutItem* i : items_)
        if (!i->isEmpty()) shown << i;
    int y = area.top();
    for (int first = 0; first < shown.size();) {
        // as many as fit on this line (one at least), at their preferred widths
        int used = shown[first]->sizeHint().width(), last = first;
        while (last + 1 < shown.size() && used + across + shown[last + 1]->sizeHint().width() <= area.width())
            used += across + shown[++last]->sizeHint().width();
        int height = 0, growers = 0;
        for (int k = first; k <= last; ++k) {
            height = std::max(height, shown[k]->sizeHint().height());
            growers += bool(shown[k]->expandingDirections() & Qt::Horizontal);
        }
        if (place) {
            int extra = std::max(0, area.width() - used), x = area.left();
            for (int k = first; k <= last; ++k) {
                QLayoutItem* it = shown[k];
                int w = std::min(it->sizeHint().width(), area.width());
                if (growers && (it->expandingDirections() & Qt::Horizontal)) {
                    const int more = extra / growers--;
                    w += more;
                    extra -= more;
                }
                w = std::max(w, std::min(it->minimumSize().width(), area.width()));
                const int h = std::min(height, std::max(it->sizeHint().height(), it->minimumSize().height()));
                const QRect r(x, y + (height - h) / 2, w, h);
                it->setGeometry(QStyle::visualRect(parentWidget() ? parentWidget()->layoutDirection() : Qt::LeftToRight, area, r));
                x += w + across;
            }
        }
        y += height + down;
        first = last + 1;
    }
    return std::max(0, y - down - area.top()) + m.top() + m.bottom();
}

} // namespace eld
