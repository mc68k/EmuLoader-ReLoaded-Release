#include "ZipArchive.h"
#include "SevenZip.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QSet>
#include <cstdio>

extern "C" {
#include "miniz.h"
}

namespace eld {

namespace {
FILE* openFile(const QString& file, bool write) {
#ifdef Q_OS_WIN
    return _wfopen(reinterpret_cast<const wchar_t*>(QDir::toNativeSeparators(file).utf16()), write ? L"wb" : L"rb");
#else
    return fopen(QFile::encodeName(file).constData(), write ? "wb" : "rb");
#endif
}

// The DOS character set (code page 437): the zip format's for names not marked as UTF-8, as the
// older zip programs wrote them (PKZIP, early WinZip, Windows before 11). Its upper half here.
const char16_t kCp437High[] =
    u"\u00C7\u00FC\u00E9\u00E2\u00E4\u00E0\u00E5\u00E7\u00EA\u00EB\u00E8\u00EF\u00EE\u00EC\u00C4\u00C5"
    u"\u00C9\u00E6\u00C6\u00F4\u00F6\u00F2\u00FB\u00F9\u00FF\u00D6\u00DC\u00A2\u00A3\u00A5\u20A7\u0192"
    u"\u00E1\u00ED\u00F3\u00FA\u00F1\u00D1\u00AA\u00BA\u00BF\u2310\u00AC\u00BD\u00BC\u00A1\u00AB\u00BB"
    u"\u2591\u2592\u2593\u2502\u2524\u2561\u2562\u2556\u2555\u2563\u2551\u2557\u255D\u255C\u255B\u2510"
    u"\u2514\u2534\u252C\u251C\u2500\u253C\u255E\u255F\u255A\u2554\u2569\u2566\u2560\u2550\u256C\u2567"
    u"\u2568\u2564\u2565\u2559\u2558\u2552\u2553\u256B\u256A\u2518\u250C\u2588\u2584\u258C\u2590\u2580"
    u"\u03B1\u00DF\u0393\u03C0\u03A3\u03C3\u00B5\u03C4\u03A6\u0398\u03A9\u03B4\u221E\u03C6\u03B5\u2229"
    u"\u2261\u00B1\u2265\u2264\u2320\u2321\u00F7\u2248\u00B0\u2219\u00B7\u221A\u207F\u00B2\u25A0\u00A0";

// A file up to this size is read whole to be added to a zip; a bigger one goes in pieces
constexpr qint64 kInMemory = Q_INT64_C(64) << 20;

quint16 u16(const unsigned char* p) { return quint16(p[0] | p[1] << 8); }
quint32 u32(const unsigned char* p) { return quint32(p[0]) | quint32(p[1]) << 8 | quint32(p[2]) << 16 | quint32(p[3]) << 24; }

// The UTF-8 copy of an entry's name that some zip programs add beside the old one (Info-ZIP's
// Unicode Path, extra field 0x7075), if it's there and still matches the name (its CRC-32)
QString unicodePath(mz_zip_archive* za, const mz_zip_archive_file_stat& st, const QByteArray& raw) {
    if (!za->m_pRead) return {};
    const mz_uint64 at = za->m_central_directory_file_ofs + st.m_central_dir_ofs;
    unsigned char head[46];
    if (za->m_pRead(za->m_pIO_opaque, at, head, sizeof head) != sizeof head || u32(head) != 0x02014b50) return {};
    const quint16 nameLen = u16(head + 28), extraLen = u16(head + 30);
    if (!extraLen) return {};
    QByteArray extra(extraLen, Qt::Uninitialized);
    if (za->m_pRead(za->m_pIO_opaque, at + sizeof head + nameLen, extra.data(), extraLen) != extraLen) return {};
    const auto* e = reinterpret_cast<const unsigned char*>(extra.constData());
    for (int i = 0; i + 4 <= extraLen;) {
        const quint16 id = u16(e + i), size = u16(e + i + 2);
        if (i + 4 + size > extraLen) break;
        if (id == 0x7075 && size >= 5 && e[i + 4] == 1 &&
            u32(e + i + 5) == quint32(mz_crc32(MZ_CRC32_INIT, reinterpret_cast<const unsigned char*>(raw.constData()), size_t(raw.size()))))
            return QString::fromUtf8(reinterpret_cast<const char*>(e + i + 9), size - 5);
        i += 4 + size;
    }
    return {};
}

// A zip entry's name: as UTF-8 when the zip marks it so (general purpose flag bit 11) or it's plain
// ASCII (the same either way); else the UTF-8 copy the entry carries, if any; else in the DOS
// character set. ("\" made "/".)
QString entryName(mz_zip_archive* za, const mz_zip_archive_file_stat& st) {
    const QByteArray raw(st.m_filename);
    QString name;
    bool ascii = true;
    for (char c : raw) ascii = ascii && uchar(c) < 0x80;
    if (ascii || (st.m_bit_flag & (1u << 11))) name = QString::fromUtf8(raw);
    else {
        name = unicodePath(za, st, raw);
        if (name.isEmpty()) {
            name.reserve(raw.size());
            for (char c : raw) name += uchar(c) < 0x80 ? QChar(uchar(c)) : QChar(kCp437High[uchar(c) - 0x80]);
        }
    }
    return name.replace('\\', '/');
}
} // namespace

struct ZipArchive::Impl {
    mz_zip_archive za{};
    FILE* fp = nullptr;
    bool open = false;
    std::unique_ptr<SevenZip> sz; // a .7z
};

bool ZipArchive::sevenZipName(const QString& file) { return file.endsWith(QLatin1String(".7z"), Qt::CaseInsensitive); }
bool ZipArchive::isSevenZip() const { return d_->sz != nullptr; }
bool ZipArchive::slow() const {
    QMutexLocker lock(&mutex_);
    return d_->sz && d_->sz->slow();
}

ZipArchive::ZipArchive() : d_(new Impl) {}
ZipArchive::~ZipArchive() { close(); }

bool ZipArchive::isOpen() const { return d_->open; }

bool ZipArchive::open(const QString& file) {
    close();
    QMutexLocker lock(&mutex_);
    if (sevenZipName(file)) {
        auto sz = std::make_unique<SevenZip>();
        if (!sz->open(file)) return false;
        const auto& es = sz->entries();
        index_.reserve(es.size());
        for (int i = 0; i < es.size(); ++i)
            if (!es[i].dir) index_.insert(es[i].name.toLower(), unsigned(i));
        d_->sz = std::move(sz);
        d_->open = true;
        file_ = file;
        return true;
    }
    d_->fp = openFile(file, false);
    if (!d_->fp) return false;
    d_->za = mz_zip_archive{};
    if (!mz_zip_reader_init_cfile(&d_->za, d_->fp, 0, 0)) {
        fclose(d_->fp);
        d_->fp = nullptr;
        return false;
    }
    d_->open = true;
    file_ = file;
    const mz_uint n = mz_zip_reader_get_num_files(&d_->za);
    index_.reserve(n);
    for (mz_uint i = 0; i < n; ++i) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&d_->za, i, &st)) continue;
        index_.insert(entryName(&d_->za, st).toLower(), i);
    }
    return true;
}

