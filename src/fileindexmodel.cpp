#include "fileindexmodel.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QMimeDatabase>
#include <QPointer>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrentMap>

#include <algorithm>
#include <cmath>

#include <sys/stat.h>

using namespace Qt::Literals::StringLiterals;

namespace {

constexpr int BatchSize = 2048;
constexpr int DefaultAutoUpdateIntervalMinutes = 60;

// DRAGSHELF_HOME points the index, config and cache at another directory
// (demo recordings) without changing HOME for the apps DragShelf launches.
QString demoHome()
{
    return qEnvironmentVariable("DRAGSHELF_HOME");
}

QString indexRoot()
{
    const QString demo = demoHome();
    return demo.isEmpty() ? QDir::homePath() : demo;
}

QString configHome()
{
    if (!demoHome().isEmpty())
        return demoHome() + u"/.config"_s;
    return qEnvironmentVariable("XDG_CONFIG_HOME", QDir::homePath() + u"/.config"_s);
}

bool verboseLogging()
{
    return QCoreApplication::arguments().contains(u"--verbose"_s);
}

QString cacheHome()
{
    if (!demoHome().isEmpty())
        return demoHome() + u"/.cache"_s;
    return qEnvironmentVariable("XDG_CACHE_HOME", QDir::homePath() + u"/.cache"_s);
}

QString configDir()
{
    return configHome() + u"/dragshelf"_s;
}

QString configFilePath()
{
    return configDir() + u"/config.json"_s;
}

QString excludeFilePath()
{
    return configDir() + u"/excluded_dirs.txt"_s;
}

QString cacheFilePath()
{
    return cacheHome() + u"/dragshelf/index"_s;
}

QString legacyCacheFilePath()
{
    return indexRoot() + u"/.cache/fuzzel_file_idx"_s;
}

// Category prefixes are configurable but these defaults mean a config written
// by an older DragShelf (or no config at all) still gets the whole feature.
QMap<QString, QString> defaultPrefixCategories()
{
    return {
        { u"files"_s, u"f"_s },
        { u"folder"_s, u"/"_s },
        { u"images"_s, u"i"_s },
        { u"videos"_s, u"v"_s },
        { u"documents"_s, u"d"_s },
    };
}

struct Settings {
    bool autoUpdate = true;
    int intervalMinutes = DefaultAutoUpdateIntervalMinutes;
    QString prefixTrigger = u":"_s;
    QMap<QString, QString> prefixCategories = defaultPrefixCategories();
};

Settings loadSettings()
{
    Settings settings;
    QFile file(configFilePath());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return settings;

    const QJsonObject obj = QJsonDocument::fromJson(file.readAll()).object();
    settings.autoUpdate = obj.value(u"auto_update"_s).toBool(settings.autoUpdate);
    settings.intervalMinutes = obj.value(u"auto_update_interval_minutes"_s)
                                   .toInt(settings.intervalMinutes);
    settings.intervalMinutes = qBound(1, settings.intervalMinutes, 7 * 24 * 60);

    // Flat layout (as documented in config.json.example):
    //   "prefix": ":", "files": "f", "folder": "/", …
    // A nested "prefixes" object is accepted too.
    const QString trigger = obj.value(u"prefix"_s).toString();
    if (!trigger.isEmpty())
        settings.prefixTrigger = trigger;

    QJsonObject prefixes = obj.value(u"prefixes"_s).toObject();
    for (const QString &key : defaultPrefixCategories().keys()) {
        if (!prefixes.contains(key) && obj.contains(key))
            prefixes.insert(key, obj.value(key));
    }
    for (auto it = prefixes.constBegin(); it != prefixes.constEnd(); ++it) {
        const QString key = it.key().trimmed().toLower();
        if (key.isEmpty() || key == u"prefix"_s)
            continue;
        const QString value = it.value().toString().trimmed();
        if (value.isEmpty()) {
            settings.prefixCategories.remove(key); // empty disables the category
        } else {
            // Category prefixes are one character: ":/", ":i", ":v", ….
            settings.prefixCategories.insert(key, value.left(1));
        }
    }

    return settings;
}

void ensureConfigFiles()
{
    QDir().mkpath(configDir());
    QDir().mkpath(cacheHome() + u"/dragshelf"_s);

    if (!QFileInfo::exists(excludeFilePath())) {
        // Seed from the pre-rename location so existing rules survive.
        QByteArray seed;
        const QStringList legacyPaths = {
            configHome() + u"/caelestia/file_search/excluded_dirs.txt"_s,
            QDir::homePath() + u"/.local/bin/file_search/excluded_dirs.txt"_s,
        };
        for (const QString &path : legacyPaths) {
            QFile file(path);
            if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
                seed = file.readAll();
                break;
            }
        }

        QFile file(excludeFilePath());
        if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            file.write("# dragshelf: one fd --exclude glob per line.\n"
                       "# Blank lines and lines starting with '#' are ignored.\n");
            if (seed.isEmpty()) {
                file.write("node_modules\ntarget\n.git\n.cache\n.cargo\n"
                           "Android\nAndroidStudioProjects\ndevelopment\n");
            } else {
                file.write(seed);
                if (!seed.endsWith('\n'))
                    file.write("\n");
            }
        }
    }

    if (!QFileInfo::exists(configFilePath())) {
        QJsonObject transparency;
        transparency.insert(u"enabled"_s, true);
        transparency.insert(u"base"_s, 0.85);

        QJsonObject defaults;
        defaults.insert(u"auto_update"_s, true);
        defaults.insert(u"auto_update_interval_minutes"_s, DefaultAutoUpdateIntervalMinutes);
        defaults.insert(u"transparency"_s, transparency);
        defaults.insert(u"theme"_s, u"auto"_s);
        // Prefix filter: trigger char plus one prefix per category.
        defaults.insert(u"prefix"_s, u":"_s);
        const QMap<QString, QString> categories = defaultPrefixCategories();
        for (auto it = categories.constBegin(); it != categories.constEnd(); ++it)
            defaults.insert(it.key(), it.value());
        QFile file(configFilePath());
        if (file.open(QIODevice::WriteOnly | QIODevice::Text))
            file.write(QJsonDocument(defaults).toJson(QJsonDocument::Indented));
    }
}

