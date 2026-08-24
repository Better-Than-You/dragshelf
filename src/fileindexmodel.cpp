#include "fileindexmodel.h"

#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QPointer>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThreadPool>

#include <algorithm>

using namespace Qt::Literals::StringLiterals;

namespace {

constexpr int BatchSize = 2048;
constexpr int MaxNameLen = 40;
constexpr int MaxDisplayLen = 65;

QString cacheFilePath()
{
    return QDir::homePath() + u"/.cache/fuzzel_file_idx"_s;
}

// Exclude rules live in the caelestia config tree (easy to edit alongside
// the rest of the desktop config); falls back to the legacy path used by
// the bash prototype. TODO: fold into shell.json later.
QString excludeFilePath()
{
    const QString relative = u"/caelestia/file_search/excluded_dirs.txt"_s;
    const QString xdg = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (!xdg.isEmpty() && QFileInfo::exists(xdg + relative))
        return xdg + relative;
    const QString defaultConfig = QDir::homePath() + u"/.config"_s + relative;
    if (QFileInfo::exists(defaultConfig))
        return defaultConfig;
    return QDir::homePath() + u"/.local/bin/file_search/excluded_dirs.txt"_s;
}

// Same parsing rules as the bash scripts: trim whitespace, skip blank lines
// and '#' comments; entries are passed to fd as raw --exclude globs.
QStringList parseExcludePatterns()
{
    QStringList patterns;
    QFile file(excludeFilePath());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return patterns;
    while (!file.atEnd()) {
        const QByteArray line = file.readLine().trimmed();
        if (line.isEmpty() || line.startsWith('#'))
            continue;
        patterns.append(QString::fromUtf8(line));
    }
    return patterns;
}

// Faithful C++ port of the awk formatter in file_search.sh:
//  - "~" prefix for paths under $HOME
//  - name components longer than 40 chars keep their extension ("stem...ext")
//  - display paths longer than 65 chars collapse middle directories
QString formatDisplayPath(const QString &fullPath, const QString &home)
{
    QString display = fullPath.startsWith(home) ? u"~" + fullPath.mid(home.size()) : fullPath;

    const QStringList parts = display.split(u'/', Qt::KeepEmptyParts);
    QStringList truncated;
    truncated.reserve(parts.size());
    for (const QString &part : parts) {
        if (part.size() <= MaxNameLen) {
            truncated.append(part);
            continue;
        }
        const qsizetype dot = part.lastIndexOf(u'.');
        if (dot > 0 && dot < part.size() - 1) {
            const QString ext = part.mid(dot);
            const qsizetype avail = MaxNameLen - ext.size() - 3;
            const QString shortPart = avail > 1 ? part.left(avail) + u"..." + ext
                                                : part.left(MaxNameLen - 3) + u"...";
            truncated.append(shortPart);
        } else {
            truncated.append(part.left(MaxNameLen - 3) + u"...");
        }
    }

    QString joined = truncated.join(u'/');
    if (joined.size() > MaxDisplayLen) {
        const int n = truncated.size();
        if (n >= 4)
            joined = truncated[0] + u"/.../" + truncated[n - 2] + u'/' + truncated[n - 1];
        else if (n == 3)
            joined = truncated[0] + u"/.../" + truncated[2];
    }
    return joined;
}

// Greedy subsequence matcher with fzf-style scoring bonuses:
// consecutive runs, matches after path separators, start-of-string hits.
// Case-insensitive via per-character folding; zero allocations.
bool fuzzyMatch(const QString &patternLower, const QString &text, int *scoreOut)
{
    const int plen = patternLower.size();
    const int tlen = text.size();
    if (plen == 0) {
        if (scoreOut)
            *scoreOut = 0;
        return true;
    }
    if (plen > tlen)
        return false;

    int score = 0;
    int searchFrom = 0;
    int streak = 0;

    for (int pi = 0; pi < plen; ++pi) {
        const QChar pc = patternLower.at(pi);

        int found = -1;
        for (int t = searchFrom; t < tlen; ++t) {
            if (text.at(t).toLower() == pc) {
                found = t;
                break;
            }
        }
        if (found < 0)
            return false;

        int delta = 0;
        if (found == searchFrom) {
            ++streak;
            delta += 4 + 2 * qMin(streak, 5);
        } else {
            delta -= qMin(found - searchFrom, 10);
            streak = 0;
        }

        if (found == 0) {
            delta += 16;
        } else {
            switch (text.at(found - 1).unicode()) {
            case u'/': delta += 12; break;
            case u'.': [[fallthrough]];
            case u'-': [[fallthrough]];
            case u'_': [[fallthrough]];
            case u' ': delta += 8; break;
            default: break;
            }
        }

        score += delta;
        searchFrom = found + 1;
    }

    if (scoreOut)
        *scoreOut = score - text.size() / 128; // mild preference for shorter paths
    return true;
}

void showToast(const QString &kind, const QString &message)
{
    const QString caelestia = QStandardPaths::findExecutable(u"caelestia"_s);
    if (caelestia.isEmpty())
        return;
    const QString icon = kind == u"success"_s ? u"check_circle"_s : u"error"_s;
    QProcess::startDetached(caelestia,
                            {u"shell"_s, u"toaster"_s, kind, u"System"_s, message, icon});
}

} // namespace