void ZipArchive::close() {
    QMutexLocker lock(&mutex_);
    if (d_->open && !d_->sz) mz_zip_reader_end(&d_->za);
    d_->sz.reset();
    if (d_->fp) fclose(d_->fp);
    d_->fp = nullptr;
    d_->open = false;
    index_.clear();
    file_.clear();
}

QByteArray ZipArchive::read(const QString& name, const std::function<bool()>& keepGoing) const {
    QMutexLocker lock(&mutex_);
    if (keepGoing && !keepGoing()) return {}; // (not wanted any more, while waiting its turn)
    auto it = index_.find(name.toLower());
    if (!d_->open || it == index_.end()) return {};
    if (d_->sz) return d_->sz->read(int(*it), keepGoing); // (nothing over SevenZip::kMaxLoad either)
    // nothing shown as a picture, an icon or a document is this big: not loaded (a file of any
    // size is copied out by extractZip, in pieces)
    mz_zip_archive_file_stat st;
    if (!mz_zip_reader_file_stat(&d_->za, *it, &st) || st.m_uncomp_size > mz_uint64(SevenZip::kMaxLoad)) return {};
    size_t size = 0;
    void* p = mz_zip_reader_extract_to_heap(&d_->za, *it, &size, 0);
    if (!p) return {};
    QByteArray out(static_cast<const char*>(p), qsizetype(size));
    mz_free(p);
    return out;
}