void migrateLegacyCache()
{
    if (QFileInfo::exists(cacheFilePath()))
        return;
    if (!QFileInfo::exists(legacyCacheFilePath()))
        return;
    QDir().mkpath(cacheHome() + u"/dragshelf"_s);
    if (!QFile::rename(legacyCacheFilePath(), cacheFilePath())) {
        if (QFile::copy(legacyCacheFilePath(), cacheFilePath()))
            QFile::remove(legacyCacheFilePath());
    }
}

bool autoUpdateDue()
{
    const Settings settings = loadSettings();
    if (!settings.autoUpdate)
        return false;

    const QFileInfo info(cacheFilePath());
    if (!info.exists())
        return false;
    const QDateTime modified = info.lastModified();
    if (!modified.isValid())
        return true;
    const qint64 ageSeconds = modified.secsTo(QDateTime::currentDateTime());
    return ageSeconds >= qint64(settings.intervalMinutes) * 60;
}

void maybeStartBackgroundUpdate()
{
    if (!autoUpdateDue())
        return;
    // Rebuild out of process so this window can keep searching the current
    // cache; the next launch picks up the fresh index.
    QProcess::startDetached(QCoreApplication::applicationFilePath(),
                            {u"--rebuild-index"_s});
}

// Same parsing rules as the retired bash scripts: trim whitespace, skip blank
// lines and '#' comments; entries are passed to fd as raw --exclude globs.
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

// Programs that can walk the index root, in the order to try them. bfd is a
// faster fd-compatible finder but still pre-alpha, so fd backs it up.
QStringList indexPrograms()
{
    QStringList programs;
    for (const QString &name : {u"bfd"_s, u"fd"_s}) {
        const QString exe = QStandardPaths::findExecutable(name);
        if (!exe.isEmpty())
            programs << exe;
    }
    return programs;
}

// Accepted by both bfd and fd; both print directories with a trailing '/'.
QStringList indexArguments()
{
    QStringList args;
    for (const QString &pattern : parseExcludePatterns())
        args << u"--exclude"_s << pattern;
    args << u"--type"_s << u"f"_s << u"--type"_s << u"d"_s << u"."_s << indexRoot();
    return args;
}

// Directory names whose contents are build output, caches or logs rather than
// files a user would want to drag out, plus any hidden directory. Entries
// under these still appear (and are searchable) but rank below user content.
bool hasNoisyComponent(const QString &path)
{
    static const QSet<QString> noisy = {
        u"build"_s,      u"target"_s,     u"node_modules"_s, u"dist"_s,
        u"out"_s,        u"__pycache__"_s, u".git"_s,        u"venv"_s,
        u".venv"_s,      u"CMakeFiles"_s, u"cmake-build-debug"_s,
        u"cmake-build-release"_s,          u"webCaches"_s,
        u"SDKCaches"_s,  u"telemetry"_s,  u"logs"_s,         u"GPUCache"_s,
        u"CacheStorage"_s,
    };
    const QStringList parts = path.split(u'/', Qt::SkipEmptyParts);
    for (qsizetype i = 0; i < parts.size(); ++i) {
        const QString &part = parts.at(i);
        if (noisy.contains(part))
            return true;
        // Hidden directories are app state (~/.local/share, ~/.mozilla, …);
        // dotfiles themselves and ~/.config stay ranked as user content.
        if (i + 1 < parts.size() && part.startsWith(u'.') && part != u".config"_s)
            return true;
    }
    return false;
}

// Ranking penalty for generated trees: shove them behind a month of ordinary
// recency so a recently-written log or cache never outranks real files, while
// a search can still reach them.
constexpr qint64 NoisyPenaltyMs = qint64(30) * 24 * 60 * 60 * 1000;

// --- Prefix filter categories --------------------------------------------
//
// A category only matches by extension; the model already knows whether an
// entry is a directory, so "folder"/"files" need no extension list. Kept as
// static sets to avoid rebuilding them on every filter pass.

bool pathHasExtension(const QString &path, const QSet<QString> &extensions)
{
    const qsizetype slash = path.lastIndexOf(u'/');
    const qsizetype dot = path.lastIndexOf(u'.');
    if (dot <= slash + 1 || dot == path.size() - 1)
        return false;
    return extensions.contains(path.mid(dot + 1).toLower());
}

const QSet<QString> &imageExtensions()
{
    static const QSet<QString> extensions = {
        u"png"_s,  u"jpg"_s,  u"jpeg"_s, u"gif"_s,  u"webp"_s, u"svg"_s,
        u"ico"_s,  u"avif"_s, u"heic"_s, u"heif"_s, u"bmp"_s,  u"tif"_s,
        u"tiff"_s, u"jxl"_s,
    };
    return extensions;
}

const QSet<QString> &videoExtensions()
{
    static const QSet<QString> extensions = {
        u"mp4"_s, u"mkv"_s, u"mov"_s, u"webm"_s, u"avi"_s,
        u"flv"_s, u"m4v"_s, u"mpg"_s, u"mpeg"_s, u"wmv"_s,
        u"3gp"_s, u"ts"_s,  u"ogv"_s,
    };
    return extensions;
}

const QSet<QString> &documentExtensions()
{
    static const QSet<QString> extensions = {
        u"pdf"_s,  u"doc"_s,  u"docx"_s, u"odt"_s,  u"rtf"_s,  u"txt"_s,
        u"md"_s,   u"markdown"_s, u"csv"_s, u"xls"_s, u"xlsx"_s, u"ods"_s,
        u"ppt"_s,  u"pptx"_s, u"odp"_s,  u"epub"_s, u"tex"_s,  u"rst"_s,
        u"org"_s,
    };
    return extensions;
}

// Subsequence matcher with fzf-style scoring bonuses: consecutive runs,
// matches after path separators, start-of-string hits. Like fzf v1, a forward
// pass finds the earliest end, a backward pass tightens the start, then the
// window is scored, so a stray early letter can't stretch the match.
// Case-insensitive via per-character folding; zero allocations.
// ASCII fast path: QChar::toLower() goes through the Unicode tables and was
// the hot spot of a filter pass.
inline QChar foldChar(QChar c)
{
    const char16_t u = c.unicode();
    if (u < 128)
        return QChar(u >= u'A' && u <= u'Z' ? char16_t(u + 32) : u);
    return c.toLower();
}

