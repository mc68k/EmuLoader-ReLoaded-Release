#include "SizeText.h"
#include "Plurals.h"

#include <QCoreApplication>
#include <QLocale>

namespace eld {

QString sizeText(qint64 bytes) {
    if (bytes < 1024)
        return pluralText(QCoreApplication::translate("eld::SizeText", "%1 Bytes", "%1 Byte", int(bytes)), "%1 Byte", "%1 Bytes", bytes)
            .arg(bytes);
    static const char* units[] = {"KB", "MB", "GB", "TB"};
    double v = bytes / 1024.0;
    int u = 0;
    while (v >= 1024 && u < 3) {
        v /= 1024;
        ++u;
    }
    const QLocale loc;
    QString n = loc.toString(v, 'f', 2);
    const QString dp = loc.decimalPoint();
    if (n.contains(dp)) {
        while (n.endsWith('0')) n.chop(1);
        if (n.endsWith(dp)) n.chop(dp.size());
    }
    return n + ' ' + units[u];
}

} // namespace eld
