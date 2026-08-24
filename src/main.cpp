#include "theme.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>

using namespace Qt::Literals::StringLiterals;

int main(int argc, char *argv[])
{
    qputenv("QT_WAYLAND_DISABLE_WINDOWDECORATION", "1");

    // The legacy fuzzel script exported LC_CTYPE=en_US.UTF-8 for the same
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

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(u"caelestia-file-search"_s);
    QGuiApplication::setApplicationVersion(QT_VERSION_STR);
    QGuiApplication::setOrganizationName(u"caelestia"_s);
    // No setDesktopFileName(): the Wayland app_id falls back to the
    // application name (still "caelestia-file-search", so Hyprland window
    // rules match), and Qt skips its xdg-desktop-portal app registration,
    // which previously logged "Failed to register with host portal" noise
    // and required shipping a .desktop file.

    QQuickStyle::setStyle(u"Basic"_s);

    QQmlApplicationEngine engine;
    // Instantiate before loading QML: the Theme singleton parses the shell's
    // scheme/config synchronously so Main.qml sees final values on first bind.
    Theme::instance();
    // The QML module is embedded in this binary (qrc:/Caelestia/FileSearch),
    // but without this path the engine only finds it via a filesystem qmldir
    // baked next to the build tree — installed copies would die with
    // 'Module contains no type named Main'. Scan the resource root too.
    engine.addImportPath(u"qrc:/"_s);
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Caelestia.FileSearch", "Main");

    return app.exec();
}