qint64 ZipArchive::size(const QString& name) const {
    QMutexLocker lock(&mutex_);
    auto it = index_.find(name.toLower());
    if (!d_->open || it == index_.end()) return -1;
    if (d_->sz) return d_->sz->entries()[int(*it)].size;
    mz_zip_archive_file_stat st;
    return mz_zip_reader_file_stat(&d_->za, *it, &st) ? qint64(st.m_uncomp_size) : -1;
}

bool ZipArchive::tooLarge(const QString& name) const { return size(name) > SevenZip::kMaxLoad; }

QVector<ZipArchive::Entry> ZipArchive::entries() const {
    QMutexLocker lock(&mutex_);
    QVector<Entry> out;
    if (!d_->open) return out;
    if (d_->sz) {
        for (const SevenZip::Entry& s : d_->sz->entries())
            if (!s.dir) out << Entry{s.name, s.size, s.modified.toLocalTime()};
        return out;
    }
    const mz_uint n = mz_zip_reader_get_num_files(&d_->za);
    out.reserve(int(n));
    for (mz_uint i = 0; i < n; ++i) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&d_->za, i, &st) || st.m_is_directory) continue;
        Entry e;
        e.name = entryName(&d_->za, st);
        e.size = qint64(st.m_uncomp_size);
        e.modified = QDateTime::fromSecsSinceEpoch(qint64(st.m_time));
        out << e;
    }
    return out;
}

QByteArray ZipArchive::readHead(const QString& name, int bytes) const {
    QMutexLocker lock(&mutex_);
    auto it = index_.find(name.toLower());
    if (!d_->open || it == index_.end() || bytes <= 0) return {};
    if (d_->sz) return d_->sz->readHead(int(*it), bytes);
    mz_zip_reader_extract_iter_state* st = mz_zip_reader_extract_iter_new(&d_->za, *it, 0);
    if (!st) return {};
    QByteArray out(bytes, '\0');
    size_t got = mz_zip_reader_extract_iter_read(st, out.data(), size_t(bytes));
    mz_zip_reader_extract_iter_free(st);
    out.truncate(int(got));
    return out;
}

// ---------------------------------------------------------------- the zips kept open

namespace {
struct OpenZip {
    std::shared_ptr<ZipArchive> zip;
    qint64 size = 0;
    QDateTime modified;
};
QMutex& sharedMutex() {
    static QMutex m;
    return m;
}
QHash<QString, OpenZip>& sharedZips() {
    static QHash<QString, OpenZip> h;
    return h;
}
} // namespace

std::shared_ptr<ZipArchive> ZipArchive::shared(const QString& file) {
    const QFileInfo fi(file);
    const QString key = fi.absoluteFilePath();
    QMutexLocker lock(&sharedMutex());
    auto& zips = sharedZips();
    auto it = zips.find(key);
    if (it != zips.end() && it->size == fi.size() && it->modified == fi.lastModified()) return it->zip;
    auto z = std::make_shared<ZipArchive>();
    if (!z->open(key)) {
        zips.remove(key);
        return {};
    }
    zips.insert(key, {z, fi.size(), fi.lastModified()});
    return z;
}

void ZipArchive::release(const QString& file) {
    QMutexLocker lock(&sharedMutex());
    if (file.isEmpty()) sharedZips().clear();
    else sharedZips().remove(QFileInfo(file).absoluteFilePath());
}

// ---------------------------------------------------------------- Zip Images / Unzip Images

