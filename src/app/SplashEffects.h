// SplashEffects - the splash screen's startup effects (new in EmuLoader ReLoaded): neon sign, vector grid,
// marquee light-up, card flip, starfield warp, high scores and signal glitch, and the blinking
// INSERT COIN that can follow any of them.
//
// Each effect draws one frame for a time since it started, from the finished splash screen
// (the artwork with its texts); at its end it shows that picture as it is. Frames are drawn in the artwork's pixels (980 x 600).
#pragma once

#include <QFont>
#include <QImage>
#include <QString>
#include <QStringList>
#include <QVector>

class QPainter;

namespace eld {

struct SplashEffectCache {
    // Marquee: the picture's glow
    qint64 glowKey = 0;
    QImage glow;
    // Starfield
    struct Star { double angle, r, prevR; int color; };
    QVector<Star> stars;
    double starsTime = -1;
    // Neon sign: the dark wall, and the light each part of the sign adds to it (NeonPart)
    QImage neonDark, neonLight[5];
    void reset() { stars.clear(); starsTime = -1; }
};

// The neon sign's pictures (resources\images\neon): the wall with the sign off, then what each part
// adds when it's lit, in the order they light. Loaded at the size they're drawn (px); false when
// one can't be read, or there's no memory for it.
bool loadNeon(SplashEffectCache& c, const QStringList& folders, const QSize& px);

double splashEffectDuration(const QString& key);
// One frame of an effect at time t (seconds). base: the splash screen as it is now.
void paintSplashEffect(QPainter& p, const QString& key, double t, const QImage& base, SplashEffectCache& c);
// The finished picture after an effect.
void paintAfterEffect(QPainter& p, const QString& key, const QImage& base, SplashEffectCache& c);
// INSERT COIN, blinking (t: seconds since the effect ended).
// Over the neon sign it's smaller and lower, under the sign.
void paintInsertCoin(QPainter& p, double t, bool underSign = false);
// Press Start 2P (bundled, SIL Open Font License), unsmoothed, at a multiple of 8 pixels.
QFont arcadeFont(int pixelSize);

} // namespace eld
