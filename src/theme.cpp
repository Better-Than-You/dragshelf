#include "theme.h"

#include <QQmlEngine>

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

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
    loadShellConfig();
    loadScheme(loadDragshelfConfig());
    loadCompositorFrame();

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

static QString configHome()
{
    return qEnvironmentVariable("XDG_CONFIG_HOME", QDir::home().filePath(u".config"_s));
}

// DragShelf's own config dir; DRAGSHELF_HOME (demo sandbox) relocates it,
// shell schemes and the niri frame still come from the real config.
static QString dragshelfConfigDir()
{
    const QString demo = qEnvironmentVariable("DRAGSHELF_HOME");
    return (demo.isEmpty() ? configHome() : demo + u"/.config"_s) + u"/dragshelf"_s;
}

// Accepts caelestia ({"mode","colours":{camelCase: "rrggbb"}}) and DMS
// ({"mode","colors":{"dark"|"light":{snake_case: "#rrggbb"}}}) shapes and
// normalises keys to camelCase and values to bare hex.
bool Theme::loadColourFile(const QString& path)
{
    const QString data = readFile(path);
    if (data.isEmpty())
        return false;

    const QJsonObject obj = QJsonDocument::fromJson(data.toUtf8()).object();
    const bool light = obj.value(u"mode"_s).toString() == u"light";
    QJsonObject colours = obj.value(u"colours"_s).toObject();
    if (colours.isEmpty())
        colours = obj.value(u"colors"_s).toObject().value(light ? u"light"_s : u"dark"_s).toObject();

    QVariantMap parsed;
    for (auto it = colours.constBegin(); it != colours.constEnd(); ++it) {
        QString key;
        bool upper = false;
        for (const QChar c : it.key()) {
            if (c == u'_') { upper = true; continue; }
            key += upper ? c.toUpper() : c;
            upper = false;
        }
        QString value = it.value().toString();
        if (value.startsWith(u'#'))
            value.remove(0, 1);
        if (QColor::isValidColorName(u'#' + value))
            parsed.insert(key, value);
    }
    if (parsed.isEmpty())
        return false;

    m_colours = parsed;
    m_light = light;
    return true;
}

void Theme::loadScheme(const QString& theme)
{
    if (theme == u"default")
        return;

    if (theme != u"auto") {
        if (loadColourFile(dragshelfConfigDir() + u"/themes/"_s + theme + u".json"_s)
            || loadColourFile(u":/DragShelf/themes/"_s + theme + u".json"_s))
            m_source = u"palette:"_s + theme;
        else
            qWarning("theme: palette \"%s\" not found, using default", qPrintable(theme));
        return;
    }

    const QString dms = qEnvironmentVariable("XDG_CACHE_HOME", QDir::home().filePath(u".cache"_s))
        + u"/dms/dms-colors.json"_s;
    const QString caelestia = qEnvironmentVariable("XDG_STATE_HOME",
                                  QDir::home().filePath(u".local/state"_s))
        + u"/caelestia/scheme.json"_s;

    // Desktop decides which shell's scheme is tried first.
    const bool niri = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower()
                          .split(u':').contains(u"niri"_s);
    const QList<std::pair<QString, QString>> sources = niri
        ? QList<std::pair<QString, QString>> { { u"dms"_s, dms }, { u"caelestia"_s, caelestia } }
        : QList<std::pair<QString, QString>> { { u"caelestia"_s, caelestia }, { u"dms"_s, dms } };
    for (const auto& [name, path] : sources) {
        if (loadColourFile(path)) {
            m_source = name;
            return;
        }
    }
}

void Theme::loadShellConfig()
{
    const QString data = readFile(configHome() + u"/caelestia/shell.json"_s);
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

// niri+DMS clips every window to a rounded rect (window-rule in the
// DMS-generated layout.kdl) and draws its focus ring around that shape.
void Theme::loadCompositorFrame()
{
    if (!qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower().split(u':').contains(u"niri"_s))
        return;
    static const QRegularExpression re(u"^\\s*geometry-corner-radius\\s+([0-9.]+)"_s,
                                       QRegularExpression::MultilineOption);
    const auto m = re.match(readFile(configHome() + u"/niri/dms/layout.kdl"_s));
    if (m.hasMatch())
        m_frameRadius = qRound(m.captured(1).toDouble());
}

// DragShelf's own config.json can override the shell's transparency setting.
// The schema mirrors appearance.transparency in the shell config:
//   "transparency": { "enabled": true, "base": 0.85 }
// `base` is the surface opacity (0 = invisible, 1 = fully opaque).
// Returns the "theme" value ("auto" when unset).
QString Theme::loadDragshelfConfig()
{
    const QString data = readFile(dragshelfConfigDir() + u"/config.json"_s);
    const QJsonObject obj = QJsonDocument::fromJson(data.toUtf8()).object();
    const QString theme = obj.value(u"theme"_s).toString(u"auto"_s).trimmed();

    const QJsonValue value = obj.value(u"transparency"_s);
    if (value.isObject()) {
        const QJsonObject transparency = value.toObject();
        m_transparencyEnabled = transparency.value(u"enabled"_s).toBool(m_transparencyEnabled);
        m_transparencyBase = std::clamp(
            transparency.value(u"base"_s).toDouble(m_transparencyBase), 0.0, 1.0);
    }
    return theme.isEmpty() ? u"auto"_s : theme;
}