bool fuzzyMatch(const QString &patternLower, QStringView text, int *scoreOut)
{
    const int plen = patternLower.size();
    const int tlen = int(text.size());
    if (plen == 0) {
        if (scoreOut)
            *scoreOut = 0;
        return true;
    }
    if (plen > tlen)
        return false;

    int end = 0;
    for (int pi = 0; pi < plen; ++pi, ++end) {
        while (end < tlen && foldChar(text.at(end)) != patternLower.at(pi))
            ++end;
        if (end == tlen)
            return false;
    }
    int start = end - 1;
    for (int pi = plen - 1; pi >= 0; --start) {
        if (foldChar(text.at(start)) == patternLower.at(pi))
            --pi;
    }
    ++start;

    int score = 0;
    int searchFrom = start;
    int streak = 0;
    for (int pi = 0; pi < plen; ++pi) {
        const QChar pc = patternLower.at(pi);
        int found = searchFrom;
        while (foldChar(text.at(found)) != pc)
            ++found;

        int delta = 0;
        if (found == searchFrom && pi > 0) {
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
        *scoreOut = score - tlen / 128; // mild preference for shorter paths
    return true;
}

// Bonus for recently modified entries: ~60 for "just now", ~20 after a week,
// 0 after a few months. Precomputed at load so filtering stays allocation-free.
int recencyBonusFor(qint64 rankMs, qint64 nowMs)
{
    const double ageHours = qMax<qint64>(0, nowMs - rankMs) / 3.6e6;
    return qMax(0, int(60 - 8 * std::log2(1 + ageHours)));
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

// --- Opening files --------------------------------------------------------
//
// xdg-open (and QDesktopServices, which delegates to it on Linux) ignores the
// `Terminal=true` flag in .desktop entries. Opening a text file whose default
// editor is micro/nano therefore fails with "open /dev/tty: no such device or
// address". Resolve the handler ourselves and wrap terminal-required apps in
// a terminal emulator.

struct DesktopEntry {
    QString exec;
    QString icon;
    QString name;
    bool terminal = false;
};

DesktopEntry readDesktopEntry(const QString &path)
{
    DesktopEntry entry;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return entry;

    bool inMain = false;
    while (!file.atEnd()) {
        const QString line = QString::fromUtf8(file.readLine()).trimmed();
        if (line.isEmpty() || line.startsWith(u'#'))
            continue;
        if (line.startsWith(u'[')) {
            inMain = line == u"[Desktop Entry]"_s;
            continue;
        }
        if (!inMain)
            continue;
        const qsizetype eq = line.indexOf(u'=');
        if (eq < 0)
            continue;
        const QString key = line.left(eq);
        const QString value = line.mid(eq + 1);
        if (key == u"Exec"_s)
            entry.exec = value;
        else if (key == u"Icon"_s)
            entry.icon = value;
        else if (key == u"Name"_s)
            entry.name = value;
        else if (key == u"Terminal"_s)
            entry.terminal = value.trimmed().compare(u"true"_s, Qt::CaseInsensitive) == 0;
    }
    return entry;
}

QString defaultDesktopFile(const QString &mimeType)
{
    if (mimeType.isEmpty())
        return {};

    QProcess proc;
    proc.start(u"xdg-mime"_s, {u"query"_s, u"default"_s, mimeType});
    if (!proc.waitForFinished(1500) || proc.exitStatus() != QProcess::NormalExit
        || proc.exitCode() != 0) {
        return {};
    }
    const QString id = QString::fromUtf8(proc.readAllStandardOutput()).trimmed();
    if (id.isEmpty())
        return {};

    const QStringList applicationDirs =
        QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    for (const QString &dir : applicationDirs) {
        const QString candidate = dir + u'/' + id;
        if (QFileInfo::exists(candidate))
            return candidate;
    }
    return {};
}

// Desktop-entry command line tokenizer: whitespace separates arguments,
// double quotes group them, and backslash escapes the next character.
QStringList splitDesktopExec(const QString &exec)
{
    QStringList args;
    QString current;
    bool inQuotes = false;
    bool started = false;

    for (qsizetype i = 0; i < exec.size(); ++i) {
        const QChar c = exec.at(i);
        if (c == u'\\' && i + 1 < exec.size()) {
            current += exec.at(++i);
            started = true;
        } else if (c == u'"') {
            inQuotes = !inQuotes;
            started = true;
        } else if (!inQuotes && c.isSpace()) {
            if (started) {
                args.append(current);
                current.clear();
                started = false;
            }
        } else {
            current += c;
            started = true;
        }
    }
    if (started)
        args.append(current);
    return args;
}

// Expand the desktop-entry field codes we care about for a single local path.
QStringList expandExec(const QString &exec, const QString &path,
                       const QString &desktopFile, const DesktopEntry &entry)
{
    QStringList args;
    bool usedPathField = false;
    for (const QString &rawArg : splitDesktopExec(exec)) {
        QString arg;
        for (qsizetype i = 0; i < rawArg.size(); ++i) {
            const QChar c = rawArg.at(i);
            if (c != u'%' || i + 1 >= rawArg.size()) {
                arg += c;
                continue;
            }
            switch (rawArg.at(++i).unicode()) {
            case u'f':
            case u'F':
            case u'u':
            case u'U':
                arg += path;
                usedPathField = true;
                break;
            case u'i':
                if (!entry.icon.isEmpty())
                    args << u"--icon"_s << entry.icon;
                break;
            case u'c':
                arg += entry.name;
                break;
            case u'k':
                arg += desktopFile;
                break;
            case u'%':
                arg += u'%';
                break;
            default:
                break; // deprecated/unknown field code: drop it
            }
        }
        if (!arg.isEmpty())
            args.append(arg);
    }
    // Per desktop-entry behavior, if no file/url field code is present,
    // pass the target path as a trailing argument.
    if (!usedPathField && !path.isEmpty())
        args.append(path);
    return args;
}

bool launchDetachedCommand(const QStringList &command)
{
    if (command.isEmpty()) {
        if (verboseLogging())
            qInfo() << "open: empty command";
        return false;
    }

    QStringList args = command;
    const QString program = args.takeFirst();
    qint64 pid = 0;
    const bool ok = QProcess::startDetached(program, args, QString(), &pid);
    if (verboseLogging()) {
        qInfo() << "open: launchDetached" << program << args << "ok" << ok << "pid" << pid;
    }
    return ok;
}

QStringList terminalPrefix()
{
    const QString xdgTerminal = QStandardPaths::findExecutable(u"xdg-terminal-exec"_s);
    if (!xdgTerminal.isEmpty())
        return {xdgTerminal};

    QStringList prefix = QProcess::splitCommand(qEnvironmentVariable("TERMINAL"));
    if (!prefix.isEmpty() && QStandardPaths::findExecutable(prefix.first()).isEmpty())
        prefix.clear();

    if (prefix.isEmpty()) {
        struct Candidate {
            const char *exe;
            const char *flag; // nullptr: pass the command directly
        };
        static const Candidate candidates[] = {
            { "kitty", nullptr },    { "foot", nullptr },
            { "alacritty", "-e" },   { "wezterm", "start" },
            { "ghostty", "-e" },     { "konsole", "-e" },
            { "gnome-terminal", "--" }, { "xterm", "-e" },
            { "urxvt", "-e" },       { "st", "-e" },
        };
        for (const Candidate &candidate : candidates) {
            const QString exe = QStandardPaths::findExecutable(QString::fromLatin1(candidate.exe));
            if (exe.isEmpty())
                continue;
            prefix << exe;
            if (candidate.flag) {
                if (qstrcmp(candidate.flag, "start") == 0)
                    prefix << u"start"_s << u"--"_s;
                else
                    prefix << QString::fromLatin1(candidate.flag);
            }
            break;
        }
    }
    return prefix;
}

bool launchInTerminal(const QStringList &command)
{
    if (command.isEmpty())
        return false;
    QStringList args = terminalPrefix();
    if (args.isEmpty()) {
        if (verboseLogging())
            qInfo() << "open: no terminal emulator found for" << command;
        return false;
    }
    const QString program = args.takeFirst();
    args += command;
    if (verboseLogging())
        qInfo() << "open: launching" << program << args;
    return QProcess::startDetached(program, args);
}

// --- Row presentation helpers (visible rows only, never in the filter loop) --

// Directories carry a trailing slash — strip it so they get a proper name
// too ("~/a/Games/" -> "Games").
QString baseName(const QString &path)
{
    QStringView p(path);
    while (p.size() > 1 && p.endsWith(u'/'))
        p.chop(1);
    return p.mid(p.lastIndexOf(u'/') + 1).toString();
}

// Icon name per file type; QML derives the chip colour from it.
QString kindIcon(const QString &path, bool isDir)
{
    if (isDir)
        return u"folder"_s;
    static const QHash<QString, QString> byExt = [] {
        QHash<QString, QString> m;
        const auto add = [&m](const QString &icon, std::initializer_list<const char16_t *> exts) {
            for (const char16_t *e : exts)
                m.insert(QString::fromUtf16(e), icon);
        };
        add(u"description"_s, { u"txt", u"log", u"rtf", u"doc", u"docx", u"odt", u"tex", u"rst", u"org", u"epub" });
        add(u"markdown"_s, { u"md", u"markdown" });
        add(u"table_chart"_s, { u"csv", u"tsv", u"xls", u"xlsx", u"ods" });
        add(u"pdf"_s, { u"pdf" });
        add(u"code"_s, { u"py", u"js", u"ts", u"jsx", u"tsx", u"cpp", u"cc", u"c", u"h", u"hpp", u"rs",
                         u"go", u"java", u"json", u"xml", u"yaml", u"yml", u"toml", u"qml", u"html",
                         u"css", u"scss", u"lua", u"php", u"rb", u"sql", u"vue", u"svelte", u"kdl" });
        add(u"terminal"_s, { u"sh", u"bash", u"zsh", u"fish", u"bat", u"cmd", u"ps1" });
        add(u"folder_zip"_s, { u"zip", u"tar", u"gz", u"7z", u"xz", u"bz2", u"rar", u"zst" });
        add(u"music_note"_s, { u"mp3", u"wav", u"flac", u"ogg", u"m4a", u"opus" });
        for (const QString &e : imageExtensions())
            m.insert(e, u"image"_s);
        for (const QString &e : videoExtensions())
            m.insert(e, u"movie"_s);
        return m;
    }();
    const qsizetype slash = path.lastIndexOf(u'/');
    const qsizetype dot = path.lastIndexOf(u'.');
    if (dot <= slash + 1 || dot == path.size() - 1)
        return u"insert_drive_file"_s;
    return byExt.value(path.mid(dot + 1).toLower(), u"insert_drive_file"_s);
}

QString formatAge(qint64 secs)
{
    if (secs < 60)
        return u"now"_s;
    if (secs < 3600)
        return QString::number(secs / 60) + u"m";
    if (secs < 86400)
        return QString::number(secs / 3600) + u"h";
    if (secs < 2 * 86400)
        return u"yesterday"_s;
    if (secs < 7 * 86400)
        return QString::number(secs / 86400) + u"d";
    if (secs < 35 * 86400)
        return QString::number(secs / (7 * 86400)) + u"w";
    if (secs < 365 * 86400)
        return QString::number(secs / (30 * 86400)) + u"mo";
    return QString::number(secs / (365 * 86400)) + u"y";
}

QString formatSize(qint64 bytes)
{
    static const char16_t *units[] = { u"B", u"KB", u"MB", u"GB", u"TB" };
    double v = double(bytes);
    int u = 0;
    while (v >= 1024 && u < 4) {
        v /= 1024;
        ++u;
    }
    const QString num = u == 0 || v >= 10 ? QString::number(qRound64(v)) : QString::number(v, 'f', 1);
    return num + u' ' + QString::fromUtf16(units[u]);
}

// Basename as StyledText with the query's characters highlighted: the
// contiguous hit when the name contains the query (matches the substring
// tiers in matchEntry()), else the greedy subsequence. Path-only matches get
// no highlight.
QString nameMarkup(const QString &name, const QString &query, const QString &colour)
{
    QList<bool> hit(name.size(), false);
    bool any = false;
    if (!query.isEmpty()) {
        const qsizetype at = name.indexOf(query, 0, Qt::CaseInsensitive);
        if (at >= 0) {
            for (qsizetype i = 0; i < query.size(); ++i)
                hit[at + i] = true;
            any = true;
        } else {
            qsizetype q = 0;
            for (qsizetype i = 0; i < name.size() && q < query.size(); ++i) {
                if (foldChar(name.at(i)) == foldChar(query.at(q))) {
                    hit[i] = true;
                    ++q;
                }
            }
            any = q == query.size();
        }
    }
    if (!any)
        return name.toHtmlEscaped();
    QString out;
    out.reserve(name.size() * 2);
    const QString open = u"<b><font color=\""_s + colour + u"\">"_s;
    for (qsizetype i = 0; i < name.size();) {
        qsizetype j = i;
        while (j < name.size() && hit[j] == hit[i])
            ++j;
        const QString run = name.mid(i, j - i).toHtmlEscaped();
        out += hit[i] ? open + run + u"</font></b>"_s : run;
        i = j;
    }
    return out;
}

} // namespace

FileIndexModel::Entry FileIndexModel::makeEntry(const QString &path, const QString &home)
{
    Entry entry;
    entry.path = path;

    // Raw stat: QFileInfo::lastModified() converts to local time under a global
    // timezone lock, which made the load 3x slower and serialised the workers.
    struct stat st;
    if (::stat(QFile::encodeName(path).constData(), &st) == 0) {
        entry.isDir = S_ISDIR(st.st_mode);
        entry.rankMs = qint64(st.st_mtim.tv_sec) * 1000 + st.st_mtim.tv_nsec / 1000000;
        entry.mtimeSec = qint64(st.st_mtim.tv_sec);
        entry.size = qint64(st.st_size);
    }
    if (hasNoisyComponent(path))
        entry.rankMs -= NoisyPenaltyMs;
    entry.nameStart = int(path.lastIndexOf(u'/') + 1);
    entry.recencyBonus = recencyBonusFor(entry.rankMs, QDateTime::currentMSecsSinceEpoch());
    return entry;
}

// Filename first: exact > prefix > substring > fuzzy basename, each tier far
// apart so recency (<= 60) only reorders within a tier. Paths that only match
// across directories fall back to the home-relative path.
bool FileIndexModel::matchEntry(const QString &needle, const Entry &entry, const QString &home,
                                int *score)
{
    if (needle.isEmpty()) {
        *score = 0;
        return true;
    }
    const QStringView path(entry.path);
    const QStringView name = path.mid(entry.nameStart);
    int s = 0;
    if (fuzzyMatch(needle, name, &s)) {
        if (name.compare(needle, Qt::CaseInsensitive) == 0)
            s += 1000;
        else if (name.startsWith(needle, Qt::CaseInsensitive))
            s += 600;
        else if (name.contains(needle, Qt::CaseInsensitive))
            s += 300;
        s += 150;
    } else {
        const QStringView rel = path.startsWith(home) && path.size() > home.size()
            ? path.mid(home.size() + 1)
            : path;
        if (!fuzzyMatch(needle, rel, &s))
            return false;
    }
    *score = s + entry.recencyBonus;
    return true;
}

bool FileIndexModel::rankingSelfCheck()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const auto entry = [now](const QString &path, qint64 ageMs) {
        Entry e;
        e.path = path;
        e.nameStart = int(path.lastIndexOf(u'/') + 1);
        e.rankMs = now - ageMs;
        e.recencyBonus = recencyBonusFor(e.rankMs, now);
        return e;
    };
    const auto score = [](const QString &q, const Entry &e) {
        int s = -1;
        return matchEntry(q, e, u"/h"_s, &s) ? s : -1;
    };
    const qint64 year = qint64(365) * 24 * 3600 * 1000;
    const Entry exact = entry(u"/h/p/qml/main.qml"_s, year);
    const Entry prefix = entry(u"/h/p/main.qml.bak"_s, year);
    const Entry fuzzyName = entry(u"/h/p/my_ain.qml"_s, year);
    const Entry dirOnly = entry(u"/h/main/x/y/a.qml"_s, 0);
    const Entry fresh = entry(u"/h/a/notes.md"_s, 60 * 1000);
    const Entry stale = entry(u"/h/b/notes.md"_s, year);
    return score(u"main.qml"_s, exact) > score(u"main.qml"_s, prefix)
        && score(u"main"_s, prefix) > score(u"main"_s, fuzzyName)
        && score(u"main"_s, fuzzyName) > score(u"main"_s, dirOnly)
        && score(u"notes"_s, fresh) > score(u"notes"_s, stale)
        && score(u"zzz"_s, exact) < 0;
}

// Newest first. Generated trees already carry a penalty in rankMs. On equal
// timestamps put files before directories, then fall back to path for a stable
// order (many checkout files share the same mtime).
bool FileIndexModel::entryLess(const Entry &a, const Entry &b)
{
    if (a.rankMs != b.rankMs)
        return a.rankMs > b.rankMs;
    if (a.isDir != b.isDir)
        return !a.isDir;
    return a.path < b.path;
}

bool FileIndexModel::categoryMatches(const QString &category, const Entry &entry)
{
    if (category == u"files"_s || category == u"file"_s)
        return !entry.isDir;
    if (category == u"folder"_s || category == u"folders"_s
        || category == u"directories"_s) {
        return entry.isDir;
    }
    if (entry.isDir)
        return false;

    if (category == u"images"_s || category == u"image"_s)
        return pathHasExtension(entry.path, imageExtensions());
    if (category == u"videos"_s || category == u"video"_s)
        return pathHasExtension(entry.path, videoExtensions());
    if (category == u"documents"_s || category == u"document"_s)
        return pathHasExtension(entry.path, documentExtensions());
    return false;
}

QString FileIndexModel::categoryForPrefix(const QString &rest, QString *prefixOut) const
{
    QString bestCategory;
    QString bestPrefix;
    for (auto it = m_prefixCategories.constBegin(); it != m_prefixCategories.constEnd(); ++it) {
        const QString &prefix = it.value();
        if (prefix.isEmpty() || !rest.startsWith(prefix))
            continue;
        // Config values are single characters, but keep the longest-match
        // rule so the parser stays correct if that ever changes.
        if (prefix.size() > bestPrefix.size()) {
            bestPrefix = prefix;
            bestCategory = it.key();
        }
    }
    if (prefixOut)
        *prefixOut = bestPrefix;
    return bestCategory;
}

void FileIndexModel::parseFilterText(const QString &text, QString *query,
                                     QString *category) const
{
    *query = text;
    category->clear();

    if (m_prefixTrigger.isEmpty() || !text.startsWith(m_prefixTrigger))
        return;

    const QString rest = text.mid(m_prefixTrigger.size());
    if (rest.isEmpty()) {
        // Just the trigger: show the unfiltered list while waiting for a key.
        query->clear();
        return;
    }

    QString matchedPrefix;
    const QString matchedCategory = categoryForPrefix(rest, &matchedPrefix);
    if (matchedCategory.isEmpty())
        return; // unknown prefix: leave the raw text as the query

    *category = matchedCategory;
    *query = rest.mid(matchedPrefix.size()).trimmed();
}

QString FileIndexModel::prefixState(const QString &text) const
{
    if (m_prefixTrigger.isEmpty() || !text.startsWith(m_prefixTrigger))
        return u"none"_s;
    const QString rest = text.mid(m_prefixTrigger.size());
    if (rest.isEmpty())
        return u"waiting"_s;
    QString prefix;
    return categoryForPrefix(rest, &prefix).isEmpty() ? u"invalid"_s : u"active"_s;
}

QString FileIndexModel::prefixQuery(const QString &text) const
{
    QString query;
    QString category;
    parseFilterText(text, &query, &category);
    return query;
}

QString FileIndexModel::prefixCategory(const QString &text) const
{
    QString query;
    QString category;
    parseFilterText(text, &query, &category);
    return category;
}

QString FileIndexModel::prefixToken(const QString &text) const
{
    if (m_prefixTrigger.isEmpty() || !text.startsWith(m_prefixTrigger))
        return {};
    const QString rest = text.mid(m_prefixTrigger.size());
    if (rest.isEmpty())
        return m_prefixTrigger;
    QString matchedPrefix;
    if (categoryForPrefix(rest, &matchedPrefix).isEmpty())
        return {};
    return m_prefixTrigger + matchedPrefix;
}

QString FileIndexModel::prefixHints() const
{
    if (m_prefixTrigger.isEmpty())
        return {};
    QStringList hints;
    for (auto it = m_prefixCategories.constBegin(); it != m_prefixCategories.constEnd(); ++it) {
        if (it.value().isEmpty())
            continue;
        hints.append(m_prefixTrigger + it.value() + u" "_s + it.key());
    }
    return hints.join(u"  ·  "_s);
}

FileIndexModel::FileIndexModel(QObject *parent)
    : QAbstractListModel(parent)
{
    const Settings settings = loadSettings();
    m_prefixTrigger = settings.prefixTrigger;
    m_prefixCategories = settings.prefixCategories;
}

// Defined out of line: unique_ptr<QSaveFile> members need the complete type.
FileIndexModel::~FileIndexModel()
{
    stopIndexProcess();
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
    case ParentRole: {
        QStringView p(entry->path);
        while (p.size() > 1 && p.endsWith(u'/'))
            p.chop(1);
        p = p.left(qMax<qsizetype>(p.lastIndexOf(u'/'), 1));
        const QString home = indexRoot();
        if (p.startsWith(home) && (p.size() == home.size() || p.at(home.size()) == u'/'))
            return QString(u"~"_s + p.mid(home.size()));
        return p.toString();
    }
    case KindRole:     return kindIcon(entry->path, entry->isDir);
    case AgeRole:      return entry->mtimeSec ? formatAge(QDateTime::currentSecsSinceEpoch() - entry->mtimeSec) : QString();
    case SizeRole:     return entry->isDir || entry->size < 0 ? QString() : formatSize(entry->size);
    case NameMarkupRole:
        return nameMarkup(baseName(entry->path), m_appliedFilter, m_highlightColor);
    case FullPathRole: return entry->path;
    case FileUrlRole:  return QUrl::fromLocalFile(entry->path);
    case IsDirRole:    return entry->isDir;
    case FileNameRole: return baseName(entry->path);
    }
    return {};
}