namespace {
// The new zip in place of the old one, once it's checked (the old one kept until then)
QString replaceZip(const QString& zip, const QString& tmp, int expected) {
    ZipArchive::release(zip); // not held open by the image panels
    ZipArchive check;
    if (!check.open(tmp) || check.entries().size() < expected) {
        check.close();
        QFile::remove(tmp);
        return QStringLiteral("the new zip file is damaged");
    }
    check.close();
    if (!QFileInfo::exists(zip)) {
        if (QFile::rename(tmp, zip)) return {};
        QFile::remove(tmp);
        return QStringLiteral("can't write ") + zip;
    }
    const QString bak = zip + ".old";
    QFile::remove(bak);
    if (!QFile::rename(zip, bak)) {
        QFile::remove(tmp);
        return QStringLiteral("the zip file is in use");
    }
    if (!QFile::rename(tmp, zip)) {
        QFile::rename(bak, zip);
        QFile::remove(tmp);
        return QStringLiteral("can't replace the zip file");
    }
    QFile::remove(bak);
    return {};
}
} // namespace

QString addToZip(const QString& zip, const QVector<ZipAdd>& files, bool replace, const std::function<bool(int, int)>& progress,
                 QStringList* added) {
    QSet<QString> adding;
    for (const ZipAdd& a : files) adding.insert(a.name.toLower());
    mz_zip_archive in{};
    FILE* fin = nullptr;
    const bool haveOld = QFileInfo::exists(zip);
    if (haveOld) {
        fin = openFile(zip, false);
        if (!fin || !mz_zip_reader_init_cfile(&in, fin, 0, 0)) {
            if (fin) fclose(fin);
            return QStringLiteral("can't read ") + zip;
        }
    }
    const mz_uint n = haveOld ? mz_zip_reader_get_num_files(&in) : 0;
    qint64 bytes = haveOld ? QFileInfo(zip).size() : 0;
    for (const ZipAdd& a : files) bytes += QFileInfo(a.file).size();
    const bool zip64 = int(n) + files.size() > 60000 || bytes > Q_INT64_C(3800000000);
    const QString tmp = zip + ".new";
    QFile::remove(tmp);
    FILE* fout = openFile(tmp, true);
    mz_zip_archive out{};
    QString error;
    int expected = 0;
    QSet<QString> inZip;
    const int total = int(n) + files.size();
    auto run = [&]() -> bool {
        if (!fout || !mz_zip_writer_init_cfile(&out, fout, zip64 ? MZ_ZIP_FLAG_WRITE_ZIP64 : 0)) {
            error = QStringLiteral("can't write ") + tmp;
            return false;
        }
        for (mz_uint i = 0; i < n; ++i) { // the zip's own files
            if (progress && i % 200 == 0 && !progress(int(i), total)) { error = QStringLiteral("canceled"); return false; }
            mz_zip_archive_file_stat st;
            if (!mz_zip_reader_file_stat(&in, i, &st)) { error = QStringLiteral("damaged zip file"); return false; }
            const QString key = entryName(&in, st).toLower();
            if (replace && adding.contains(key)) continue;
            if (!mz_zip_writer_add_from_zip_reader(&out, &in, i)) { error = QStringLiteral("can't copy ") + key; return false; }
            inZip.insert(key);
            if (!st.m_is_directory) ++expected;
        }
        for (int i = 0; i < files.size(); ++i) {
            if (progress && i % 20 == 0 && !progress(int(n) + i, total)) { error = QStringLiteral("canceled"); return false; }
            const ZipAdd& a = files[i];
            const QString key = a.name.toLower();
            if (inZip.contains(key)) continue; // the zip's own stays (or added twice)
            MZ_TIME_T t = QFileInfo(a.file).lastModified().toSecsSinceEpoch();
            const QByteArray name = a.name.toUtf8();
            const qint64 size = QFileInfo(a.file).size();
            bool ok;
            if (size > kInMemory) { // a big file: read from the disk as it's written, never held whole
                FILE* f = openFile(a.file, false);
                if (!f) { error = QStringLiteral("can't read ") + a.file; return false; }
                ok = mz_zip_writer_add_cfile(&out, name.constData(), f, mz_uint64(size), &t, nullptr, 0, 0, nullptr, 0, nullptr, 0);
                fclose(f);
            } else {
                QFile f(a.file);
                if (!f.open(QFile::ReadOnly)) { error = QStringLiteral("can't read ") + a.file; return false; }
                const QByteArray data = f.readAll();
                ok = mz_zip_writer_add_mem_ex_v2(&out, name.constData(), data.constData(), size_t(data.size()), nullptr, 0, 0, 0, 0, &t,
                                                 nullptr, 0, nullptr, 0);
            }
            if (!ok) {
                error = QStringLiteral("can't add ") + a.name;
                return false;
            }
            inZip.insert(key);
            ++expected;
            if (added) *added << a.file;
        }
        if (!mz_zip_writer_finalize_archive(&out)) { error = QStringLiteral("can't finish ") + tmp; return false; }
        return true;
    };
    bool ok = run();
    mz_zip_writer_end(&out);
    if (fout) fclose(fout);
    if (haveOld) {
        mz_zip_reader_end(&in);
        fclose(fin);
    }
    if (!ok) {
        QFile::remove(tmp);
        if (added) added->clear();
        return error;
    }
    const QString r = replaceZip(zip, tmp, expected);
    if (!r.isEmpty() && added) added->clear();
    return r;
}

