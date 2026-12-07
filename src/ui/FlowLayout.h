#pragma once
// Widgets in a row that wraps: all on one line when the room allows, else on as many lines as it
// takes, each line as full as fits. Extra room on a line goes to its widgets that can grow
// (horizontal policy Expanding), so a list box beside its buttons widens as a row would. Right to
// left, each line runs from the right. Its minimum width is its widest widget, so a window can be
// narrower than the whole row; the height follows the width (heightForWidth).
#include <QLayout>
#include <QList>

namespace eld {

class FlowLayout : public QLayout {
public:
    explicit FlowLayout(QWidget* parent = nullptr);
    ~FlowLayout() override;

    void addItem(QLayoutItem* item) override;
    int count() const override { return int(items_.size()); }
    QLayoutItem* itemAt(int index) const override { return items_.value(index); }
    QLayoutItem* takeAt(int index) override;

    Qt::Orientations expandingDirections() const override;
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override;
    QSize minimumSize() const override;
    QSize sizeHint() const override;
    void setGeometry(const QRect& rect) override;

private:
    int arrange(const QRect& rect, bool place) const; // the height it takes in rect.width()
    int gapAcross() const;
    int gapDown() const;
    QList<QLayoutItem*> items_;
};

} // namespace eld
