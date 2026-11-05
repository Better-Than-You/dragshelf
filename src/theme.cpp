#include "theme.h"

#include <QQmlEngine>

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>

using namespace Qt::Literals::StringLiterals;

Theme* Theme::s_instance = nullptr;

Theme* Theme::create(QQmlEngine* engine, QJSEngine*)
{
    // QML_SINGLETON contract: the engine must not garbage-collect us.
    Q_ASSERT(s_instance);
    engine->setObjectOwnership(s_instance, QQmlEngine::CppOwnership);
    return s_instance;
}

Theme* Theme::instance()
{
    if (!s_instance)
        s_instance = new Theme();
    return s_instance;
}

Theme::Theme(QObject* parent)
    : QObject(parent)
{
    loadScheme();
    loadShellConfig();
    loadDragshelfConfig();

    m_titleLarge *= m_fontScale;
    m_titleMedium *= m_fontScale;
    m_bodyMedium *= m_fontScale;
    m_bodySmall *= m_fontScale;
    m_labelLarge *= m_fontScale;
    m_labelMedium *= m_fontScale;
    m_labelSmall *= m_fontScale;
    m_monoSmall *= m_fontScale;
    m_monoMedium *= m_fontScale;
    m_iconSmall *= m_fontScale;
    m_iconMedium *= m_fontScale;
    m_iconLarge *= m_fontScale;
}

QColor Theme::color(const QString& name, const QString& fallback) const
{
    const auto it = m_colours.constFind(name);
    // setNamedColour accepts both #RRGGBB (scheme values) and #AARRGGBB
    // (caller fallbacks), keyed by string length.
    if (it != m_colours.end())
        return QColor(u'#' + it.value().toString());
    return QColor(fallback);
}

QString Theme::readFile(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll());
}

void Theme::loadScheme()
{
    const QString stateHome = qEnvironmentVariable("XDG_STATE_HOME",
        QDir::home().filePath(u".local/state"_s));
    const QString data = readFile(stateHome + u"/caelestia/scheme.json"_s);
    if (data.isEmpty())
        return;

    const QJsonObject obj = QJsonDocument::fromJson(data.toUtf8()).object();
    const QJsonObject colours = obj.value(u"colours"_s).toObject();
    if (colours.isEmpty())
        return;

    for (auto it = colours.constBegin(); it != colours.constEnd(); ++it)
        m_colours.insert(it.key(), it.value().toString());

    m_light = obj.value(u"mode"_s).toString() == u"light";
    m_shellAvailable = true;
}

void Theme::loadShellConfig()
{
    const QString configHome = qEnvironmentVariable("XDG_CONFIG_HOME",
        QDir::home().filePath(u".config"_s));
    const QString data = readFile(configHome + u"/caelestia/shell.json"_s);
    if (data.isEmpty())
        return;

    const QJsonObject appearance = QJsonDocument::fromJson(data.toUtf8())
                                       .object()
                                       .value(u"appearance"_s)
                                       .toObject();

    // Font overrides; empty family strings keep the plugin defaults.
    const QJsonObject fonts = appearance.value(u"fonts"_s).toObject();
    m_fontScale = fonts.value(u"scale"_s).toDouble(1);
    const QString bodyFamily = fonts.value(u"body"_s).toObject().value(u"family"_s).toString();
    if (!bodyFamily.isEmpty())
        m_sansFamily = bodyFamily;
    const QString monoFamily = fonts.value(u"mono"_s).toObject().value(u"family"_s).toString();
    if (!monoFamily.isEmpty())
        m_monoFamily = monoFamily;

    const auto scale = [&appearance](const char* section) {
        return appearance.value(QLatin1String(section)).toObject().value(u"scale"_s).toDouble(1);
    };
    const qreal paddingScale = scale("padding");
    const qreal roundingScale = scale("rounding");
    const qreal spacingScale = scale("spacing");

    // Token base values match the shell plugin's defaults.
    m_padExtraSmall = static_cast<int>(4 * paddingScale);
    m_padSmall = static_cast<int>(8 * paddingScale);
    m_padMedium = static_cast<int>(12 * paddingScale);
    m_padLarge = static_cast<int>(16 * paddingScale);
    m_roundExtraSmall = static_cast<int>(4 * roundingScale);
    m_roundSmall = static_cast<int>(8 * roundingScale);
    m_roundMedium = static_cast<int>(12 * roundingScale);
    m_roundLarge = static_cast<int>(16 * roundingScale);
    m_roundExtraLarge = static_cast<int>(28 * roundingScale);
    m_roundFull = static_cast<int>(9999 * roundingScale);
    m_spacingExtraSmall = static_cast<int>(4 * spacingScale);
    m_spacingSmall = static_cast<int>(8 * spacingScale);
    m_spacingMedium = static_cast<int>(12 * spacingScale);
    m_spacingLarge = static_cast<int>(16 * spacingScale);

    const QJsonObject transparency = appearance.value(u"transparency"_s).toObject();
    m_transparencyEnabled = transparency.value(u"enabled"_s).toBool(false);
    m_transparencyBase = std::clamp(transparency.value(u"base"_s).toDouble(0.85), 0.0, 1.0);

    const qreal animScale = appearance.value(u"anim"_s).toObject()
                                .value(u"durations"_s).toObject()
                                .value(u"scale"_s).toDouble(1);
    m_animScale = std::clamp(animScale, 0.1, 3.0);
}

// DragShelf's own config.json can override the shell's transparency setting.
// The schema mirrors appearance.transparency in the shell config:
//   "transparency": { "enabled": true, "base": 0.85 }
// `base` is the surface opacity (0 = invisible, 1 = fully opaque).
void Theme::loadDragshelfConfig()
{
    const QString configHome = qEnvironmentVariable("XDG_CONFIG_HOME",
        QDir::home().filePath(u".config"_s));
    const QString data = readFile(configHome + u"/dragshelf/config.json"_s);
    if (data.isEmpty())
        return;

    const QJsonValue value = QJsonDocument::fromJson(data.toUtf8())
                                 .object()
                                 .value(u"transparency"_s);
    if (!value.isObject())
        return;

    const QJsonObject transparency = value.toObject();
    m_transparencyEnabled = transparency.value(u"enabled"_s).toBool(m_transparencyEnabled);
    m_transparencyBase = std::clamp(
        transparency.value(u"base"_s).toDouble(m_transparencyBase), 0.0, 1.0);
}