QString flatName(const QString& entry) {
    QString n = entry;
    for (QChar& c : n)
        if (c == '/' || c == '\\' || c == ':') c = ' ';
    n = n.trimmed();
    return n.isEmpty() || n == "." || n == ".." ? QStringLiteral("_") : n;
}

QString extractZip(const QString& zip, const QString& folder, bool replace, const std::function<bool(int, int)>& progress,
                   QStringList* written) {
    if (ZipArchive::sevenZipName(zip)) { // a .7z: each block decompressed once
        SevenZip in;
        if (!in.open(zip)) return QStringLiteral("can't read ") + zip;
        const QDir root(folder);
        const int n = in.entries().size();
        QString error;
        int done = 0;
        QFile f;           // the file being written (a big one comes in pieces)
        bool skip = false; // this one isn't written (it's there already, or outside the folder)
        bool begun = false;
        const bool ok = in.forEachPiece([&](int i, const char* p, qint64 count, bool last) {
            const SevenZip::Entry& e = in.entries()[i];
            if (!begun) { // the file's first piece
                begun = true;
                if (progress && done++ % 20 == 0 && !progress(done, n)) {
                    error = QStringLiteral("canceled");
                    return false;
                }
                const QString to = QDir::cleanPath(root.filePath(e.name));
                skip = !to.startsWith(QDir::cleanPath(root.absolutePath()) + "/") // no "../" out of the folder
                       || (QFileInfo::exists(to) && !replace);
                if (!skip) {
                    QDir().mkpath(QFileInfo(to).absolutePath());
                    f.setFileName(to);
                    if (!f.open(QFile::WriteOnly)) {
                        error = QStringLiteral("can't write ") + to;
                        return false;
                    }
                }
            }
            if (!skip && count > 0 && f.write(p, count) != count) {
                error = QStringLiteral("can't write ") + f.fileName();
                f.close();
                f.remove(); // (not left half written)
                return false;
            }
            if (!last) return true;
            begun = false;
            if (skip) return true;
            f.close();
            if (e.modified.isValid() && f.open(QFile::ReadWrite)) {
                f.setFileTime(e.modified, QFileDevice::FileModificationTime);
                f.close();
            }
            if (written) *written << f.fileName();
            return true;
        });
        if (f.isOpen()) { // stopped or failed part way through a file: not left half written
            f.close();
            f.remove();
        }
        if (!ok && error.isEmpty()) error = in.error().isEmpty() ? QStringLiteral("can't read ") + zip : in.error();
        return error;
    }
    mz_zip_archive in{};
    FILE* fin = openFile(zip, false);
    if (!fin || !mz_zip_reader_init_cfile(&in, fin, 0, 0)) {
        if (fin) fclose(fin);
        return QStringLiteral("can't read ") + zip;
    }
    QString error;
    const mz_uint n = mz_zip_reader_get_num_files(&in);
    const QDir root(folder);
    for (mz_uint i = 0; i < n; ++i) {
        if (progress && i % 20 == 0 && !progress(int(i), int(n))) { error = QStringLiteral("canceled"); break; }
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&in, i, &st) || st.m_is_directory) continue;
        const QString name = entryName(&in, st);
        const QString to = QDir::cleanPath(root.filePath(name));
        if (!to.startsWith(QDir::cleanPath(root.absolutePath()) + "/")) continue; // no "../" out of the folder
        if (QFileInfo::exists(to) && !replace) continue;
        QDir().mkpath(QFileInfo(to).absolutePath());
        FILE* f = openFile(to, true);
        if (!f) { error = QStringLiteral("can't write ") + to; break; }
        const bool ok = mz_zip_reader_extract_to_cfile(&in, i, f, 0);
        fclose(f);
        if (!ok) { error = QStringLiteral("can't extract ") + name; QFile::remove(to); break; }
        QFile(to).setFileTime(QDateTime::fromSecsSinceEpoch(qint64(st.m_time)), QFileDevice::FileModificationTime);
        if (written) *written << to;
    }
    mz_zip_reader_end(&in);
    fclose(fin);
    return error;
}

