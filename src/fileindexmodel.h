#pragma once

#include <QAbstractListModel>
#include <QByteArray>
#include <QMap>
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
//   start()      -> load ~/.cache/dragshelf/index (worker thread), or rebuild();
//                   when auto-update is enabled and the cache is older than the
//                   configured interval, spawn `dragshelf --rebuild-index` so
//                   this window keeps using the current cache while it refreshes
//   rebuild()    -> run `bfd` or `fd` async (QProcess), stream results into the model and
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
    // True while `bfd`/`fd` is rebuilding the cache from scratch.
    Q_PROPERTY(bool rebuilding READ rebuilding NOTIFY rebuildingChanged)
    // Colour for matched characters in NameMarkupRole ("#rrggbb"); set by QML.
    Q_PROPERTY(QString highlightColor MEMBER m_highlightColor)

public:
    enum Roles {
        ParentRole = Qt::UserRole + 1, // containing directory, "~"-relative
        FullPathRole,                   // absolute path
        FileUrlRole,                    // file:/// URL for drag-and-drop
        FileNameRole,                   // last path component
        IsDirRole,                      // lets QML pick folder/file glyphs
        KindRole,                       // icon name for the file type ("movie", "folder", …)
        AgeRole,                        // compact modified age ("3h", "yesterday")
        SizeRole,                       // human size; empty for directories
        NameMarkupRole,                 // StyledText basename, query hits highlighted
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
    // Rebuild the on-disk cache without a GUI. Used by the detached
    // `dragshelf --rebuild-index` process that start() launches when the
    // cache is stale. Returns true when the cache is fresh.
    static bool rebuildCacheHeadless();
    // Set the search text; applied immediately when the index is ready,
    // deferred otherwise. A leading prefix (":/", ":i", …) restricts the
    // search to one category.
    Q_INVOKABLE void setFilter(const QString &text);
    // Prefix helpers used by the QML search field (see config.json):
    //   "none"    -> text is an ordinary query
    //   "waiting" -> only the trigger was typed; a category prefix is next
    //   "active"  -> a known category prefix is present
    //   "invalid" -> trigger followed by an unknown prefix
    Q_INVOKABLE QString prefixState(const QString &text) const;
    // Text after the trigger/category prefix, trimmed for fuzzy matching.
    Q_INVOKABLE QString prefixQuery(const QString &text) const;
    // Category key for an active prefix, or an empty string.
    Q_INVOKABLE QString prefixCategory(const QString &text) const;
    // Trigger plus matched category prefix (":i"), or just the trigger while
    // waiting; empty when the text has no prefix.
    Q_INVOKABLE QString prefixToken(const QString &text) const;
    // The configured trigger character (":" by default).
    Q_INVOKABLE QString prefixTrigger() const { return m_prefixTrigger; }
    // Human-readable ":/ folder · :i images …" hint built from the config.
    Q_INVOKABLE QString prefixHints() const;
    // Drop the cache file and rebuild it.
    Q_INVOKABLE void refresh();
    // Open the entry at the given model row with xdg-open.
    Q_INVOKABLE void openAt(int row);
    // Open the entry's containing directory in the default file manager
    // (a directory entry opens itself).
    Q_INVOKABLE void openContainingFolderAt(int row);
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
        qint64 rankMs = 0; // mtime, shifted down for generated/noisy paths
        qint64 mtimeSec = 0;  // real mtime, for the age column
        qint64 size = -1;     // bytes; -1 when stat failed
        int nameStart = 0;    // offset of the basename in path
        int recencyBonus = 0; // query-time score boost derived from rankMs
        bool isDir = false;
    };

    // Build an Entry with the metadata used for the default "useful" order:
    // newest user files first, generated/build/cache trees demoted.
    static Entry makeEntry(const QString &path, const QString &home);
    static bool entryLess(const Entry &a, const Entry &b);
    // Query score for one entry (needle lowercased); false when it doesn't match.
    static bool matchEntry(const QString &needle, const Entry &entry, const QString &home, int *score);
    static bool rankingSelfCheck();
    static bool categoryMatches(const QString &category, const Entry &entry);

    // Split "text" into the fuzzy query and the category selected by a prefix.
    void parseFilterText(const QString &text, QString *query, QString *category) const;
    // Category whose configured prefix starts "rest"; also returns the prefix.
    QString categoryForPrefix(const QString &rest, QString *prefixOut) const;

    void loadFromCache();
    void rebuild();

    void applyFilter();
    void resetRows();
    void insertEntries(quint64 gen, const QVector<Entry> &entries); // GUI thread
    void insertRowBatch(quint64 gen, QVector<int> indices);         // GUI thread
    void finishBuild(quint64 gen);                                  // GUI thread
    // Run programs.first(); if it fails, fall back to the rest of the list.
    void runIndexProgram(quint64 gen, const QStringList &programs, const QStringList &args);
    // Empty failure means success.
    void indexProgramDone(quint64 gen, const QStringList &programs,
                          const QStringList &args, const QString &failure);
    void stopIndexProcess();
    void drainFd();
    void consumeFdLine(QByteArray raw);
    void flushBatchBuffer();
    const Entry *entryPtr(int row) const;
    void setRebuilding(bool on);

    std::vector<Entry> m_staging;                        // GUI thread only
    std::shared_ptr<const std::vector<Entry>> m_entries; // immutable snapshot for workers
    std::vector<int> m_rows;                             // model row -> index into source

    QString m_filter;
    QString m_highlightColor = QStringLiteral("#ffb59a");
    QString m_category;
    QString m_appliedFilter;
    QString m_appliedCategory;
    QString m_prefixTrigger = QStringLiteral(":");
    QMap<QString, QString> m_prefixCategories;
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
