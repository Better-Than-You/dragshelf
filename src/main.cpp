#include "fileindexmodel.h"
#include "theme.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::Literals::StringLiterals;

namespace {

// Single-instance plumbing lives in the per-login runtime directory so the
// lock/socket are scoped to this user and cleaned up on logout. Fall back to
// the temp dir on systems without XDG_RUNTIME_DIR.
QString runtimeDir()
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (dir.isEmpty())
        dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    if (dir.isEmpty())
        dir = QDir::tempPath();
    QDir().mkpath(dir);
    return dir;
}

QString instanceLockPath()
{
    return runtimeDir() + u"/dragshelf.lock"_s;
}

QString instanceSocketPath()
{
    return runtimeDir() + u"/dragshelf.sock"_s;
}

// Bring the already-running palette forward. Wayland leaves focus policy to
// the compositor, so this is best-effort: raise the window and ask for
// activation.
void activateExistingInstance(QQmlApplicationEngine *engine)
{
    for (QObject *object : engine->rootObjects()) {
        if (auto *window = qobject_cast<QQuickWindow *>(object)) {
            window->show();
            window->raise();
            window->requestActivate();
            return;
        }
    }
}

} // namespace

int main(int argc, char *argv[])
{
    QElapsedTimer launchTimer;
    launchTimer.start();
    qputenv("QT_WAYLAND_DISABLE_WINDOWDECORATION", "1");

    // Background index refresh spawned by a running palette. Stay headless:
    // creating a QGuiApplication here would try to connect to the compositor
    // for no reason.
    if (std::any_of(argv + 1, argv + argc,
                    [](const char *arg) { return qstrcmp(arg, "--rebuild-index") == 0; })) {
        QCoreApplication app(argc, argv);
        QCoreApplication::setApplicationName(u"dragshelf"_s);
        return FileIndexModel::rebuildCacheHeadless() ? 0 : 1;
    }

    // The retired fuzzel script exported LC_CTYPE=en_US.UTF-8 for the same
    // reason: xkbcommon can't find a Compose table for exotic non-UTF-8
    // locales (e.g. en_IN.ISO8859-1) and spams errors on every launch.
    const auto hasUtf8 = [](const QByteArray &locale) {
        const QString value = QString::fromLatin1(locale).toLower();
        return value.contains("utf-8") || value.contains("utf8");
    };
    QByteArray activeLocale = qgetenv("LC_ALL"); // standard precedence
    if (activeLocale.isEmpty())
        activeLocale = qgetenv("LC_CTYPE");
    if (activeLocale.isEmpty())
        activeLocale = qgetenv("LANG");
    if (!hasUtf8(activeLocale)) {
        // LC_ALL overrides LC_CTYPE wherever set, so write both.
        qputenv("LC_ALL", "C.UTF-8");
        qputenv("LC_CTYPE", "C.UTF-8");
    }

    // Exactly one palette per user session. Acquire the lock before creating
    // QGuiApplication so a duplicate launch never connects to the compositor:
    // it pokes the running instance over the runtime socket and exits.
    QLockFile instanceLock(instanceLockPath());
    const bool haveInstanceLock = instanceLock.tryLock(0);
    if (!haveInstanceLock) {
        if (instanceLock.error() == QLockFile::LockFailedError) {
            QLocalSocket socket;
            socket.connectToServer(instanceSocketPath());
            if (socket.waitForConnected(300)) {
                socket.write("activate\n");
                socket.flush();
                socket.waitForBytesWritten(300);
                socket.disconnectFromServer();
            }
            return 0; // a palette is already running
        }
        // Don't make the palette unusable just because the lock file couldn't
        // be created (read-only runtime dir and similar).
        qWarning() << "dragshelf: could not create instance lock:" << instanceLock.error();
    }

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(u"dragshelf"_s);
    QGuiApplication::setApplicationVersion(QT_VERSION_STR);
    QGuiApplication::setOrganizationName(u"dragshelf"_s);
    // No setDesktopFileName(): the Wayland app_id falls back to the
    // application name ("dragshelf", so Hyprland window rules match), and Qt
    // skips its xdg-desktop-portal app registration, which previously logged
    // "Failed to register with host portal" noise and required shipping a
    // .desktop file.

    QQuickStyle::setStyle(u"Basic"_s);

    // Bundle the Astra Suite typography so the M3 palette keeps its intended
    // voice even when these families are absent from the host's fontconfig.
    const QStringList bundledFonts {
        u":/DragShelf/assets/fonts/GoogleSansFlex.ttf"_s,
        u":/DragShelf/assets/fonts/MaterialSymbolsRounded.ttf"_s,
    };
    for (const QString &path : bundledFonts) {
        if (QFontDatabase::addApplicationFont(path) < 0)
            qWarning() << "dragshelf: failed to load bundled font" << path;
    }

    QQmlApplicationEngine engine;
    // Instantiate before loading QML: the Theme singleton parses the shell's
    // scheme/config synchronously so Main.qml sees final values on first bind.
    Theme::instance();
    // The QML module is embedded in this binary (qrc:/DragShelf), but without
    // this path the engine only finds it via a filesystem qmldir baked next to
    // the build tree — installed copies would die with 'Module contains no type
    // named Main'. Scan the resource root too.
    engine.addImportPath(u"qrc:/"_s);
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("DragShelf", "Main");

    if (QCoreApplication::arguments().contains(u"--verbose"_s)) {
        qInfo() << "timing: QML loaded at" << launchTimer.elapsed() << "ms";
        for (QObject *object : engine.rootObjects()) {
            if (auto *window = qobject_cast<QQuickWindow *>(object)) {
                QObject::connect(window, &QQuickWindow::frameSwapped, window, [launchTimer, window] {
                    qInfo() << "timing: first frame at" << launchTimer.elapsed() << "ms";
                    QObject::disconnect(window, &QQuickWindow::frameSwapped, window, nullptr);
                });
            }
        }
    }

    // The lock makes us the only live palette, so any leftover socket is from
    // a crashed run and safe to reclaim.
    QLocalServer instanceServer;
    if (haveInstanceLock) {
        QObject::connect(&instanceServer, &QLocalServer::newConnection, &app, [&engine, &instanceServer] {
            while (QLocalSocket *socket = instanceServer.nextPendingConnection()) {
                socket->readAll();
                socket->disconnectFromServer();
                socket->deleteLater();
                activateExistingInstance(&engine);
            }
        });
        QLocalServer::removeServer(instanceSocketPath());
        if (!instanceServer.listen(instanceSocketPath()))
            qWarning() << "dragshelf: failed to open instance socket:"
                       << instanceServer.errorString();
    }

    return app.exec();
}