// ---------------------------------------------------------------- ZipEditor

void ZipEditor::remove(const QString& entry) {
    renamed_.remove(entry.toLower());
    removed_.insert(entry.toLower(), entry);
}

void ZipEditor::rename(const QString& entry, const QString& to) {
    if (to == entry) renamed_.remove(entry.toLower());
    else renamed_.insert(entry.toLower(), {entry, to});
}

void ZipEditor::undo(const QString& entry) {
    removed_.remove(entry.toLower());
    renamed_.remove(entry.toLower());
}

QString ZipEditor::renamedTo(const QString& entry) const {
    auto it = renamed_.find(entry.toLower());
    return it == renamed_.end() ? QString() : it->second;
}

QString ZipEditor::apply(const QString& removedDir, QStringList* extracted, const std::function<bool(int, int)>& progress) {
    if (!changes()) return {};
    mz_zip_archive in{};
    FILE* fin = openFile(zip_, false);
    if (!fin) return QStringLiteral("can't open the zip file");
    if (!mz_zip_reader_init_cfile(&in, fin, 0, 0)) {
        fclose(fin);
        return QStringLiteral("not a zip file");
    }
    const QString tmp = zip_ + ".new";
    QFile::remove(tmp);
    FILE* fout = nullptr;
    mz_zip_archive out{};
    bool writing = false;
    QString error;
    int kept = 0;
    const mz_uint n = mz_zip_reader_get_num_files(&in);
    auto fail = [&](const QString& e) {
        error = e;
        return false;
    };
    auto run = [&]() -> bool {
        // the removed files first, so they're safe before anything changes
        if (!removed_.isEmpty()) {
            if (!QDir().mkpath(removedDir)) return fail(QStringLiteral("can't create ") + removedDir);
            for (mz_uint i = 0; i < n; ++i) {
                mz_zip_archive_file_stat st;
                if (!mz_zip_reader_file_stat(&in, i, &st) || st.m_is_directory) continue;
                QString name = entryName(&in, st);
                if (!removed_.contains(name.toLower())) continue;
                QString to = QDir(removedDir).filePath(flatName(name));
                FILE* f = openFile(to, true);
                if (!f) return fail(QStringLiteral("can't write ") + to);
                bool ok = mz_zip_reader_extract_to_cfile(&in, i, f, 0);
                fclose(f);
                if (!ok) return fail(QStringLiteral("can't extract ") + name);
                if (extracted) *extracted << to;
            }
        }
        fout = openFile(tmp, true);
        if (!fout) return fail(QStringLiteral("can't write ") + tmp);
        // a big zip stays a ZIP64 one (files copied as they are can't make the switch on the way)
        const bool zip64 = n > 60000 || QFileInfo(zip_).size() > Q_INT64_C(3800000000);
        if (!mz_zip_writer_init_cfile(&out, fout, zip64 ? MZ_ZIP_FLAG_WRITE_ZIP64 : 0)) return fail(QStringLiteral("can't write ") + tmp);
        writing = true;
        for (mz_uint i = 0; i < n; ++i) {
            if (progress && i % 200 == 0 && !progress(int(i), int(n))) return fail(QStringLiteral("canceled"));
            mz_zip_archive_file_stat st;
            if (!mz_zip_reader_file_stat(&in, i, &st)) return fail(QStringLiteral("damaged zip file"));
            QString name = entryName(&in, st);
            const QString key = name.toLower();
            if (removed_.contains(key)) continue;
            auto rn = renamed_.find(key);
            if (rn == renamed_.end()) {
                if (!mz_zip_writer_add_from_zip_reader(&out, &in, i)) return fail(QStringLiteral("can't copy ") + name);
            } else {
                const QByteArray to = rn->second.toUtf8();
                MZ_TIME_T t = st.m_time;
                const mz_uint level = st.m_method == 0 ? 0 : MZ_DEFAULT_LEVEL;
                bool ok;
                if (st.m_uncomp_size > mz_uint64(kInMemory)) { // a big file: by way of a file beside the zip, never held whole
                    const QString part = zip_ + ".part";
                    QFile::remove(part);
                    FILE* f = openFile(part, true);
                    if (!f) return fail(QStringLiteral("can't write ") + part);
                    ok = mz_zip_reader_extract_to_cfile(&in, i, f, 0);
                    fclose(f);
                    f = ok ? openFile(part, false) : nullptr;
                    if (!f) {
                        QFile::remove(part);
                        return fail(QStringLiteral("can't extract ") + name);
                    }
                    ok = mz_zip_writer_add_cfile(&out, to.constData(), f, st.m_uncomp_size, &t, nullptr, 0, level, nullptr, 0, nullptr, 0);
                    fclose(f);
                    QFile::remove(part);
                } else {
                    size_t size = 0;
                    void* p = mz_zip_reader_extract_to_heap(&in, i, &size, 0);
                    if (!p) return fail(QStringLiteral("can't extract ") + name);
                    ok = mz_zip_writer_add_mem_ex_v2(&out, to.constData(), p, size, nullptr, 0, level, 0, 0, &t, nullptr, 0, nullptr, 0);
                    mz_free(p);
                }
                if (!ok) return fail(QStringLiteral("can't add ") + rn->second);
            }
            if (!st.m_is_directory) ++kept;
        }
        if (!mz_zip_writer_finalize_archive(&out)) return fail(QStringLiteral("can't finish ") + tmp);
        return true;
    };
    bool ok = run();
    if (writing) mz_zip_writer_end(&out);
    if (fout) fclose(fout);
    mz_zip_reader_end(&in);
    fclose(fin);
    if (ok) { // the new zip is checked before it takes the old one's place
        ZipArchive check;
        if (!check.open(tmp) || check.entries().size() < kept) ok = fail(QStringLiteral("the new zip file is damaged"));
        check.close();
    }
    if (!ok) {
        QFile::remove(tmp);
        return error;
    }
    ZipArchive::release(zip_); // not held open by the image panels
    const QString bak = zip_ + ".old";
    QFile::remove(bak);
    if (!QFile::rename(zip_, bak)) {
        QFile::remove(tmp);
        return QStringLiteral("the zip file is in use");
    }
    if (!QFile::rename(tmp, zip_)) {
        QFile::rename(bak, zip_);
        QFile::remove(tmp);
        return QStringLiteral("can't replace the zip file");
    }
    QFile::remove(bak);
    if (!kept) QFile::remove(zip_); // nothing left in it
    removed_.clear();
    renamed_.clear();
    return {};
}

} // namespace eld
