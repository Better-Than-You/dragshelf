#pragma once

#include <QAbstractListModel>
#include <QByteArray>
#include <QQmlEngine>
#include <QSet>
#include <QString>
#include <atomic>
#include <memory>
#include <vector>

class QProcess;
class QSaveFile;

// Backing model for the file palette.
//
// Data flow:
//   start()      -> load ~/.cache/fuzzel_file_idx (worker thread), or rebuild()
//   rebuild()    -> run `fd` async (QProcess), stream results into the model and
//                   atomically rewrite the cache file
//   setFilter()  -> fuzzy-score every entry on a worker thread against an
//                   immutable snapshot, stream ranked row batches back to the GUI
//
// Entries are staged into m_staging on the GUI thread while loading; once a
// build finishes the staging vector is moved into an immutable snapshot that
// filter workers read safely without locks. A generation counter invalidates
// stale workers whenever the source data or query changes.
class FileIndexModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT

    // Rows currently shown (after filtering).
    Q_PROPERTY(int filteredCount READ filteredCount NOTIFY countsChanged)
    // Total entries in the index.
    Q_PROPERTY(int totalCount READ totalCount NOTIFY countsChanged)
    // True once a full index has been built and frozen into a snapshot.
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    // True while `fd` is rebuilding the cache from scratch.
    Q_PROPERTY(bool rebuilding READ rebuilding NOTIFY rebuildingChanged)

public:
    enum Roles {
        DisplayRole = Qt::UserRole + 1, // truncated display path ("~/a/.../b.txt")
        FullPathRole,                   // absolute path
        FileUrlRole,                    // file:/// URL for drag-and-drop
        FileNameRole,                   // last path component
    };
    Q_ENUM(Roles)

    explicit FileIndexModel(QObject *parent = nullptr);
    ~FileIndexModel() override;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int filteredCount() const { return int(m_rows.size()); }
    int totalCount() const;
    bool ready() const { return m_ready; }
    bool rebuilding() const { return m_rebuilding; }

    // Load the cache if present, otherwise kick off a rebuild. Call once.
    Q_INVOKABLE void start();
    // Set the search text; applied immediately when the index is ready,
    // deferred otherwise.
    Q_INVOKABLE void setFilter(const QString &text);
    // Drop the cache file and rebuild it with fd.
    Q_INVOKABLE void refresh();
    // Open the entry at the given model row with xdg-open.
    Q_INVOKABLE void openAt(int row);
    // Copy the absolute path of the entry at the given row to the clipboard.
    Q_INVOKABLE void copyPathToClipboard(int row);
    Q_INVOKABLE QString fullPathAt(int row) const;

signals:
    void countsChanged();
    void readyChanged();
    void rebuildingChanged();
    void errorOccurred(const QString &message);
    // Transient user feedback (e.g. "Path copied") for the status footer.
    void notice(const QString &message);

private:
    struct Entry {
        QString path;    // absolute path
        QString display; // truncated display form
    };

    void loadFromCache();
    void rebuild();

    void applyFilter();
    void resetRows();
    void insertEntries(quint64 gen, const QVector<Entry> &entries); // GUI thread
    void insertRowBatch(quint64 gen, QVector<int> indices);         // GUI thread
    void finishBuild(quint64 gen);                                  // GUI thread
    void drainFd();
    void consumeFdLine(QByteArray raw);
    void flushBatchBuffer();
    const Entry *entryPtr(int row) const;
    void setRebuilding(bool on);

    std::vector<Entry> m_staging;                        // GUI thread only
    std::shared_ptr<const std::vector<Entry>> m_entries; // immutable snapshot for workers
    std::vector<int> m_rows;                             // model row -> index into source

    QString m_filter;
    QString m_appliedFilter;
    bool m_filterApplied = false;
    bool m_ready = false;
    bool m_rebuilding = false;
    bool m_started = false;
    bool m_frozen = false;
    std::atomic<quint64> m_generation { 0 };

    // Rebuild state (GUI thread only).
    QProcess *m_fdProc = nullptr;
    QByteArray m_fdBuf;
    std::unique_ptr<QSaveFile> m_cacheWriter;
    std::unique_ptr<QSet<QString>> m_seen;
    QVector<Entry> m_batchBuf;
};
