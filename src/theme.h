#pragma once

#include <QColor>
#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QQmlEngine>
#include <qqmlintegration.h>

// Discovers the desktop shell's wallpaper-generated Material 3 scheme and
// appearance settings at startup so this palette renders with the same
// colours/fonts/padding conventions as the shell around it.
//
// Sources (all optional):
//   config.json "theme"                     - "auto" (default), "default", or a palette name
//                                             (dragshelf/themes/<name>.json, then bundled)
//   $XDG_CACHE_HOME/dms/dms-colors.json     - DMS scheme (tried first on niri)
//   $XDG_STATE_HOME/caelestia/scheme.json   - caelestia scheme
//   $XDG_CONFIG_HOME/caelestia/shell.json   - shell config (fonts, padding/rounding/spacing scales)
//   $XDG_CONFIG_HOME/dragshelf/config.json  - DragShelf transparency override (enabled/base)
//
// When a source is missing or malformed the corresponding accessors fall back
// to the same defaults the shell plugin ships (GoogleSansFlex/CaskaydiaCove,
// token sizes 4/8/12/16...) or, for colours, to caller-supplied fallbacks so
// the standalone palette still looks coherent outside a caelestia session.
class Theme : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // Where colours came from: "dms", "caelestia", "palette:<name>", or
    // "default" (QML falls back to its built-in M3 baseline).
    Q_PROPERTY(QString source READ source CONSTANT FINAL)
    Q_PROPERTY(bool light READ light CONSTANT FINAL)
    Q_PROPERTY(QString sansFamily READ sansFamily CONSTANT FINAL)
    Q_PROPERTY(QString monoFamily READ monoFamily CONSTANT FINAL)
    Q_PROPERTY(QString iconFamily READ iconFamily CONSTANT FINAL)

    // Point sizes mirroring Tokens.font styles (title.large, body.medium,
    // label.small, mono.small, icon.medium...), already multiplied by
    // appearance.fonts.scale.
    Q_PROPERTY(qreal titleLarge READ titleLarge CONSTANT FINAL)
    Q_PROPERTY(qreal titleMedium READ titleMedium CONSTANT FINAL)
    Q_PROPERTY(qreal bodyMedium READ bodyMedium CONSTANT FINAL)
    Q_PROPERTY(qreal bodySmall READ bodySmall CONSTANT FINAL)
    Q_PROPERTY(qreal labelLarge READ labelLarge CONSTANT FINAL)
    Q_PROPERTY(qreal labelMedium READ labelMedium CONSTANT FINAL)
    Q_PROPERTY(qreal labelSmall READ labelSmall CONSTANT FINAL)
    Q_PROPERTY(qreal monoSmall READ monoSmall CONSTANT FINAL)
    Q_PROPERTY(qreal monoMedium READ monoMedium CONSTANT FINAL)
    Q_PROPERTY(qreal iconSmall READ iconSmall CONSTANT FINAL)
    Q_PROPERTY(qreal iconMedium READ iconMedium CONSTANT FINAL)
    Q_PROPERTY(qreal iconLarge READ iconLarge CONSTANT FINAL)

    // Padding/rounding/spacing tokens (extraSmall=4, small=8, medium=12,
    // large=16; rounding.extraLarge=28) scaled by the matching shell scales.
    Q_PROPERTY(int padExtraSmall READ padExtraSmall CONSTANT FINAL)
    Q_PROPERTY(int padSmall READ padSmall CONSTANT FINAL)
    Q_PROPERTY(int padMedium READ padMedium CONSTANT FINAL)
    Q_PROPERTY(int padLarge READ padLarge CONSTANT FINAL)
    Q_PROPERTY(int roundExtraSmall READ roundExtraSmall CONSTANT FINAL)
    Q_PROPERTY(int roundSmall READ roundSmall CONSTANT FINAL)
    Q_PROPERTY(int roundMedium READ roundMedium CONSTANT FINAL)
    Q_PROPERTY(int roundLarge READ roundLarge CONSTANT FINAL)
    Q_PROPERTY(int roundExtraLarge READ roundExtraLarge CONSTANT FINAL)
    Q_PROPERTY(int roundFull READ roundFull CONSTANT FINAL)
    Q_PROPERTY(int spacingExtraSmall READ spacingExtraSmall CONSTANT FINAL)
    Q_PROPERTY(int spacingSmall READ spacingSmall CONSTANT FINAL)
    Q_PROPERTY(int spacingMedium READ spacingMedium CONSTANT FINAL)
    Q_PROPERTY(int spacingLarge READ spacingLarge CONSTANT FINAL)

    // Surface opacity. `transparency` in DragShelf's config.json wins; when
    // absent this mirrors the shell's appearance.transparency, and when both
    // are missing surfaces stay fully opaque.
    Q_PROPERTY(bool transparencyEnabled READ transparencyEnabled CONSTANT FINAL)
    Q_PROPERTY(qreal transparencyBase READ transparencyBase CONSTANT FINAL)

    // appearance.anim.durations.scale from the shell config; M3 motion
    // durations are multiplied by this so animations match the desktop.
    Q_PROPERTY(qreal animScale READ animScale CONSTANT FINAL)

    // Window frame. On niri with DMS, every window is clipped to
    // `geometry-corner-radius` and gets a focus ring drawn around it, so the
    // palette must use that radius and skip its own outline, or the ring and
    // the panel's rounder corners disagree. compositorFrame is false elsewhere.
    Q_PROPERTY(bool compositorFrame READ compositorFrame CONSTANT FINAL)
    Q_PROPERTY(int frameRadius READ frameRadius CONSTANT FINAL)

