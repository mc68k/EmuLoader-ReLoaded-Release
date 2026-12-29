#include "MessageBoxFont.h"

#include <QApplication>
#include <QEvent>
#include <QLabel>
#include <QMessageBox>

namespace eld {

namespace {
class MessageBoxFont : public QObject {
public:
    using QObject::QObject;
    bool eventFilter(QObject* o, QEvent* e) override {
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
        // (as it's made, when its icon's label is added: it's too late once it's to be shown)
        if (e->type() == QEvent::ChildAdded)
            if (auto* box = qobject_cast<QMessageBox*>(o)) box->setOption(QMessageBox::Option::DontUseNativeDialog);
#endif
        // Polish: before its size is worked out. Show: Qt may have set the bold font again since.
        if (e->type() == QEvent::Polish || e->type() == QEvent::Show)
            if (auto* box = qobject_cast<QMessageBox*>(o)) apply(box);
        return QObject::eventFilter(o, e);
    }

private:
    static void apply(QMessageBox* box) {
        const bool heading = !box->informativeText().isEmpty() && !Qt::mightBeRichText(box->text());
        for (const char* name : {"qt_msgbox_label", "qt_msgbox_informativelabel"}) {
            auto* label = box->findChild<QLabel*>(name);
            if (!label) continue;
            QFont f = label->font();
            f.setBold(heading && !qstrcmp(name, "qt_msgbox_label"));
            label->setFont(f);
        }
    }
};
} // namespace

void installMessageBoxFont() { qApp->installEventFilter(new MessageBoxFont(qApp)); }

} // namespace eld
