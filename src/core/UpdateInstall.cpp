#include "UpdateInstall.h"

#include "TextFile.h"
#include "WinIni.h"
#include "ZipArchive.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QPair>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QSettings>
#include <QVector>

#include <algorithm>

#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <cstdio>
#endif

namespace eld {

namespace UpdateInstall {

namespace {

const char* kProgram = "EmuLoader-ReLoaded.exe";


// A move within the folder's drive, never a copy: a running program's file can be moved, and a
// copy would leave it where it was
bool moveFile(const QString& from, const QString& to) {
#ifdef Q_OS_WIN
    return MoveFileExW(reinterpret_cast<const wchar_t*>(QDir::toNativeSeparators(from).utf16()),
                       reinterpret_cast<const wchar_t*>(QDir::toNativeSeparators(to).utf16()), MOVEFILE_WRITE_THROUGH);
#else
    return std::rename(QFile::encodeName(from).constData(), QFile::encodeName(to).constData()) == 0;
#endif
}

bool safeName(const QString& rel) {
    return !rel.isEmpty() && !rel.startsWith('/') && !rel.contains('\\') && !rel.contains(':') &&
           !rel.split('/').contains("..");
}

} // namespace

QString workFolder(const QString& programDir) { return QDir(programDir).filePath("update-download"); }
QString programFile(const QString& programDir) { return QDir(programDir).filePath(QString::fromLatin1(kProgram)); }
QString previousFolder(const QString& programDir) { return QDir(programDir).filePath("previous-version"); }

bool canWrite(const QString& dir) {
    const QString a = QDir(dir).filePath("update-write-check.tmp"), b = a + "2";
    QFile f(a);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write("x");
    f.close();
    const bool moved = moveFile(a, b);
    QFile::remove(a);
    QFile::remove(b);
    return moved;
}

QString verify(const QString& file, qint64 size, const QString& sha256) {
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) return QCoreApplication::translate("eld::UpdateInstall", "the download can't be read");
    if (size > 0 && f.size() != size)
        return QCoreApplication::translate("eld::UpdateInstall", "the download is incomplete (%1 of %2 bytes)").arg(f.size()).arg(size);
    if (sha256.isEmpty()) return {};
    QCryptographicHash h(QCryptographicHash::Sha256);
    if (!h.addData(&f)) return QCoreApplication::translate("eld::UpdateInstall", "the download can't be read");
    if (QString::fromLatin1(h.result().toHex()) != sha256.toLower()) return QCoreApplication::translate("eld::UpdateInstall", "the download is damaged (its checksum doesn't match)");
    return {};
}

bool unpack(const QString& zip, const QString& into, QString* error, const std::function<void(int, int)>& progress) {
    auto fail = [&](const QString& why) {
        if (error) *error = why;
        return false;
    };
    ZipArchive z;
    if (!z.open(zip) || z.isSevenZip()) return fail(QCoreApplication::translate("eld::UpdateInstall", "the download isn't a zip file"));
    const auto entries = z.entries();
    // the folder the program is in ("EmuLoader-ReLoaded/", or the zip's top)
    QString root;
    bool found = false;
    for (const auto& e : entries) {
        const QString name = e.name;
        if (name.compare(kProgram, Qt::CaseInsensitive) == 0 || name.endsWith(QString("/") + kProgram, Qt::CaseInsensitive)) {
            if (!found || name.size() < root.size() + int(qstrlen(kProgram))) root = name.left(name.size() - int(qstrlen(kProgram)));
            found = true;
        }
    }
    if (!found) return fail(QCoreApplication::translate("eld::UpdateInstall", "there's no %1 in the download").arg(kProgram));
    int total = 0, done = 0;
    for (const auto& e : entries)
        if (e.name.startsWith(root, Qt::CaseInsensitive) && !e.name.endsWith('/')) ++total;
    QDir(into).removeRecursively();
    if (!QDir().mkpath(into)) return fail(QCoreApplication::translate("eld::UpdateInstall", "%1 can't be created").arg(QDir::toNativeSeparators(into)));
    for (const auto& e : entries) {
        if (!e.name.startsWith(root, Qt::CaseInsensitive)) continue;
        const QString rel = e.name.mid(root.size());
        if (rel.endsWith('/')) continue;
        if (!safeName(rel)) return fail(QCoreApplication::translate("eld::UpdateInstall", "the download has a file outside its folder (%1)").arg(e.name));
        const QByteArray data = z.read(e.name);
        if (data.size() != e.size) return fail(QCoreApplication::translate("eld::UpdateInstall", "%1 can't be read from the download").arg(e.name));
        const QString to = QDir(into).filePath(rel);
        QDir().mkpath(QFileInfo(to).absolutePath());
        QSaveFile f(to);
        if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit())
            return fail(QCoreApplication::translate("eld::UpdateInstall", "%1 can't be written").arg(QDir::toNativeSeparators(to)));
        if (progress) progress(++done, total);
    }
    return true;
}

