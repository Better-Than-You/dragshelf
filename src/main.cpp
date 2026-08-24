#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>

using namespace Qt::Literals::StringLiterals;

int main(int argc, char *argv[])
{
    qputenv("QT_WAYLAND_DISABLE_WINDOWDECORATION", "1");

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