QHash<int, QByteArray> FileIndexModel::roleNames() const
{
    return {
        {ParentRole, "parentPath"},
        {KindRole, "kind"},
        {AgeRole, "age"},
        {SizeRole, "sizeText"},
        {NameMarkupRole, "nameMarkup"},
        {FullPathRole, "fullPath"},
        {FileUrlRole, "fileUrl"},
        {FileNameRole, "fileName"},
        {IsDirRole, "isDir"},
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
    if (verboseLogging())
        qInfo() << "ranking self-check:" << (rankingSelfCheck() ? "ok" : "FAILED");
    ensureConfigFiles();
    migrateLegacyCache();
    if (QFileInfo::exists(cacheFilePath())) {
        loadFromCache();
        maybeStartBackgroundUpdate();
    } else {
        rebuild();
    }
}

bool FileIndexModel::rebuildCacheHeadless()
{
    ensureConfigFiles();

    const QStringList programs = indexPrograms();
    if (programs.isEmpty())
        return false;

    QDir().mkpath(cacheHome() + u"/dragshelf"_s);

    // Coalesce overlapping launches: only one background rebuild at a time.
    QLockFile lock(cacheHome() + u"/dragshelf/rebuild.lock"_s);
    lock.setStaleLockTime(15 * 60 * 1000);
    if (!lock.tryLock(0))
        return true;

    const QStringList args = indexArguments();
    QByteArray output;
    bool ok = false;
    for (const QString &program : programs) {
        QProcess proc;
        proc.start(program, args);
        ok = proc.waitForStarted(5000) && proc.waitForFinished(-1)
            && proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0;
        if (ok) {
            output = proc.readAllStandardOutput();
            if (verboseLogging())
                qInfo() << "index: scanned with" << program;
            break;
        }
        if (verboseLogging())
            qInfo() << "index:" << program << "failed:" << proc.errorString()
                    << "exit code" << proc.exitCode();
    }
    if (!ok)
        return false;

    QSaveFile writer(cacheFilePath());
    if (!writer.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;

    QSet<QString> seen;
    const QList<QByteArray> lines = output.split('\n');
    for (QByteArray raw : lines) {
        if (raw.endsWith('\r'))
            raw.chop(1);
        if (raw.isEmpty())
            continue;
        const QString path = QString::fromUtf8(raw);
        if (seen.contains(path))
            continue;
        seen.insert(path);
        writer.write(raw + '\n');
    }
    return writer.commit();
}

void FileIndexModel::setFilter(const QString &text)
{
    parseFilterText(text, &m_filter, &m_category);
    // Filtering needs a frozen snapshot; defer until the build finishes.
    if (!m_frozen)
        return;
    if (m_filterApplied && m_filter == m_appliedFilter
        && m_category == m_appliedCategory) {
        return;
    }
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
        QElapsedTimer timer;
        timer.start();
        QFile file(cacheFilePath());
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            // Cache vanished between the exists() check and open: rebuild.
            QMetaObject::invokeMethod(this, [this] { rebuild(); }, Qt::QueuedConnection);
            return;
        }

        const QString home = indexRoot();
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
            Entry entry;
            entry.path = path;
            staged.push_back(std::move(entry));
        }
        const qint64 readMs = timer.elapsed();
        // One stat per entry dominates the load; spread it over the thread pool.
        QtConcurrent::blockingMap(staged, [&home](Entry &entry) { entry = makeEntry(entry.path, home); });
        const qint64 statMs = timer.elapsed() - readMs;
        std::sort(staged.begin(), staged.end(), entryLess);
        if (verboseLogging())
            qInfo() << "timing: cache" << staged.size() << "entries ranked in" << timer.elapsed()
                    << "ms (read" << readMs << "ms, stat" << statMs << "ms)";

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
    // Drop a scan that is still running: its signals would otherwise feed the
    // new build's buffers and commit its cache early.
    stopIndexProcess();
    m_batchBuf.clear();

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

    const QStringList programs = indexPrograms();
    if (programs.isEmpty()) {
        setRebuilding(false);
        emit errorOccurred(u"fd not found — install with: sudo pacman -S fd"_s);
        return;
    }

    m_cacheWriter = std::make_unique<QSaveFile>(cacheFilePath());
    if (!m_cacheWriter->open(QIODevice::WriteOnly | QIODevice::Text))
        m_cacheWriter.reset();
    m_seen = std::make_unique<QSet<QString>>();
    runIndexProgram(gen, programs, indexArguments());
}