bool install(const QString& unpacked, const QString& programDir, const QString& previousDir, const QString& about,
             QString* error) {
    // the files to put in place, relative to unpacked
    QStringList files;
    QDirIterator it(unpacked, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext()) files << QDir(unpacked).relativeFilePath(it.next());
    if (files.isEmpty()) {
        if (error) *error = QCoreApplication::translate("eld::UpdateInstall", "there are no files to install");
        return false;
    }
    if (!QDir(previousDir).removeRecursively() && QFileInfo::exists(previousDir)) {
        if (error) *error = QCoreApplication::translate("eld::UpdateInstall", "%1 can't be emptied").arg(QDir::toNativeSeparators(previousDir));
        return false;
    }
    QDir().mkpath(previousDir);

    QVector<QPair<QString, QString>> movedAside; // (where it was, where it is now)
    QVector<QPair<QString, QString>> placed;     // new files put in place (where they came from, where they are)
    auto undo = [&] {
        for (int i = placed.size() - 1; i >= 0; --i) moveFile(placed[i].second, placed[i].first);
        for (int i = movedAside.size() - 1; i >= 0; --i) moveFile(movedAside[i].second, movedAside[i].first);
    };
    for (const QString& rel : files) {
        const QString target = QDir(programDir).filePath(rel);
        if (QFileInfo::exists(target)) {
            const QString aside = QDir(previousDir).filePath(rel);
            QDir().mkpath(QFileInfo(aside).absolutePath());
            if (!moveFile(target, aside)) {
                undo();
                if (error) *error = QCoreApplication::translate("eld::UpdateInstall", "%1 can't be replaced (is it open in another program?)").arg(QDir::toNativeSeparators(target));
                return false;
            }
            movedAside.append({target, aside});
        }
        QDir().mkpath(QFileInfo(target).absolutePath());
        const QString from = QDir(unpacked).filePath(rel);
        if (!moveFile(from, target)) {
            undo();
            if (error) *error = QCoreApplication::translate("eld::UpdateInstall", "%1 can't be put in place").arg(QDir::toNativeSeparators(target));
            return false;
        }
        placed.append({from, target});
    }
    if (!about.isEmpty()) {
        QFile f(QDir(previousDir).filePath("About this folder.txt"));
        if (f.open(QIODevice::WriteOnly | QIODevice::Text)) f.write(about.toUtf8());
    }
    const QString list = setupFileList(programDir);
    if (QFileInfo::exists(list)) addToFileList(list, files); // (the files are in place: not undone if it fails)
    return true;
}

QString setupFileList(const QString& programDir) {
    return QDir(programDir).filePath("Uninstall EmuLoader ReLoaded - files.txt"); // (the setup's name for it)
}

