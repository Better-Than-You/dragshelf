#pragma once

#include <QColor>
#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QQmlEngine>
#include <qqmlintegration.h>

// Discovers the caelestia shell's wallpaper-generated Material 3 scheme and
// appearance settings at startup so this palette renders with the same
// colours/fonts/padding conventions as the shell around it.
//
// Sources (all optional):
//   $XDG_STATE_HOME/caelestia/scheme.json   - generated scheme (Colours.qml watches this file)
//   $XDG_CONFIG_HOME/caelestia/shell.json   - shell config (fonts, padding/rounding/spacing scales)
//
// When a source is missing or malformed the corresponding accessors fall back
// to the same defaults the shell plugin ships (GoogleSansFlex/CaskaydiaCove,
// token sizes 4/8/12/16...) or, for colours, to caller-supplied fallbacks so
// the standalone palette still looks coherent outside a caelestia session.
class Theme : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // True when scheme.json was found and parsed; false means the palette is
    // running without the shell and QML should rely on its own fallbacks.
    Q_PROPERTY(bool shellAvailable READ shellAvailable CONSTANT FINAL)
    Q_PROPERTY(bool light READ light CONSTANT FINAL)
    Q_PROPERTY(QString sansFamily READ sansFamily CONSTANT FINAL)
    Q_PROPERTY(QString monoFamily READ monoFamily CONSTANT FINAL)

    // Point sizes mirroring Tokens.font styles (body.small, label.small,
    // mono.small, mono.medium), already multiplied by appearance.fonts.scale.
    Q_PROPERTY(qreal bodySmall READ bodySmall CONSTANT FINAL)
    Q_PROPERTY(qreal labelSmall READ labelSmall CONSTANT FINAL)
    Q_PROPERTY(qreal monoSmall READ monoSmall CONSTANT FINAL)
    Q_PROPERTY(qreal monoMedium READ monoMedium CONSTANT FINAL)

    // Padding/rounding/spacing tokens (extraSmall=4, small=8, medium=12,
    // large=16; rounding.extraLarge=28) scaled by the matching shell scales.
    Q_PROPERTY(int padSmall READ padSmall CONSTANT FINAL)
    Q_PROPERTY(int padMedium READ padMedium CONSTANT FINAL)
    Q_PROPERTY(int padLarge READ padLarge CONSTANT FINAL)
    Q_PROPERTY(int roundSmall READ roundSmall CONSTANT FINAL)
    Q_PROPERTY(int roundExtraLarge READ roundExtraLarge CONSTANT FINAL)
    Q_PROPERTY(int spacingSmall READ spacingSmall CONSTANT FINAL)

    // Layer-shell style transparency from appearance.transparency; disabled in
    // most setups, in which case surfaces stay fully opaque.
    Q_PROPERTY(bool transparencyEnabled READ transparencyEnabled CONSTANT FINAL)
    Q_PROPERTY(qreal transparencyBase READ transparencyBase CONSTANT FINAL)

public:
    static Theme* create(QQmlEngine* engine, QJSEngine*);
    static Theme* instance();

    [[nodiscard]] bool shellAvailable() const { return m_shellAvailable; }
    [[nodiscard]] bool light() const { return m_light; }
    [[nodiscard]] QString sansFamily() const { return m_sansFamily; }
    [[nodiscard]] QString monoFamily() const { return m_monoFamily; }
    [[nodiscard]] qreal bodySmall() const { return m_bodySmall; }
    [[nodiscard]] qreal labelSmall() const { return m_labelSmall; }
    [[nodiscard]] qreal monoSmall() const { return m_monoSmall; }
    [[nodiscard]] qreal monoMedium() const { return m_monoMedium; }
    [[nodiscard]] int padSmall() const { return m_padSmall; }
    [[nodiscard]] int padMedium() const { return m_padMedium; }
    [[nodiscard]] int padLarge() const { return m_padLarge; }
    [[nodiscard]] int roundSmall() const { return m_roundSmall; }
    [[nodiscard]] int roundExtraLarge() const { return m_roundExtraLarge; }
    [[nodiscard]] int spacingSmall() const { return m_spacingSmall; }
    [[nodiscard]] bool transparencyEnabled() const { return m_transparencyEnabled; }
    [[nodiscard]] qreal transparencyBase() const { return m_transparencyBase; }

    // Scheme colour by M3 role name ("surfaceContainerHigh", "onSurface",
    // "secondaryContainer"...). Falls back when unset; fallback strings use
    // #AARRGGBB so legacy fuzzel-matching literals survive verbatim.
    Q_INVOKABLE QColor color(const QString& name, const QString& fallback = {}) const;

private:
    explicit Theme(QObject* parent = nullptr);

    void loadScheme();
    void loadShellConfig();

    static QString readFile(const QString& path);

    bool m_shellAvailable = false;
    bool m_light = false;
    QString m_sansFamily = QStringLiteral("GoogleSansFlex");
    QString m_monoFamily = QStringLiteral("CaskaydiaCove NF");
    qreal m_fontScale = 1;
    qreal m_bodySmall = 12;
    qreal m_labelSmall = 11;
    qreal m_monoSmall = 12;
    qreal m_monoMedium = 14;
    int m_padSmall = 8;
    int m_padMedium = 12;
    int m_padLarge = 16;
    int m_roundSmall = 8;
    int m_roundExtraLarge = 28;
    int m_spacingSmall = 8;
    bool m_transparencyEnabled = false;
    qreal m_transparencyBase = 0.85;
    QVariantMap m_colours;

    static Theme* s_instance;
};