FileIndexModel::FileIndexModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

// Defined out of line: unique_ptr<QSaveFile> members need the complete type.
FileIndexModel::~FileIndexModel()
{
    if (m_fdProc) {
        m_fdProc->disconnect(this);
        m_fdProc->kill();
        m_fdProc->waitForFinished(1000);
    }
}

int FileIndexModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_rows.size());
}

QVariant FileIndexModel::data(const QModelIndex &index, int role) const
{
    const Entry *entry = entryPtr(index.row());
    if (!entry)
        return {};
    switch (role) {
    case DisplayRole:  return entry->display;
    case FullPathRole: return entry->path;
    case FileUrlRole:  return QUrl::fromLocalFile(entry->path);
    case FileNameRole: {
        // Directories carry a trailing slash — strip it so they get a
        // proper name too ("~/a/Games/" -> "Games").
        QString p = entry->path;
        while (p.size() > 1 && p.endsWith(u'/'))
            p.chop(1);
        return p.mid(p.lastIndexOf(u'/') + 1);
    }
    }
    return {};
}

QHash<int, QByteArray> FileIndexModel::roleNames() const
{
    return {
        {DisplayRole, "display"},
        {FullPathRole, "fullPath"},
        {FileUrlRole, "fileUrl"},
        {FileNameRole, "fileName"},
    };
}

int FileIndexModel::totalCount() const
{
    return m_frozen && m_entries ? int(m_entries->size()) : int(m_staging.size());
}

const FileIndexModel::Entry *FileIndexModel::entryPtr(int row) const
{
    if (row < 0 || row >= int(m_rows.size()))
        return nullptr;
    const int idx = m_rows[size_t(row)];
    if (idx < 0 || idx >= totalCount())
        return nullptr;
    return m_frozen ? &(*m_entries)[size_t(idx)] : &m_staging[size_t(idx)];
}

void FileIndexModel::start()
{
    if (m_started)
        return;
    m_started = true;
    if (QFileInfo::exists(cacheFilePath()))
        loadFromCache();
    else
        rebuild();
}

void FileIndexModel::setFilter(const QString &text)
{
    m_filter = text;
    // Filtering needs a frozen snapshot; defer until the build finishes.
    if (!m_frozen)
        return;
    if (m_filterApplied && text == m_appliedFilter)
        return;
    applyFilter();
}

void FileIndexModel::refresh()
{
    QFile::remove(cacheFilePath());
    rebuild();
}

void FileIndexModel::loadFromCache()
{
    const quint64 gen = ++m_generation;

    QThreadPool::globalInstance()->start([this, gen] {
        QFile file(cacheFilePath());
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            // Cache vanished between the exists() check and open: rebuild.
            QMetaObject::invokeMethod(this, [this] { rebuild(); }, Qt::QueuedConnection);
            return;
        }

        const QString home = QDir::homePath();
        QSet<QString> seen;
        std::vector<Entry> staged;
        staged.reserve(1u << 16);
        while (!file.atEnd()) {
            QByteArray raw = file.readLine();
            while (!raw.isEmpty() && (raw.endsWith('\n') || raw.endsWith('\r')))
                raw.chop(1);
            if (raw.isEmpty())
                continue;
            const QString line = QString::fromUtf8(raw);
            // Legacy caches store "display\tfull"; we only keep the full path.
            const qsizetype tab = line.indexOf(u'\t');
            const QString path = tab >= 0 ? line.mid(tab + 1) : line;
            if (path.isEmpty() || seen.contains(path))
                continue;
            seen.insert(path);
            staged.push_back({path, formatDisplayPath(path, home)});
        }
        std::sort(staged.begin(), staged.end(),
                  [](const Entry &a, const Entry &b) { return a.path < b.path; });

        for (size_t off = 0; off < staged.size(); off += BatchSize) {
            if (gen != m_generation.load())
                return;
            const size_t end = qMin(off + size_t(BatchSize), staged.size());
            QVector<Entry> batch;
            batch.reserve(int(end - off));
            for (size_t i = off; i < end; ++i)
                batch.append(staged[i]);
            QMetaObject::invokeMethod(
                this, [this, gen, batch] { insertEntries(gen, batch); },
                Qt::QueuedConnection);
        }
        QMetaObject::invokeMethod(this, [this, gen] { finishBuild(gen); }, Qt::QueuedConnection);
    });
}

