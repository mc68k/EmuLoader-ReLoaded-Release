#include "PictureShape.h"

#include "TextFile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>
#include <cmath>

namespace eld {

namespace {
struct Name { const char* text; PictureShape::Choice choice; };
const Name kNames[] = {{"auto", PictureShape::Automatic}, {"4:3", PictureShape::FourThree},
                       {"16:9", PictureShape::SixteenNine}, {"stored", PictureShape::AsStored}};
bool near(double a, double b, double by) { return std::abs(a / b - 1) < by; }
}

bool PictureShape::isScreen(int category) {
    switch (category) {
    case 0: case 1: case 9: case 10: case 11: case 12: case 13: case 14: case 15: case 16: return true;
    default: return false; // marquees, flyers, cabinets, covers, artwork...
    }
}

PictureShape PictureShape::of(const MameGame& g, Choice c, bool turned) {
    PictureShape s;
    s.choice = c;
    s.screenType = g.screenType;
    s.orientation = g.orientation;
    s.software = g.isSoftware();
    const QStringList wh = g.resolution.split('x');
    if (wh.size() == 2 && wh[0].toInt() > 0 && wh[1].toInt() > 0) s.screen = QSize(wh[0].toInt(), wh[1].toInt());
    if (turned && s.orientation == 1) s.screen.transpose();
    return s;
}

bool PictureShape::listTurned(const QVector<MameGame>& games) {
    int tall = 0, wide = 0;
    for (const MameGame& g : games) {
        const int x = g.orientation == 1 ? int(g.resolution.indexOf('x')) : -1;
        if (x <= 0) continue;
        const int w = g.resolution.left(x).toInt(), h = g.resolution.mid(x + 1).toInt();
        if (h > w) ++tall;
        else if (w > h) ++wide;
    }
    return tall > wide;
}

QSize PictureShape::corrected(const QSize& picture) const {
    if (picture.isEmpty() || choice == AsStored) return picture;
    const double now = double(picture.width()) / picture.height();
    double target = choice == SixteenNine ? 16.0 / 9 : 4.0 / 3;
    if (orientation == 1) target = 1 / target;
    if (choice == Automatic) {
        if (screenType != 0 && screenType != 1) return picture; // an LCD's pixels are square
        if (!software) {
            // more than one screen in the picture (Darius, Punch-Out!!): not one 4:3 monitor's
            double screenShape = target;
            if (!screen.isEmpty()) {
                const double flat = double(screen.width()) / screen.height();
                screenShape = orientation == 1 ? 1 / flat : flat;
                // an upright game's picture saved lying down
                if (orientation == 1 && near(now, flat, 0.02) && !near(flat, screenShape, 0.05)) {
                    target = 1 / target;
                    screenShape = flat;
                }
            }
            // A screen twice as wide as it's high (512x224: Buck Rogers) saved with its lines doubled,
            // or half its columns: one screen all the same, not two, one above the other
            const bool wide = !screen.isEmpty() && screen.width() > 1.9 * screen.height();
            const bool doubled = wide && near(now, orientation == 1 ? screenShape * 2 : screenShape / 2, 0.02);
            if (!doubled && (now / screenShape < 0.7 || now / screenShape > 1.5)) return picture;
        }
    }
    if (near(now, target, 0.015)) return picture;
    return now > target ? QSize(picture.width(), qRound(picture.width() / target))
                        : QSize(qRound(picture.height() * target), picture.height());
}

bool PictureChoices::load(const QString& file) {
    map_.clear();
    if (!QFile::exists(file)) return true;
    QString text;
    if (!readTextFile(file, text)) return false;
    for (const QString& raw : text.split('\n')) {
        const QString line = raw.trimmed();
        const int eq = line.indexOf('=');
        if (eq <= 0 || line.startsWith(';') || line.startsWith('[')) continue;
        const QString value = line.mid(eq + 1).trimmed().toLower();
        for (const Name& n : kNames)
            if (value == QLatin1String(n.text)) map_.insert(line.left(eq).trimmed().toLower(), n.choice);
    }
    return true;
}

bool PictureChoices::save(const QString& file) const {
    if (map_.isEmpty()) return !QFile::exists(file) || QFile::remove(file);
    QDir().mkpath(QFileInfo(file).absolutePath());
    QStringList keys = map_.keys();
    keys.sort();
    QString text = "[Proportions]\r\n";
    for (const QString& k : keys)
        for (const Name& n : kNames)
            if (n.choice == map_[k]) text += k + '=' + n.text + "\r\n";
    return writeTextFile(file, text);
}

QString PictureChoices::parentKey(const MameGame& g) {
    if (g.cloneOf.isEmpty()) return {};
    return (g.softwareList.isEmpty() ? g.cloneOf : g.softwareList + '\\' + g.cloneOf).toLower();
}

PictureShape::Choice PictureChoices::of(const MameGame& g) const {
    if (map_.isEmpty()) return PictureShape::Automatic;
    if (auto it = map_.constFind(g.key().toLower()); it != map_.cend()) return *it;
    const QString parent = parentKey(g);
    return parent.isEmpty() ? PictureShape::Automatic : map_.value(parent, PictureShape::Automatic);
}

void PictureChoices::set(const MameGame& g, PictureShape::Choice c) {
    map_.remove(g.key().toLower());
    if (of(g) != c) map_.insert(g.key().toLower(), c);
}

} // namespace eld
