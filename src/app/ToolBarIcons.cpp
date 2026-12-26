#include "ToolBarIcons.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHash>
#include <QImageReader>
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QPixmap>
#include <QScreen>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <vector>

namespace eld::ToolBarIcons {

namespace {

// The picture part of an icon frame: the caption is drawn below row 40 of the 48 pixel frames,
// row 58 of the 68 pixel and row 112 of the 128 pixel ones (the drop-down overlays end there too).
QSize framePicture(QSize frame, bool cropCaption) {
    if (!cropCaption) return frame;
    if (frame.width() >= 128) return {frame.width(), 112};
    if (frame.width() >= 68) return {frame.width(), 58};
    if (frame.width() >= 48) return {frame.width(), 40};
    return frame;
}

bool gFramed = true;

// ---- The pictures for Night Mode's dark tiles

// The pictures drawn on a white (or nearly white) background, which is cleared; the others are whole
// pictures, or have a background in color, and stay as they are.
bool onWhite(const QString& name) {
    static const QSet<QString> names = {
        "favorites.ico", "mamu_.ico", "filter_search_text.ico", "filter5_machines.ico",
        "filter_systems_quick_disabled.ico", "filter_systems_quick_enabled.ico",
        "biossets.ico", "konami.ico", "konami_90s.ico", "awbios.ico", "seattle.ico", "nss.ico"};
    return names.contains(name) || name.startsWith("filter3_") || name.startsWith("filter4_");
}

// The white background taken out: from the picture's edges inwards through the light gray, and on
// through the colors it fades to (which become see-through by how white they are), up to the drawing.
QImage withoutWhite(const QImage& in) {
    QImage out = in.convertToFormat(QImage::Format_ARGB32);
    const int w = out.width(), h = out.height();
    if (out.isNull()) return in;
    const QImage src = out.copy();
    auto at = [&](int x, int y) { return src.pixel(x, y); };
    auto solid = [&](int x, int y) { return x >= 0 && y >= 0 && x < w && y < h && qAlpha(at(x, y)) > 200; };
    auto least = [](QRgb c) { return std::min({qRed(c), qGreen(c), qBlue(c)}); };
    auto gray = [&](QRgb c) { return std::max({qRed(c), qGreen(c), qBlue(c)}) - least(c) <= 24; };
    constexpr int kLight = 195, kStep = 14;
    enum : char { Drawing, Rim, Background };
    std::vector<char> part(size_t(w) * h, Drawing);
    std::vector<QPoint> todo;
    static const QPoint around[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (!solid(x, y) || least(at(x, y)) < kLight || !gray(at(x, y))) continue;
            if (std::all_of(std::begin(around), std::end(around), [&](QPoint d) { return solid(x + d.x(), y + d.y()); })) continue;
            part[size_t(y) * w + x] = Background;
            todo.push_back({x, y});
        }
    while (!todo.empty()) {
        const QPoint p = todo.back();
        todo.pop_back();
        const QRgb c = at(p.x(), p.y());
        for (const QPoint& d : around) {
            const QPoint n = p + d;
            if (!solid(n.x(), n.y())) continue;
            char& there = part[size_t(n.y()) * w + n.x()];
            const QRgb k = at(n.x(), n.y());
            if (there == Background || std::abs(qRed(c) - qRed(k)) > kStep || std::abs(qGreen(c) - qGreen(k)) > kStep ||
                std::abs(qBlue(c) - qBlue(k)) > kStep)
                continue;
            there = Background;
            todo.push_back(n);
        }
    }
    for (int pass = 0; pass < 2; ++pass) { // the drawing's soft edge, two pixels: white is mixed in it
        const std::vector<char> before = part;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                if (solid(x, y) && before[size_t(y) * w + x] == Drawing)
                    for (const QPoint& d : around)
                        if (solid(x + d.x(), y + d.y()) && before[size_t(y + d.y()) * w + x + d.x()] != Drawing) part[size_t(y) * w + x] = Rim;
    }
    for (int y = 0; y < h; ++y) {
        QRgb* line = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const char p = part[size_t(y) * w + x];
            if (p == Drawing) continue;
            const QRgb c = line[x];
            const int a = 255 - least(c); // the least of it that isn't white
            if (a == 0 || (p == Background && gray(c))) {
                line[x] = 0;
                continue;
            }
            auto pure = [a](int v) { return std::clamp((v - (255 - a)) * 255 / a, 0, 255); };
            line[x] = qRgba(pure(qRed(c)), pure(qGreen(c)), pure(qBlue(c)), a * qAlpha(c) / 255);
        }
    }
    return out.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

// The view modes' little windows: their white lists dark and the black texts light (what's in color
// stays, and so does the title bar)
QImage darkWindow(const QImage& in) {
    QImage out = in.convertToFormat(QImage::Format_ARGB32);
    for (int y = out.height() * 18 / 100; y < out.height(); ++y) {
        QRgb* line = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 0; x < out.width(); ++x) {
            const QRgb c = line[x];
            const int most = std::max({qRed(c), qGreen(c), qBlue(c)}), least = std::min({qRed(c), qGreen(c), qBlue(c)});
            if (most - least > 40) continue;
            const int v = 30 + (255 - (most + least) / 2) * 200 / 255;
            line[x] = qRgba(v, v, v, qAlpha(c));
        }
    }
    return out.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

QList<QImage> frames(const QString& file);

// The picture as it's drawn on a dark tile
QImage nightPicture(const QImage& pic, const QString& file) {
    const QString name = QFileInfo(file).fileName().toLower();
    if (name.startsWith("viewmode_")) return darkWindow(pic);
    if (name == "filter3_01_listall.ico") { // two balls, the green one's white box cut into the red one: drawn from the single ones
        const QList<QImage> have = frames(QFileInfo(file).dir().filePath("filter3_02_have.ico")),
                            miss = frames(QFileInfo(file).dir().filePath("filter3_03_miss.ico"));
        if (!have.isEmpty() && !miss.isEmpty()) {
            QImage out(pic.size(), QImage::Format_ARGB32_Premultiplied);
            if (!out.isNull()) {
                out.fill(Qt::transparent);
                QPainter p(&out);
                p.setRenderHint(QPainter::SmoothPixmapTransform);
                const QSizeF ball(pic.width() * 0.61, pic.height() * 0.61);
                auto draw = [&](const QImage& i, QPointF to) {
                    const QImage ownPart = i.copy(QRect(QPoint(0, 0), framePicture(i.size(), true)));
                    p.drawImage(QRectF(to, ball), withoutWhite(ownPart), QRectF(ownPart.rect()));
                };
                draw(miss.last(), QPointF(pic.width() - ball.width(), pic.height() - ball.height()));
                draw(have.last(), QPointF(0, 0));
                return out;
            }
        }
    }
    return onWhite(name) ? withoutWhite(pic) : pic;
}

// The shared frame, drawn as wide as the picture's frame and in the shape of the tool bar picture
// (128x107 from a 128 pixel frame for 48x40):
// a rounded tile with a light backdrop, the picture centered in it with the same margin (a whole
// picture gets softly rounded corners, a shape on white or clear is placed as it is), a light shine
// over the top and one thin edge. All measures are fractions of the 128 pixel frame.
// file: the picture's, for a dark tile's own picture of it (nightPicture)
QImage framedPicture(const QImage& pic, QSize shape, const Tile& colors, const QString& file) {
    // The tile has the tool bar picture's shape (48x40), as wide as the source frame.
    const QSize sz(pic.width(), qRound(pic.width() * qreal(shape.height()) / shape.width()));
    const qreal u = sz.width() / 128.0;
    QImage out(sz, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const QRectF tile = QRectF(out.rect()).adjusted(0.5 * u, 0.5 * u, -0.5 * u, -0.5 * u);
    const qreal radius = 16 * u;
    QPainterPath tilePath;
    tilePath.addRoundedRect(tile, radius, radius);
    p.setClipPath(tilePath);
    QLinearGradient back(0, 0, 0, sz.height());
    back.setColorAt(0, colors.top);
    back.setColorAt(1, colors.bottom);
    p.fillPath(tilePath, back);

    // The picture's own extent (what isn't clear), and whether it is a whole picture.
    QRect box;
    qint64 solid = 0;
    for (int y = 0; y < pic.height(); ++y) {
        const QRgb* line = reinterpret_cast<const QRgb*>(pic.constScanLine(y));
        for (int x = 0; x < pic.width(); ++x) {
            const int a = qAlpha(line[x]);
            if (a > 8) box |= QRect(x, y, 1, 1);
        }
    }
    if (box.isEmpty()) box = pic.rect();
    for (int y = box.top(); y <= box.bottom(); ++y) {
        const QRgb* line = reinterpret_cast<const QRgb*>(pic.constScanLine(y));
        for (int x = box.left(); x <= box.right(); ++x)
            if (qAlpha(line[x]) > 250) ++solid;
    }
    const bool whole = solid > 0.9 * box.width() * box.height();
    const qreal pad = 7 * u;
    const qreal scale = std::min((sz.width() - 2 * pad) / box.width(), (sz.height() - 2 * pad) / box.height());
    const QSizeF fit(box.width() * scale, box.height() * scale);
    const QRectF target(QPointF((sz.width() - fit.width()) / 2, (sz.height() - fit.height()) / 2), fit);
    p.save();
    if (whole) {
        QPainterPath round;
        round.addRoundedRect(target, 7 * u, 7 * u);
        p.setClipPath(round, Qt::IntersectClip);
    }
    p.drawImage(target, colors.night ? nightPicture(pic, file) : pic, box); // (as big as in light mode)
    p.restore();

    QLinearGradient shine(0, 0, 0, sz.height() * 0.45);
    shine.setColorAt(0, QColor(255, 255, 255, colors.shine));
    shine.setColorAt(1, QColor(255, 255, 255, 0));
    p.fillRect(QRectF(0, 0, sz.width(), sz.height() * 0.45), shine);
    p.setClipping(false);
    QPen edge(colors.edge, 1.25 * u);
    p.setPen(edge);
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(tile.adjusted(0.6 * u, 0.6 * u, -0.6 * u, -0.6 * u), radius - 0.6 * u, radius - 0.6 * u);
    return out;
}

// A light sharpening after the scale down, so the framed pictures stay crisp at tool bar size
// (an unsharp mask: the picture plus 0.55 of its difference from a 3x3 blur, on the colors only).
QImage sharpened(const QImage& in) {
    if (in.width() < 3 || in.height() < 3) return in;
    QImage src = in.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QImage out = src.copy();
    const int w = src.width(), h = src.height();
    for (int y = 1; y < h - 1; ++y) {
        QRgb* o = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 1; x < w - 1; ++x) {
            const QRgb c = reinterpret_cast<const QRgb*>(src.constScanLine(y))[x];
            const int a = qAlpha(c);
            if (a < 255) continue; // the rounded edge is left as drawn
            int sum[3] = {0, 0, 0};
            for (int dy = -1; dy <= 1; ++dy) {
                const QRgb* l = reinterpret_cast<const QRgb*>(src.constScanLine(y + dy));
                for (int dx = -1; dx <= 1; ++dx) {
                    sum[0] += qRed(l[x + dx]);
                    sum[1] += qGreen(l[x + dx]);
                    sum[2] += qBlue(l[x + dx]);
                }
            }
            auto sharp = [](int v, int blur) { return std::clamp(v + (v - blur) * 55 / 100, 0, 255); };
            o[x] = qRgba(sharp(qRed(c), sum[0] / 9), sharp(qGreen(c), sum[1] / 9), sharp(qBlue(c), sum[2] / 9), a);
        }
    }
    return out;
}

QList<QImage> frames(const QString& file) {
    QList<QImage> out;
    QImageReader r(file);
    do {
        QImage i = r.read();
        if (!i.isNull()) out << i.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    } while (r.jumpToNextImage());
    std::sort(out.begin(), out.end(), [](const QImage& a, const QImage& b) { return a.width() < b.width(); });
    return out;
}

// The display scalings in use: 1 and every screen's.
QList<qreal> scalings() {
    QList<qreal> out{1.0};
    for (QScreen* s : QGuiApplication::screens())
        if (!out.contains(s->devicePixelRatio())) out << s->devicePixelRatio();
    if (qApp && !out.contains(qApp->devicePixelRatio())) out << qApp->devicePixelRatio();
    return out;
}

} // namespace

void setFramed(bool on) { gFramed = on; }

QIcon makeChevron(bool right, const QColor& color, QSize size) {
    QIcon icon;
    for (qreal dpr : scalings()) {
        QImage out(qRound(size.width() * dpr), qRound(size.height() * dpr), QImage::Format_ARGB32_Premultiplied);
        out.fill(Qt::transparent);
        QPainter p(&out);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(dpr * size.width() / 16.0, dpr * size.height() / 16.0);
        QPen pen(color, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(pen);
        QPainterPath path;
        if (right) { path.moveTo(6, 3); path.lineTo(11, 8); path.lineTo(6, 13); }
        else { path.moveTo(10, 3); path.lineTo(5, 8); path.lineTo(10, 13); }
        p.drawPath(path);
        p.end();
        QPixmap px = QPixmap::fromImage(out);
        px.setDevicePixelRatio(dpr);
        icon.addPixmap(px, QIcon::Normal);
        QImage dim = out;
        QPainter d(&dim);
        d.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        d.fillRect(dim.rect(), QColor(0, 0, 0, 90));
        d.end();
        QPixmap dp = QPixmap::fromImage(dim);
        dp.setDevicePixelRatio(dpr);
        icon.addPixmap(dp, QIcon::Disabled);
    }
    return icon;
}
bool framed() { return gFramed; }

QSize pictureSize(QSize iconSize) {
    return framePicture(iconSize, true);
}

QIcon make(const QString& file, const QString& overlayFile, QSize picture, bool cropCaption, bool frame, const Tile& tile) {
    frame = frame && gFramed;
    const QList<QImage> pics = frames(file);
    if (pics.isEmpty()) return {};
    // The overlay is the original's dark outline around the picture (two boxes for the two-picture
    // filters), drawn where the picture sits in the icon file; the shared frame takes its place.
    const QList<QImage> overlays = overlayFile.isEmpty() || frame ? QList<QImage>() : frames(overlayFile);
    QIcon icon;
    for (qreal dpr : scalings()) {
        QSize phys(qRound(picture.width() * dpr), qRound(picture.height() * dpr));
        // The smallest frame whose picture is at least as big; else the biggest.
        QImage src = pics.last();
        // Framed, always the biggest: the small frames are drawn with their own dark border
        // and a tighter fit, which the shared frame would show doubled.
        if (!frame)
            for (const QImage& f : pics)
                if (framePicture(f.size(), cropCaption).width() >= phys.width()) { src = f; break; }
        QImage img = src.copy(QRect(QPoint(0, 0), framePicture(src.size(), cropCaption)));
        if (frame) // the shared frame is drawn at the frame's size; the overlay goes on top of it
            img = framedPicture(img, picture, tile, file);
        for (const QImage& o : overlays) // the drop-down frame, from the same frame size
            if (o.size() == src.size()) {
                QPainter(&img).drawImage(0, 0, o.copy(img.rect()));
                break;
            }
        QImage out(phys, QImage::Format_ARGB32_Premultiplied);
        out.fill(Qt::transparent);
        QImage s = img.size() == phys ? img : img.scaled(phys, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        if (frame && s.size() != img.size()) s = sharpened(s);
        QPainter(&out).drawImage((phys.width() - s.width()) / 2, (phys.height() - s.height()) / 2, s);
        QPixmap px = QPixmap::fromImage(out);
        px.setDevicePixelRatio(dpr);
        icon.addPixmap(px, QIcon::Normal);
        icon.addPixmap(px, QIcon::Disabled); // buttons not ported yet keep their look
    }
    return icon;
}

QString caption(const QString& fileName) {
    static const QHash<QString, const char*> captions = {
        {"EmuLoader_Orb.ico", QT_TRANSLATE_NOOP("ToolBar", "Menu")},
        {"information.ico", QT_TRANSLATE_NOOP("ToolBar", "Guide")},
        {"error.ico", QT_TRANSLATE_NOOP("ToolBar", "MAME Problems")}, // (msgbox_icons: the MAME Problems button)
        {"viewmode_01_details.ico", QT_TRANSLATE_NOOP("ToolBar", "Details")},
        {"viewmode_02_grouped.ico", QT_TRANSLATE_NOOP("ToolBar", "Grouped")},
        {"viewmode_03_small.ico", QT_TRANSLATE_NOOP("ToolBar", "Small Icons")},
        {"viewmode_04_large.ico", QT_TRANSLATE_NOOP("ToolBar", "Large Icons")},
        {"viewmode_05_tile.ico", QT_TRANSLATE_NOOP("ToolBar", "Tiles")},
        {"viewmode_06_thumbnail.ico", QT_TRANSLATE_NOOP("ToolBar", "Thumbnails")},
        {"filter5_machines.ico", QT_TRANSLATE_NOOP("ToolBar", "Machines")},
        {"filter_systems_quick_disabled.ico", QT_TRANSLATE_NOOP("ToolBar", "Systems")},
        {"filter_systems_quick_enabled.ico", QT_TRANSLATE_NOOP("ToolBar", "Systems")},
        {"favorites.ico", QT_TRANSLATE_NOOP("ToolBar", "Favorites")},
        {"allgames.ico", QT_TRANSLATE_NOOP("ToolBar", "All Games")},
        {"filter2_01_both.ico", QT_TRANSLATE_NOOP("ToolBar", "Parents + Clones")},
        {"filter2_02_parent.ico", QT_TRANSLATE_NOOP("ToolBar", "Parents")},
        {"filter2_03_clone.ico", QT_TRANSLATE_NOOP("ToolBar", "Clones")},
        {"filter3_01_listall.ico", QT_TRANSLATE_NOOP("ToolBar", "Have + Missing")},
        {"filter3_02_have.ico", QT_TRANSLATE_NOOP("ToolBar", "Available")},
        {"filter3_03_miss.ico", QT_TRANSLATE_NOOP("ToolBar", "Missing")},
        {"filter3_04_missroms.ico", QT_TRANSLATE_NOOP("ToolBar", "Missing ROMs")},
        {"filter3_05_have_and_missroms.ico", QT_TRANSLATE_NOOP("ToolBar", "Available + Missing ROMs")},
        {"filter3_06_miss_and_missroms.ico", QT_TRANSLATE_NOOP("ToolBar", "Missing + Missing ROMs")},
        {"filter4_01_all.ico", QT_TRANSLATE_NOOP("ToolBar", "All Drivers")},
        {"filter4_02_good-imperfect.ico", QT_TRANSLATE_NOOP("ToolBar", "Good + Imperfect")},
        {"filter4_03_good.ico", QT_TRANSLATE_NOOP("ToolBar", "Good")},
        {"filter4_04_imperfect.ico", QT_TRANSLATE_NOOP("ToolBar", "Imperfect")},
        {"filter4_05_preliminary.ico", QT_TRANSLATE_NOOP("ToolBar", "Preliminary")},
        {"mamu_.ico", QT_TRANSLATE_NOOP("ToolBar", "MAMu_")},
        {"filter_extra.ico", QT_TRANSLATE_NOOP("ToolBar", "Misc")},
        {"cdimage_cue_enabled.ico", QT_TRANSLATE_NOOP("ToolBar", "Use .cue")},
        {"cdimage_cue_disabled.ico", QT_TRANSLATE_NOOP("ToolBar", "Use .cue")},
        {"emu_useparameter.ico", QT_TRANSLATE_NOOP("ToolBar", "Parameters")},
        {"games_mru.ico", QT_TRANSLATE_NOOP("ToolBar", "Last Played")},
        {"emulators.ico", QT_TRANSLATE_NOOP("ToolBar", "Emulators")},
        {"filter_search_text.ico", QT_TRANSLATE_NOOP("ToolBar", "Search")},
        {"hide_games.ico", QT_TRANSLATE_NOOP("ToolBar", "Hide Games")},
        // Games Filters - MAME and Arcade (resources\main_icons\arcade_filters\): the original's short captions
        {"arcadia.ico", QT_TRANSLATE_NOOP("ToolBar", "Arcadia")},
        {"atari.ico", QT_TRANSLATE_NOOP("ToolBar", "Atari")},
        {"atari_90s.ico", QT_TRANSLATE_NOOP("ToolBar", "Atari 90s")},
        {"atari_mix1.ico", QT_TRANSLATE_NOOP("ToolBar", "Atari Mix")},
        {"atarisy1.ico", QT_TRANSLATE_NOOP("ToolBar", "Atari Sys 1")},
        {"atarisy2.ico", QT_TRANSLATE_NOOP("ToolBar", "Atari Sys 2")},
        {"awbios.ico", QT_TRANSLATE_NOOP("ToolBar", "Atomiswave")},
        {"biossets.ico", QT_TRANSLATE_NOOP("ToolBar", "BIOS Sets")},
        {"capcom.ico", QT_TRANSLATE_NOOP("ToolBar", "Capcom")},
        {"capcom_80s.ico", QT_TRANSLATE_NOOP("ToolBar", "Capcom 80s")},
        {"chd.ico", QT_TRANSLATE_NOOP("ToolBar", "CHD")},
        {"chihiro.ico", QT_TRANSLATE_NOOP("ToolBar", "Chihiro")},
        {"cps1.ico", QT_TRANSLATE_NOOP("ToolBar", "CPS-1")},
        {"cps2.ico", QT_TRANSLATE_NOOP("ToolBar", "CPS-2")},
        {"cps3.ico", QT_TRANSLATE_NOOP("ToolBar", "CPS-3")},
        {"cpzn1.ico", QT_TRANSLATE_NOOP("ToolBar", "ZN-1")},
        {"cpzn2.ico", QT_TRANSLATE_NOOP("ToolBar", "ZN-2")},
        {"decocass.ico", QT_TRANSLATE_NOOP("ToolBar", "DECO Tape")},
        {"devicesets.ico", QT_TRANSLATE_NOOP("ToolBar", "Devices")},
        {"globalvr.ico", QT_TRANSLATE_NOOP("ToolBar", "Global VR")},
        {"hornet_gticlub.ico", QT_TRANSLATE_NOOP("ToolBar", "Hornet/GTI")},
        {"irem.ico", QT_TRANSLATE_NOOP("ToolBar", "Irem Misc")},
        {"konami.ico", QT_TRANSLATE_NOOP("ToolBar", "Konami")},
        {"konami_80s.ico", QT_TRANSLATE_NOOP("ToolBar", "Konami 80s")},
        {"konami_90s.ico", QT_TRANSLATE_NOOP("ToolBar", "Konami 90s")},
        {"konamigq.ico", QT_TRANSLATE_NOOP("ToolBar", "Konami GQ")},
        {"konamigv.ico", QT_TRANSLATE_NOOP("ToolBar", "Konami GV")},
        {"konamigx.ico", QT_TRANSLATE_NOOP("ToolBar", "Konami GX")},
        {"ksys573.ico", QT_TRANSLATE_NOOP("ToolBar", "Konami 573")},
        {"megaplay.ico", QT_TRANSLATE_NOOP("ToolBar", "Mega Play")},
        {"megatech.ico", QT_TRANSLATE_NOOP("ToolBar", "Mega-Tech")},
        {"midway.ico", QT_TRANSLATE_NOOP("ToolBar", "Midway")},
        {"model1.ico", QT_TRANSLATE_NOOP("ToolBar", "Model 1")},
        {"model2.ico", QT_TRANSLATE_NOOP("ToolBar", "Model 2")},
        {"model3.ico", QT_TRANSLATE_NOOP("ToolBar", "Model 3")},
        {"namco.ico", QT_TRANSLATE_NOOP("ToolBar", "Namco")},
        {"namco_90s.ico", QT_TRANSLATE_NOOP("ToolBar", "Namco 90s")},
        {"namco_mix1.ico", QT_TRANSLATE_NOOP("ToolBar", "Namco Mix")},
        {"namcops2.ico", QT_TRANSLATE_NOOP("ToolBar", "Sys 246/256")},
        {"namcos1.ico", QT_TRANSLATE_NOOP("ToolBar", "System 1")},
        {"namcos2.ico", QT_TRANSLATE_NOOP("ToolBar", "System 2")},
        {"namcos11.ico", QT_TRANSLATE_NOOP("ToolBar", "Sys 10/11")},
        {"namcos12.ico", QT_TRANSLATE_NOOP("ToolBar", "System 12")},
        {"namcos21.ico", QT_TRANSLATE_NOOP("ToolBar", "System 21")},
        {"namcos22.ico", QT_TRANSLATE_NOOP("ToolBar", "Sys 22/23")},
        {"naomi.ico", QT_TRANSLATE_NOOP("ToolBar", "Naomi")},
        {"naomi2.ico", QT_TRANSLATE_NOOP("ToolBar", "Naomi 2")},
        {"naomi2gd.ico", QT_TRANSLATE_NOOP("ToolBar", "Naomi 2 GD")},
        {"naomigd.ico", QT_TRANSLATE_NOOP("ToolBar", "Naomi GD")},
        {"neogeo.ico", QT_TRANSLATE_NOOP("ToolBar", "Neo-Geo")},
        {"nintendo.ico", QT_TRANSLATE_NOOP("ToolBar", "Nintendo")},
        {"nintendo_nostalgia.ico", QT_TRANSLATE_NOOP("ToolBar", "Nostalgia")},
        {"nss.ico", QT_TRANSLATE_NOOP("ToolBar", "Super System")},
        {"pgm.ico", QT_TRANSLATE_NOOP("ToolBar", "PGM")},
        {"playch10.ico", QT_TRANSLATE_NOOP("ToolBar", "PlayChoice-10")},
        {"seattle.ico", QT_TRANSLATE_NOOP("ToolBar", "Seattle")},
        {"sega.ico", QT_TRANSLATE_NOOP("ToolBar", "Sega")},
        {"segac2.ico", QT_TRANSLATE_NOOP("ToolBar", "Sega C/C2")},
        {"segaxybd.ico", QT_TRANSLATE_NOOP("ToolBar", "Sega X/Y")},
        {"simpl156.ico", QT_TRANSLATE_NOOP("ToolBar", "Simple 156")},
        {"ssv.ico", QT_TRANSLATE_NOOP("ToolBar", "SSV")},
        {"stv.ico", QT_TRANSLATE_NOOP("ToolBar", "ST-V")},
        {"system1.ico", QT_TRANSLATE_NOOP("ToolBar", "Sega 1/2")},
        {"system16.ico", QT_TRANSLATE_NOOP("ToolBar", "Sega 16")},
        {"system18.ico", QT_TRANSLATE_NOOP("ToolBar", "Sega 18")},
        {"system24.ico", QT_TRANSLATE_NOOP("ToolBar", "Sega 24")},
        {"system32.ico", QT_TRANSLATE_NOOP("ToolBar", "Sega 32")},
        {"taito.ico", QT_TRANSLATE_NOOP("ToolBar", "Taito")},
        {"taito_f2.ico", QT_TRANSLATE_NOOP("ToolBar", "Taito F2")},
        {"taito_f3.ico", QT_TRANSLATE_NOOP("ToolBar", "Taito F3")},
        {"taito_fx1.ico", QT_TRANSLATE_NOOP("ToolBar", "Taito FX-1")},
        {"taito_misc.ico", QT_TRANSLATE_NOOP("ToolBar", "Taito Misc")},
        {"taito_mix1.ico", QT_TRANSLATE_NOOP("ToolBar", "Taito Mix 1")},
        {"taito_mix2.ico", QT_TRANSLATE_NOOP("ToolBar", "Taito Mix 2")},
        {"taitogn.ico", QT_TRANSLATE_NOOP("ToolBar", "G-NET")},
        {"taitotx.ico", QT_TRANSLATE_NOOP("ToolBar", "Type X")},
        {"triforce.ico", QT_TRANSLATE_NOOP("ToolBar", "Triforce")},
        {"vector.ico", QT_TRANSLATE_NOOP("ToolBar", "Vector")},
        {"vegas.ico", QT_TRANSLATE_NOOP("ToolBar", "Vegas")},
        {"viper.ico", QT_TRANSLATE_NOOP("ToolBar", "Viper")},
        {"vsnes.ico", QT_TRANSLATE_NOOP("ToolBar", "VS System")},
        {"no_icon.ico", ""},
    };
    QString name = QFileInfo(fileName).fileName();
    auto it = captions.constFind(name);
    if (it == captions.cend()) return QFileInfo(fileName).completeBaseName(); // a new icon: its file name
    return **it ? QCoreApplication::translate("ToolBar", *it) : QStringLiteral("");
}

int captionPixelSize(QSize iconSize) {
    return iconSize.width() >= 68 ? 12 : iconSize.width() >= 48 ? 11 : 10;
}

} // namespace eld::ToolBarIcons