void FileIndexModel::rebuild()
{
    const quint64 gen = ++m_generation;

    resetRows();
    m_staging.clear();
    m_entries.reset();
    m_frozen = false;
    m_filterApplied = false;
    if (m_ready) {
        m_ready = false;
        emit readyChanged();
    }
    setRebuilding(true);

    const QString fd = QStandardPaths::findExecutable(u"fd"_s);
    if (fd.isEmpty()) {
        setRebuilding(false);
        emit errorOccurred(u"fd not found — install with: sudo pacman -S fd"_s);
        return;
    }

    QStringList args;
    const QStringList excludes = parseExcludePatterns();
    for (const QString &pattern : excludes)
        args << u"--exclude"_s << pattern;
    args << u"--type"_s << u"f"_s << u"--type"_s << u"d"_s << u"."_s << QDir::homePath();

    m_fdProc = new QProcess(this);
    m_fdProc->setProgram(fd);
    m_fdProc->setArguments(args);

    m_cacheWriter = std::make_unique<QSaveFile>(cacheFilePath());
    if (!m_cacheWriter->open(QIODevice::WriteOnly | QIODevice::Text))
        m_cacheWriter.reset();
    m_seen = std::make_unique<QSet<QString>>();
    m_fdBuf.clear();

    connect(m_fdProc, &QProcess::readyRead, this, [this] { drainFd(); });
    connect(m_fdProc, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            emit errorOccurred(u"failed to launch fd"_s);
    });
    connect(m_fdProc, &QProcess::finished, this,
            [this, gen](int code, QProcess::ExitStatus status) {
                if (!m_fdBuf.isEmpty()) { // trailing line without newline
                    consumeFdLine(m_fdBuf);
                    m_fdBuf.clear();
                }
                flushBatchBuffer();

                const bool ok = status == QProcess::NormalExit && code == 0;
                if (m_cacheWriter) {
                    if (ok)
                        m_cacheWriter->commit();
                    else
                        m_cacheWriter->cancelWriting();
                    m_cacheWriter.reset();
                }
                m_seen.reset();
                if (m_fdProc) {
                    m_fdProc->deleteLater();
                    m_fdProc = nullptr;
                }
                setRebuilding(false);
                if (!ok)
                    emit errorOccurred(u"fd exited abnormally (%1)"_s.arg(code));
                finishBuild(gen); // freeze whatever made it through
            });

    m_fdProc->start();
}

void FileIndexModel::drainFd()
{
    if (!m_fdProc)
        return;
    m_fdBuf += m_fdProc->readAll();
    forever {
        const qsizetype nl = m_fdBuf.indexOf('\n');
        if (nl < 0)
            break;
        const QByteArray line = m_fdBuf.left(nl);
        m_fdBuf.remove(0, nl + 1);
        consumeFdLine(line);
    }
}

void FileIndexModel::consumeFdLine(QByteArray raw)
{
    if (raw.endsWith('\r'))
        raw.chop(1);
    if (raw.isEmpty() || !m_seen)
        return;
    const QString path = QString::fromUtf8(raw);
    if (m_seen->contains(path))
        return;
    m_seen->insert(path);
    if (m_cacheWriter)
        m_cacheWriter->write(raw + '\n');
    m_batchBuf.append({path, formatDisplayPath(path, QDir::homePath())});
    if (m_batchBuf.size() >= BatchSize)
        flushBatchBuffer();
}

void FileIndexModel::flushBatchBuffer()
{
    if (m_batchBuf.isEmpty() || !m_fdProc)
        return;
    insertEntries(m_generation.load(), m_batchBuf);
    m_batchBuf.clear();
}

