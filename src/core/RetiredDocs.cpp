#include "RetiredDocs.h"

#include "UpdateInstall.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>

namespace eld {

namespace {

struct Retired {
    const char* file; // in docs
    const char* sha256;
};
const Retired kRetired[] = {
    {"7-Zip-License.txt", "519ac0a4bded9c18ea02e0afb71f663d8c47373bd9facd3ac96a79f51d77765d"},
    {"arcade/el-listformat.txt", "a69d8704acc3799ca493516473684cce8a8b3ba8629314a628252016795cf8e9"},
    {"arcade/el-mess-info.txt", "6a6d30dee2a8a1c5b52220072418bc978d8917fd7d2ce6823ffb4532bcfed907"},
    {"arcade/el-romsdatabaseformat.txt", "8594fb373cc4524ec05f0ace1eed3f1a0d9be3bea362f3b14ee8c88fdd30febb"},
    {"arcade/el-scan_result-format.txt", "097b1ac7887df944100c1c448b76062f13bb81acd5861f5c1ba2c4922c088b32"},
    {"changelog.css", "fc4eae4f1295d9574fa576e990d9865e32b7fc4e9c0e85870950c3060a7c7718"},
    {"changelog.htm", "3d55ed4d411457e07269a7ae95e666f034cd1787a00967ad1e20e8bbf5d7e34a"},
    {"changelog.htm", "5c3851a128dcc9292c969d1869fc220bf89c0b8d23036bae7c35f02fbf367ab8"},
    {"console_computer/emulator_parameters.txt", "55a950ce1068b74f6d672678ee8e4b964b42e3d7ca509b66eb0a107f2973d10d"},
    {"console_computer/listformat.txt", "6213c85c7ebd575879a58f7e40a451353212058c3a7c81744d5710c324150e36"},
    {"console_computer/page_styles.css", "a8b0dda5fd7ced958809255152324a5d3e3205c0b2604fa4383ffb8f30c28224"},
    {"console_computer/special_rules/Amiga.rtf", "7c9ead0e6f30c11cac7c34525b14053bac76a00566815418e03d16ff0f360bfc"},
    {"console_computer/special_rules/Amstrad CPC.rtf", "0d0bc2b3fab69718408129ac944e9c07f04358def14dc199a87782c2e07606b7"},
    {"console_computer/special_rules/Apple II.rtf", "1590b6f4c2646041b65d9307d165d9fe236f8509b9ba052dfcc9ff7c1d1c1cd2"},
    {"console_computer/special_rules/Apple IIGS.rtf", "d4dd43d83f6a3300cacd2827d2523d2b9cc4a96c5f1740c6ef205583da3b8d16"},
    {"console_computer/special_rules/Atari 800.rtf", "1be84f87fadaafeaf680dec0162165b1a9d4ba57c6c1a7aed70b9220b5c1b938"},
    {"console_computer/special_rules/Commodore 64.rtf", "8082f5e205568af2db590052263e4479d87a1902748c4f29e2c15a599e917f61"},
    {"console_computer/special_rules/PSP.rtf", "42b5f985f303862a33672f5680da3087e30d1ce24d9af562ce30a32f1af6071d"},
    {"console_computer/systems_emulators.htm", "36e71eb719c90d4fd2d4df4615c1619d98f0648faca172f57fc1590e1819f30c"},
    {"console_computer/systemsfolders.txt", "986568b62950e7074c4543461ec620225fed329e036a35b9cc3390b42f493543"},
    {"el-bugs.txt", "34d76c41881e5ea1c73bd18e2da354955e3b4ecd2bfd0d02e8b736fafe75e5c7"},
    {"el-faq.txt", "4a5a60d76fe8e153574f552be53e0f15f826571cf102b12b64e33266208d17a7"},
    {"el-history_jurassic.html", "95360e462741d96a7cff05b11f658337f0392023aaeb1a79f3b3fdad4a226ea1"},
    {"el-history_jurassic.txt", "a4184950187c70de7afe1aa56831417e63f9b06e9016eefbfd2637c8f02e6bac"},
    {"el-history_old.txt", "b236bfacb618609e4a9c529ddd3f039e4b7efcf097e4ab6f6b5e9d5c6e208bd2"},
    {"el-notavailableimage.txt", "56f5325dedf9f93734b10871633f8319925be7b02b7087adbcc985fda0c4a1ab"},
    {"el-project.txt", "da2360f079a50afa0529dfc56fe6443b18dac9da7573516a1855ffa40ff8c136"},
    {"el-quick-setup-quide.txt", "c97ded91f4c802cca314839553011d7aede564da420a1c905d2f400d3eb4803a"},
    {"el-readme.txt", "886c0bd0ba19d75ca9e8d35435a16eaf059befcce0e762a42aa0c3d35bff9a30"},
    {"el-todo.txt", "f033d51a89d5ed1dd57ad4d68b8a20053d60b22af91878b326dcd9c32591b323"},
    {"entry.gif", "8c5bc7617caef01e7eabfacd89c162a230a6bebaf663ca343e765d7489425d45"},
    {"history.htm", "3b5748394d6620251e1c6093e2ffad7c821bc71c379a0df4fee2a23fe0a1d452"},
    {"How To Use EmuCon Files With Emu Loader.rtf", "854c5397f8aaf2de752d8890d333ff398c0ffb8d89f0473321f8e5ff3609a976"},
    {"page_styles.css", "a8b0dda5fd7ced958809255152324a5d3e3205c0b2604fa4383ffb8f30c28224"},
    {"text.gif", "9484020e5675b903b2e75691c47fd4e386e1d8d17b6a2c7328714ba9e8c99b67"},
};
// their folders, removed when nothing is left in them
const char* const kFolders[] = {"console_computer/special_rules", "console_computer"};

QByteArray sha256(const QString& file) {
    QFile f(file);
    QCryptographicHash h(QCryptographicHash::Sha256);
    return f.open(QIODevice::ReadOnly) && h.addData(&f) ? h.result().toHex() : QByteArray();
}

int moveFrom(const QString& docs, const QString& to) {
    int moved = 0;
    for (const Retired& r : kRetired) {
        const QString file = QString::fromLatin1(r.file), from = QDir(docs).filePath(file);
        if (!QFileInfo::exists(from) || sha256(from) != r.sha256) continue;
        const QString target = QDir(to).filePath(file);
        QDir().mkpath(QFileInfo(target).absolutePath());
        // (there already, from an update: the same document)
        if (QFileInfo::exists(target) && !QFile::remove(target)) continue;
        if (QFile::rename(from, target)) ++moved;
    }
    if (moved)
        for (const char* f : kFolders) QDir().rmdir(QDir(docs).filePath(QString::fromLatin1(f)));
    return moved;
}

} // namespace

int moveRetiredDocs(const QString& programDir, const QString& dataDir) {
    const QString own = QDir(programDir).filePath("data_template/docs");
    int moved = moveFrom(own, QDir(UpdateInstall::previousFolder(programDir)).filePath("data_template/docs"));
    if (QFileInfo::exists(QDir(dataDir).filePath("EmuLoader.exe"))) return moved;
    const QString docs = QDir(dataDir).filePath("docs");
    const int n = moveFrom(docs, QDir(UpdateInstall::previousFolder(dataDir)).filePath("docs"));
    if (n) {
        QDirIterator it(own, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString from = it.next(), to = QDir(docs).filePath(QDir(own).relativeFilePath(from));
            if (QFileInfo::exists(to)) continue;
            QDir().mkpath(QFileInfo(to).absolutePath());
            QFile::copy(from, to);
        }
    }
    return moved + n;
}

} // namespace eld
