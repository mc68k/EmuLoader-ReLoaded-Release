#include "OldRuntime.h"

#include "UpdateInstall.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QtEndian>

#include <cstring>

namespace eld {

namespace {

struct Shipped {
    const char* file;
    qint64 size;
    const char* sha256; // programFileSha256
};
// (every version's, 1.0.0 to 1.3.3: Qt was built again once, for 1.2.0)
const Shipped kShipped[] = {
    {"imageformats/qgif.dll", 34331, "199b0a657fb2a1760652855e8ae04a62845e74314f2126400c0b01a6cdf6cfc9"},
    {"imageformats/qgif.dll", 35882, "43c394623d4485bd03f57e1369a7fd650db505f68b3e943a0a564a919a62bc85"},
    {"imageformats/qico.dll", 36379, "5b463987905486ba937b87f653c1e4ba0eab307dbfc125cd049179ef3b146a58"},
    {"imageformats/qico.dll", 36394, "c5cade9c23c7fdb3b4a07d09838c9a140b2e90b484c557950e7ade24118adf4d"},
    {"imageformats/qjpeg.dll", 461866, "33129fe2e48f4c53738ea5ed54d1e3e32f25c933312306c969ab2946e6dda09e"},
    {"imageformats/qjpeg.dll", 500763, "2c683f8fb46b2a3f5c8a0d2cd0347599e86b98ca56a922b25f72684cca81b6dd"},
    {"imageformats/qsvg.dll", 27690, "b339ebb03b50b595891a0f09561516aeab550b76a3232132608c8ccbc9aa196f"},
    {"libgcc_s_seh-1.dll", 114176, "b0d65e027a843f8bf2651c46b84e94fa3014719c5f2a432a8932d601a6ed1e19"},
    {"libstdc++-6.dll", 2182144, "48257b0ddc93667d76df0faafb0ad55e90ffae2b637c9a8a94fb1e8a0e46e590"},
    {"libwinpthread-1.dll", 55808, "5c06893e80846b8c351d59d166c2db8d8b3deaa41516bc25d7b176753a479922"},
    {"platforms/qoffscreen.dll", 92699, "5357d3b31f84fad5cbf1e0a631d493688b14cfef1c3070796f52897507868cc9"},
    {"platforms/qoffscreen.dll", 93738, "aa02e8b6a19081b353cb82e5563af27fe6085baca09069556d31b286c5a727f8"},
    {"platforms/qwindows.dll", 941595, "856bce8c0e8b943244a766b2d281522038b91a578d75382c229a0098c3347153"},
    {"platforms/qwindows.dll", 1015338, "2919d4e6edf645c446e8617be077f2a419d2965fe81c8088eac2f73b565b6cb1"},
    {"Qt6Core.dll", 6463523, "5b589718bf3a3647aa8b9b0ca390043b07a8f6137a9d10a126573d77d33906bd"},
    {"Qt6Core.dll", 6495764, "3c49855277a05bb1ab833acf53a04fc6ebe8351f976b649452761f295a9ecb67"},
    {"Qt6Gui.dll", 8891407, "f7aff89d35f1df94c4db844305f3bde02ce9f9c3fb13ee7be0b72a0f553a8a36"},
    {"Qt6Gui.dll", 9587742, "013dfc1cf367555840e77c07dd9e66322d6e34fada83de92a1f7b1a81fbe9126"},
    {"Qt6Widgets.dll", 6529551, "23453d29a09c0a90a5db501e19394988722c1521a8762997297b57dcd855dd6a"},
    {"Qt6Widgets.dll", 6618142, "3452d2945076e35f29ca86a6a5194251aa751796400a6e758acac7e4b7e4ffe4"},
    {"styles/qwindowsvistastyle.dll", 169514, "d9e33571251917513fa5c6546482ae0ac5cf4cb29d02995716a677facfdebe53"},
    {"styles/qwindowsvistastyle.dll", 170011, "a0817f0c91df2fc324e22a37ebc59a76c8972695a845f6d8d223239319e74043"},
};
// their folders, removed when nothing is left in them
const char* const kFolders[] = {"platforms", "styles", "imageformats"};
const char* const kLangCheck = "langcheck.exe"; // (each version's was another; no one else's has this name)

bool shipped(const Shipped& s, const QString& file) {
    if (QFileInfo(file).size() != s.size) return false;
    QFile f(file);
    return f.open(QIODevice::ReadOnly) && programFileSha256(f.readAll()) == s.sha256;
}

bool moveTo(const QString& from, const QString& to) {
    QDir().mkpath(QFileInfo(to).absolutePath());
    if (QFileInfo::exists(to) && !QFile::remove(to)) return false;
    return QFile::rename(from, to);
}

} // namespace

QByteArray programFileSha256(QByteArray bytes) {
    // the PE header's place is at 0x3C; the date is 8 bytes into it, the checksum 88
    if (bytes.size() < 0x40 || !bytes.startsWith("MZ")) return {};
    const quint32 pe = qFromLittleEndian<quint32>(bytes.constData() + 0x3C);
    if (qint64(pe) + 92 > bytes.size() || std::memcmp(bytes.constData() + pe, "PE\0\0", 4) != 0) return {};
    std::memset(bytes.data() + pe + 8, 0, 4);
    std::memset(bytes.data() + pe + 88, 0, 4);
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
}

int moveOldRuntime(const QString& programDir) {
    const QDir program(programDir), previous(UpdateInstall::previousFolder(programDir));
    int moved = 0;
    for (const Shipped& s : kShipped) {
        const QString file = QString::fromLatin1(s.file), from = program.filePath(file);
        if (QFileInfo::exists(from) && shipped(s, from) && moveTo(from, previous.filePath(file))) ++moved;
    }
    if (QFileInfo::exists(program.filePath(kLangCheck)) && moveTo(program.filePath(kLangCheck), previous.filePath(kLangCheck))) ++moved;
    if (moved)
        for (const char* f : kFolders) QDir().rmdir(program.filePath(QString::fromLatin1(f)));
    return moved;
}

} // namespace eld