void FileIndexModel::insertEntries(quint64 gen, const QVector<Entry> &entries)
{
    if (gen != m_generation.load() || entries.isEmpty())
        return;
    const int first = int(m_staging.size());
    beginInsertRows({}, first, first + entries.size() - 1);
    m_staging.insert(m_staging.end(), entries.cbegin(), entries.cend());
    m_rows.reserve(m_rows.size() + size_t(entries.size()));
    for (int i = 0; i < entries.size(); ++i)
        m_rows.push_back(first + i);
    endInsertRows();
    emit countsChanged();
}

void FileIndexModel::insertRowBatch(quint64 gen, QVector<int> indices)
{
    if (gen != m_generation.load() || indices.isEmpty())
        return;
    const int first = int(m_rows.size());
    beginInsertRows({}, first, first + indices.size() - 1);
    m_rows.insert(m_rows.end(), indices.cbegin(), indices.cend());
    endInsertRows();
    emit countsChanged();
}

void FileIndexModel::finishBuild(quint64 gen)
{
    if (gen != m_generation.load())
        return;

    m_entries = std::make_shared<const std::vector<Entry>>(std::move(m_staging));
    m_staging.clear();
    m_staging.shrink_to_fit();
    m_frozen = true;

    if (!m_ready) {
        m_ready = true;
        emit readyChanged();
    }
    emit countsChanged();

    if (!m_filterApplied || m_appliedFilter != m_filter)
        applyFilter();
}

void FileIndexModel::resetRows()
{
    beginResetModel();
    m_rows.clear();
    endResetModel();
    emit countsChanged();
}

void FileIndexModel::applyFilter()
{
    m_appliedFilter = m_filter;
    m_filterApplied = true;

    const quint64 gen = ++m_generation;
    resetRows();

    if (!m_entries)
        return;
    const auto snapshot = m_entries; // workers keep it alive even across rebuilds
    const int total = int(snapshot->size());

    QThreadPool::globalInstance()->start([this, gen, snapshot, filter = m_filter, total]() mutable {
        if (filter.isEmpty()) {
            // Unfiltered view streamed as identity batches.
            for (int base = 0; base < total; base += BatchSize) {
                if (gen != m_generation.load())
                    return;
                QVector<int> batch;
                batch.reserve(qMin(BatchSize, total - base));
                for (int i = base; i < qMin(base + BatchSize, total); ++i)
                    batch.append(i);
                QMetaObject::invokeMethod(
                    this, [this, gen, batch] { insertRowBatch(gen, batch); },
                    Qt::QueuedConnection);
            }
            return;
        }

        const QString needle = filter.toLower();
        std::vector<std::pair<int, int>> scored; // (score, index)
        scored.reserve(size_t(total / 8 + 16));
        for (int i = 0; i < total; ++i) {
            if ((i & 0xFFF) == 0 && gen != m_generation.load())
                return;
            int s = 0;
            if (fuzzyMatch(needle, (*snapshot)[size_t(i)].path, &s))
                scored.emplace_back(s, i);
        }
        std::sort(scored.begin(), scored.end(),
                  [](const auto &a, const auto &b) { return a.first > b.first; });

        for (size_t off = 0; off < scored.size(); off += size_t(BatchSize)) {
            if (gen != m_generation.load())
                return;
            const size_t end = qMin(off + size_t(BatchSize), scored.size());
            QVector<int> batch;
            batch.reserve(int(end - off));
            for (size_t i = off; i < end; ++i)
                batch.append(scored[i].second);
            QMetaObject::invokeMethod(
                this, [this, gen, batch] { insertRowBatch(gen, batch); },
                Qt::QueuedConnection);
        }
    });
}

void FileIndexModel::openAt(int row)
{
    const QString path = fullPathAt(row);
    if (!path.isEmpty())
        QProcess::startDetached(u"xdg-open"_s, {path});
}

void FileIndexModel::copyPathToClipboard(int row)
{
    const QString path = fullPathAt(row);
    if (path.isEmpty())
        return;
    if (QClipboard *clipboard = QGuiApplication::clipboard()) {
        clipboard->setText(path, QClipboard::Clipboard);
        emit notice(u"Path copied"_s);
        showToast(u"success"_s, u"Copied path to clipboard"_s);
    }
}

QString FileIndexModel::fullPathAt(int row) const
{
    const Entry *entry = entryPtr(row);
    return entry ? entry->path : QString();
}

void FileIndexModel::setRebuilding(bool on)
{
    if (m_rebuilding == on)
        return;
    m_rebuilding = on;
    emit rebuildingChanged();
}
