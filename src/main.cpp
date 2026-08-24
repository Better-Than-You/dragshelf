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
    QGuiApplication::setDesktopFileName(u"caelestia-file-search"_s);
    QGuiApplication::setOrganizationName(u"caelestia"_s);

    QQuickStyle::setStyle(u"Basic"_s);

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Caelestia.FileSearch", "Main");

    return app.exec();
}