bool addToFileList(const QString& list, const QStringList& added) {
    QString text;
    readTextFile(list, text);
    QStringList files, dirs;
    QSet<QString> seen; // (Windows' names: any case)
    auto add = [&](QString rel, bool dir) {
        rel = QDir::toNativeSeparators(rel).replace('/', '\\');
        while (rel.endsWith('\\')) rel.chop(1);
        const QString key = rel.toLower() + (dir ? "\\" : "");
        if (rel.isEmpty() || seen.contains(key)) return;
        seen.insert(key);
        (dir ? dirs : files) << rel;
    };
    for (QString line : text.split('\n')) {
        line = line.trimmed();
        if (!line.isEmpty()) add(line, line.endsWith('\\'));
    }
    for (QString rel : added) {
        rel = QDir::fromNativeSeparators(rel);
        add(rel, false);
        for (qsizetype slash = rel.lastIndexOf('/'); slash > 0; slash = rel.lastIndexOf('/', slash - 1))
            add(rel.left(slash), true); // its folders
    }
    std::sort(files.begin(), files.end(), [](const QString& a, const QString& b) { return a.compare(b, Qt::CaseInsensitive) < 0; });
    std::stable_sort(dirs.begin(), dirs.end(), [](const QString& a, const QString& b) {
        const qsizetype da = a.count('\\'), db = b.count('\\');
        return da != db ? da > db : a.compare(b, Qt::CaseInsensitive) < 0;
    });
    QString out;
    for (const QString& f : files) out += f + "\r\n";
    for (const QString& d : dirs) out += d + "\\\r\n";
    QSaveFile f(list);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write("\xFF\xFE", 2);
    f.write(reinterpret_cast<const char*>(out.utf16()), out.size() * 2);
    return f.commit();
}

void refreshSetupEntry(const QString& programDir, const QString& version) {
#ifdef Q_OS_WIN
    QSettings entry("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\EmuLoader-ReLoaded",
                    QSettings::NativeFormat);
    const QString where = entry.value("InstallLocation").toString();
    if (where.isEmpty() || QDir::cleanPath(QDir::fromNativeSeparators(where)).compare(QDir::cleanPath(programDir), Qt::CaseInsensitive) != 0)
        return;
    if (entry.value("DisplayVersion").toString() != version) entry.setValue("DisplayVersion", version);
#else
    Q_UNUSED(programDir);
    Q_UNUSED(version);
#endif
}

void cleanUp(const QString& programDir) {
    const QString work = workFolder(programDir);
    if (QFileInfo::exists(work)) QDir(work).removeRecursively();
}

bool installAppImage(const QString& downloaded, const QString& image, const QString& previousDir, const QString& about, QString* error) {
    auto fail = [error](const char* what, const QString& file) {
        if (error) *error = QCoreApplication::translate("eld::UpdateInstall", what).arg(QDir::toNativeSeparators(file));
        return false;
    };
    const auto run = QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner | QFileDevice::ReadGroup |
                     QFileDevice::ExeGroup | QFileDevice::ReadOther | QFileDevice::ExeOther;
    const QString kept = QDir(previousDir).filePath(QFileInfo(image).fileName());
    if (!QDir().mkpath(previousDir)) return fail(QT_TRANSLATE_NOOP("eld::UpdateInstall", "%1 can't be created"), previousDir);
    QFile::remove(kept);
    if (!QFile::copy(image, kept)) return fail(QT_TRANSLATE_NOOP("eld::UpdateInstall", "%1 can't be written"), kept);
    QFile note(QDir(previousDir).filePath("About this folder.txt"));
    if (note.open(QIODevice::WriteOnly)) note.write(about.toUtf8());
    if (!QFile::setPermissions(downloaded, run) || !moveFile(downloaded, image))
        return fail(QT_TRANSLATE_NOOP("eld::UpdateInstall", "%1 can't be put in place"), image);
    return true;
}

QStringList buildCommands(const QString& programDir) {
    auto quoted = [](QString s) { // for the shell
        static const QRegularExpression plain("^[A-Za-z0-9_./~+-]+$");
        return plain.match(s).hasMatch() ? s : '\'' + s.replace("'", "'\\''") + '\'';
    };
    WinIni built;
    built.load(QDir(programDir).filePath("built-from.ini"));
    const QString folder = built.readString("Source", "Folder").trimmed(), to = built.readString("Source", "To").trimmed();
    const int jobs = built.readInteger("Source", "Jobs", 0);
    QString make = "make install";
    if (jobs > 0) make += " JOBS=" + QString::number(jobs);
    if (!to.isEmpty()) make += " TO=" + quoted(to);
    const QDir source(folder);
    if (!folder.isEmpty() && source.exists("Makefile") && source.exists(".git")) return {"cd " + quoted(folder), "git pull", make};
    // not known, or it isn't there any more: from the beginning
    return {"cd ~", "git clone https://github.com/mc68k/EmuLoader-ReLoaded-Release", "cd EmuLoader-ReLoaded-Release", "make deps", make};
}

} // namespace UpdateInstall

} // namespace eld