public:
    static Theme* create(QQmlEngine* engine, QJSEngine*);
    static Theme* instance();

    [[nodiscard]] QString source() const { return m_source; }
    [[nodiscard]] bool light() const { return m_light; }
    [[nodiscard]] QString sansFamily() const { return m_sansFamily; }
    [[nodiscard]] QString monoFamily() const { return m_monoFamily; }
    [[nodiscard]] QString iconFamily() const { return m_iconFamily; }
    [[nodiscard]] qreal titleLarge() const { return m_titleLarge; }
    [[nodiscard]] qreal titleMedium() const { return m_titleMedium; }
    [[nodiscard]] qreal bodyMedium() const { return m_bodyMedium; }
    [[nodiscard]] qreal bodySmall() const { return m_bodySmall; }
    [[nodiscard]] qreal labelLarge() const { return m_labelLarge; }
    [[nodiscard]] qreal labelMedium() const { return m_labelMedium; }
    [[nodiscard]] qreal labelSmall() const { return m_labelSmall; }
    [[nodiscard]] qreal monoSmall() const { return m_monoSmall; }
    [[nodiscard]] qreal monoMedium() const { return m_monoMedium; }
    [[nodiscard]] qreal iconSmall() const { return m_iconSmall; }
    [[nodiscard]] qreal iconMedium() const { return m_iconMedium; }
    [[nodiscard]] qreal iconLarge() const { return m_iconLarge; }
    [[nodiscard]] int padExtraSmall() const { return m_padExtraSmall; }
    [[nodiscard]] int padSmall() const { return m_padSmall; }
    [[nodiscard]] int padMedium() const { return m_padMedium; }
    [[nodiscard]] int padLarge() const { return m_padLarge; }
    [[nodiscard]] int roundExtraSmall() const { return m_roundExtraSmall; }
    [[nodiscard]] int roundSmall() const { return m_roundSmall; }
    [[nodiscard]] int roundMedium() const { return m_roundMedium; }
    [[nodiscard]] int roundLarge() const { return m_roundLarge; }
    [[nodiscard]] int roundExtraLarge() const { return m_roundExtraLarge; }
    [[nodiscard]] int roundFull() const { return m_roundFull; }
    [[nodiscard]] int spacingExtraSmall() const { return m_spacingExtraSmall; }
    [[nodiscard]] int spacingSmall() const { return m_spacingSmall; }
    [[nodiscard]] int spacingMedium() const { return m_spacingMedium; }
    [[nodiscard]] int spacingLarge() const { return m_spacingLarge; }
    [[nodiscard]] bool transparencyEnabled() const { return m_transparencyEnabled; }
    [[nodiscard]] qreal transparencyBase() const { return m_transparencyBase; }
    [[nodiscard]] qreal animScale() const { return m_animScale; }
    [[nodiscard]] bool compositorFrame() const { return m_frameRadius >= 0; }
    [[nodiscard]] int frameRadius() const { return m_frameRadius >= 0 ? m_frameRadius : m_roundExtraLarge; }

    // Scheme colour by M3 role name ("surfaceContainerHigh", "onSurface",
    // "secondaryContainer"...). Falls back when unset; fallback strings use
    // #AARRGGBB so legacy fuzzel-matching literals survive verbatim.
    Q_INVOKABLE QColor color(const QString& name, const QString& fallback = {}) const;

private:
    explicit Theme(QObject* parent = nullptr);

    void loadScheme(const QString& theme);
    bool loadColourFile(const QString& path);
    void loadShellConfig();
    void loadCompositorFrame();
    QString loadDragshelfConfig();

    static QString readFile(const QString& path);

    QString m_source = QStringLiteral("default");
    bool m_light = false;
    QString m_sansFamily = QStringLiteral("Google Sans Flex");
    QString m_monoFamily = QStringLiteral("CaskaydiaCove NF");
    QString m_iconFamily = QStringLiteral("Material Symbols Rounded");
    qreal m_fontScale = 1;
    qreal m_titleLarge = 22;
    qreal m_titleMedium = 16;
    qreal m_bodyMedium = 14;
    qreal m_bodySmall = 12;
    qreal m_labelLarge = 14;
    qreal m_labelMedium = 12;
    qreal m_labelSmall = 11;
    qreal m_monoSmall = 12;
    qreal m_monoMedium = 14;
    qreal m_iconSmall = 18;
    qreal m_iconMedium = 24;
    qreal m_iconLarge = 32;
    int m_padExtraSmall = 4;
    int m_padSmall = 8;
    int m_padMedium = 12;
    int m_padLarge = 16;
    int m_roundExtraSmall = 4;
    int m_roundSmall = 8;
    int m_roundMedium = 12;
    int m_roundLarge = 16;
    int m_roundExtraLarge = 28;
    int m_roundFull = 9999;
    int m_spacingExtraSmall = 4;
    int m_spacingSmall = 8;
    int m_spacingMedium = 12;
    int m_spacingLarge = 16;
    bool m_transparencyEnabled = false;
    qreal m_transparencyBase = 0.85;
    qreal m_animScale = 1;
    int m_frameRadius = -1; // compositor's window corner radius, -1 = none
    QVariantMap m_colours;

    static Theme* s_instance;
};