void FileIndexModel::runIndexProgram(quint64 gen, const QStringList &programs, const QStringList &args)
{
    m_fdBuf.clear();
    m_fdProc = new QProcess(this);

    connect(m_fdProc, &QProcess::readyRead, this, [this] { drainFd(); });
    // finished() is never emitted when the program can't be launched.
    connect(m_fdProc, &QProcess::errorOccurred, this,
            [this, gen, programs, args](QProcess::ProcessError error) {
                if (error == QProcess::FailedToStart)
                    indexProgramDone(gen, programs, args, u"failed to launch"_s);
            });
    connect(m_fdProc, &QProcess::finished, this,
            [this, gen, programs, args](int code, QProcess::ExitStatus status) {
                const bool ok = status == QProcess::NormalExit && code == 0;
                indexProgramDone(gen, programs, args,
                                 ok ? QString() : u"exited abnormally (%1)"_s.arg(code));
            });

    m_fdProc->start(programs.first(), args);
}

void FileIndexModel::indexProgramDone(quint64 gen, const QStringList &programs,
                                      const QStringList &args, const QString &failure)
{
    const bool ok = failure.isEmpty();
    if (ok && !m_fdBuf.isEmpty()) // trailing line without newline
        consumeFdLine(m_fdBuf);
    m_fdBuf.clear(); // after a failure this may be half a path
    flushBatchBuffer();
    m_fdProc->deleteLater();
    m_fdProc = nullptr;

    if (verboseLogging()) {
        if (ok)
            qInfo() << "index: scanned with" << programs.first();
        else
            qInfo() << "index:" << programs.first() << failure;
    }
    if (!ok && programs.size() > 1) {
        // Rows already delivered are valid paths; m_seen drops the repeats.
        runIndexProgram(gen, programs.mid(1), args);
        return;
    }

    if (m_cacheWriter) {
        if (ok)
            m_cacheWriter->commit();
        else
            m_cacheWriter->cancelWriting();
        m_cacheWriter.reset();
    }
    m_seen.reset();
    setRebuilding(false);
    if (!ok)
        emit errorOccurred(QFileInfo(programs.first()).fileName() + u' ' + failure);
    finishBuild(gen); // freeze whatever made it through
}

void FileIndexModel::stopIndexProcess()
{
    if (!m_fdProc)
        return;
    m_fdProc->disconnect(this);
    m_fdProc->kill();
    m_fdProc->waitForFinished(1000);
    m_fdProc->deleteLater();
    m_fdProc = nullptr;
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
    m_batchBuf.append(makeEntry(path, indexRoot()));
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

    // The finder's parallel walk yields entries in an unstable order (two runs can
    // disagree), so rank here exactly like loadFromCache() does. Recently
    // touched user files land on top; generated/build trees are demoted.
    // applyFilter() below rebuilds m_rows against this ranked snapshot.
    // The cache loader already sorted; only finder output needs it.
    const bool resorted = !std::is_sorted(m_staging.begin(), m_staging.end(), entryLess);
    if (resorted)
        std::sort(m_staging.begin(), m_staging.end(), entryLess);

    m_entries = std::make_shared<const std::vector<Entry>>(std::move(m_staging));
    m_staging.clear();
    m_staging.shrink_to_fit();
    m_frozen = true;

    if (!m_ready) {
        m_ready = true;
        emit readyChanged();
    }
    emit countsChanged();

    if (!m_filterApplied || m_appliedFilter != m_filter
        || m_appliedCategory != m_category) {
        // Rows were streamed as identity indices in snapshot order: when that
        // order still holds and nothing is filtered, skip the reset+restream.
        if (!resorted && m_filter.isEmpty() && m_category.isEmpty()
            && m_rows.size() == m_entries->size()) {
            m_appliedFilter = m_filter;
            m_appliedCategory = m_category;
            m_filterApplied = true;
        } else {
            applyFilter();
        }
    }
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
    m_appliedCategory = m_category;
    m_filterApplied = true;

    const quint64 gen = ++m_generation;
    resetRows();

    if (!m_entries)
        return;
    const auto snapshot = m_entries; // workers keep it alive even across rebuilds
    const int total = int(snapshot->size());

    QThreadPool::globalInstance()->start(
        [this, gen, snapshot, filter = m_filter, category = m_category, total]() mutable {
            if (filter.isEmpty() && category.isEmpty()) {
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

            QElapsedTimer timer;
            timer.start();
            const QString needle = filter.toLower();
            const QString home = indexRoot();
            std::vector<std::pair<int, int>> scored; // (score, index)
            scored.reserve(size_t(total / 8 + 16));
            for (int i = 0; i < total; ++i) {
                if ((i & 0xFFF) == 0 && gen != m_generation.load())
                    return;
                const Entry &entry = (*snapshot)[size_t(i)];
                if (!category.isEmpty() && !categoryMatches(category, entry))
                    continue;
                int s = 0;
                if (!matchEntry(needle, entry, home, &s))
                    continue;
                scored.emplace_back(s, i);
            }
            std::sort(scored.begin(), scored.end(), [&snapshot](const auto &a, const auto &b) {
                if (a.first != b.first)
                    return a.first > b.first;
                // Equal fuzzy scores: show the more recent/useful file first.
                return entryLess((*snapshot)[size_t(a.second)], (*snapshot)[size_t(b.second)]);
            });
            if (verboseLogging())
                qInfo() << "timing: filter" << filter << "->" << scored.size() << "matches in"
                        << timer.nsecsElapsed() / 1000 << "us";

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
    if (path.isEmpty())
        return;

    // Terminal-required handlers (text editors like micro/nano are the common
    // case) need a real terminal; xdg-open just runs them headless and they
    // die with "open /dev/tty: no such device or address".
    const QMimeDatabase mimeDb;
    const QString mimeType =
        mimeDb.mimeTypeForFile(path, QMimeDatabase::MatchDefault).name();
    const QString desktopFile = defaultDesktopFile(mimeType);
    const DesktopEntry entry =
        desktopFile.isEmpty() ? DesktopEntry{} : readDesktopEntry(desktopFile);
    if (verboseLogging()) {
        qInfo() << "open:" << path << "mime" << mimeType << "desktop" << desktopFile
                << "terminal" << entry.terminal << "exec" << entry.exec;
    }

    // If we resolved a desktop handler, prefer launching it directly so we
    // can honor Terminal=true and log launch failures deterministically.
    if (!desktopFile.isEmpty() && !entry.exec.trimmed().isEmpty()) {
        const QStringList command = expandExec(entry.exec, path, desktopFile, entry);
        if (verboseLogging())
            qInfo() << "open: expanded command" << command;

        if (entry.terminal) {
            if (launchInTerminal(command))
                return;
            if (verboseLogging())
                qInfo() << "open: terminal launch failed, falling back";
        } else {
            if (launchDetachedCommand(command))
                return;
            if (verboseLogging())
                qInfo() << "open: desktop handler launch failed, falling back";
        }
    }

    const QUrl url = QUrl::fromLocalFile(path);
    if (verboseLogging())
        qInfo() << "open: falling back to QDesktopServices for" << path;
    if (!QDesktopServices::openUrl(url)) {
        if (verboseLogging())
            qInfo() << "open: QDesktopServices failed for" << path;
        // Fallbacks in case the desktop integration is missing.
        if (QProcess::startDetached(u"gio"_s, {u"open"_s, path})) {
            if (verboseLogging())
                qInfo() << "open: launched gio open" << path;
            return;
        }
        if (verboseLogging())
            qInfo() << "open: gio open failed, trying xdg-open" << path;
        if (!QProcess::startDetached(u"xdg-open"_s, {path}) && verboseLogging())
            qInfo() << "open: xdg-open failed for" << path;
    }
}

void FileIndexModel::openContainingFolderAt(int row)
{
    const Entry *entry = entryPtr(row);
    if (!entry)
        return;

    // A directory is its own location; a file reveals the directory holding it.
    const QString target =
        entry->isDir ? entry->path : QFileInfo(entry->path).absolutePath();
    if (target.isEmpty())
        return;

    if (verboseLogging())
        qInfo() << "reveal:" << entry->path << "->" << target;

    // Resolve the file manager through xdg-mime and launch it ourselves
    // instead of using QDesktopServices: with xdg-desktop-portal enabled,
    // openUrl() reports success once the async OpenURI request is submitted,
    // even when no handler appears. Going through the .desktop Exec also lets
    // us log launch failures deterministically.
    const QString desktopFile = defaultDesktopFile(u"inode/directory"_s);
    if (!desktopFile.isEmpty()) {
        const DesktopEntry entry = readDesktopEntry(desktopFile);
        if (!entry.exec.trimmed().isEmpty()) {
            const QStringList command = expandExec(entry.exec, target, desktopFile, entry);
            if (verboseLogging())
                qInfo() << "reveal: handler" << desktopFile << "command" << command;
            if (entry.terminal ? launchInTerminal(command) : launchDetachedCommand(command))
                return;
            if (verboseLogging())
                qInfo() << "reveal: handler launch failed, falling back";
        }
    }

    if (verboseLogging())
        qInfo() << "reveal: no usable xdg-mime handler, trying gio open";
    if (QProcess::startDetached(u"gio"_s, {u"open"_s, target}))
        return;

    if (verboseLogging())
        qInfo() << "reveal: gio open failed, trying xdg-open";
    if (!QProcess::startDetached(u"xdg-open"_s, {target}) && verboseLogging())
        qInfo() << "reveal: xdg-open failed for" << target;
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
    if (verboseLogging())
        qInfo() << "index: rebuilding" << on;
    emit rebuildingChanged();
}
