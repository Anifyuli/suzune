#pragma once
#include <QAction>
#include <QDBusVariant>
#include <QMenu>
#include <QObject>
#include <QSystemTrayIcon>

class Controller;

// App-level bits around the EQ: system tray, autostart, UI preferences.
class Shell : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool autostart READ autostart WRITE setAutostart NOTIFY changed)
    Q_PROPERTY(bool tray READ tray WRITE setTray NOTIFY changed)
    Q_PROPERTY(bool trayAvailable READ trayAvailable CONSTANT)
    Q_PROPERTY(bool visualizer READ visualizer WRITE setVisualizer NOTIFY changed)
    Q_PROPERTY(bool advanced READ advanced WRITE setAdvanced NOTIFY changed)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY changed) // "system" or see languages()
    Q_PROPERTY(bool systemFont READ systemFont WRITE setSystemFont NOTIFY changed)
    Q_PROPERTY(QString systemFontFamily READ systemFontFamily NOTIFY changed)
    // The desktop's font size and font DPI against the common default (10 pt at 96 DPI).
    Q_PROPERTY(qreal fontScale READ fontScale NOTIFY changed)
    // The desktop's scheme: light, unless it says dark.
    Q_PROPERTY(bool desktopDark READ desktopDark NOTIFY changed)
    // The program file was replaced (a package update) while this instance kept running.
    Q_PROPERTY(bool updated READ updated NOTIFY changed)
    // [{name, version}] of what Suzune is built with and running on, for the About page.
    Q_PROPERTY(QVariantList techStack READ techStack CONSTANT)

public:
    explicit Shell(Controller *eq, QObject *parent = nullptr);

    bool autostart() const;
    void setAutostart(bool on);
    // The autostart entry itself, also for the CLI when no instance runs (no Shell then).
    static bool autostartOn();
    static bool writeAutostart(bool on);
    bool tray() const;
    void setTray(bool on);
    bool trayAvailable() const { return QSystemTrayIcon::isSystemTrayAvailable(); }
    bool visualizer() const;
    void setVisualizer(bool on);
    bool advanced() const;
    void setAdvanced(bool on);
    static QStringList languages() { return {"system", "en", "id", "ja", "zh_CN", "zh_HK", "zh_TW"}; }
    static QString language();
    void setLanguage(const QString &code); // restarts Suzune
    bool systemFont() const;
    void setSystemFont(bool on);
    QString systemFontFamily() const;
    qreal fontScale() const;
    bool desktopDark(bool unknown = false) const; // unknown: the answer where the desktop says nothing
    QVariantList techStack() const;
    bool updated() const;
    static QString program(); // the file to start Suzune with: the AppImage, when run from one
    Q_INVOKABLE void copyText(const QString &text) const; // to the clipboard
    Q_INVOKABLE QString changelog() const; // CHANGELOG.md, bundled

signals:
    void changed();
    // `suzune config theme|accent|visualizer-style ...` on a running instance: Main.qml
    // owns those (its Settings group "appearance") and applies them.
    void appearanceRequested(const QString &key, const QString &value);
    void toggleWindowRequested();
    void restartRequested(bool show = true); // false: with a window only if there is one now
    void showWindowRequested();

protected:
    bool eventFilter(QObject *o, QEvent *e) override; // the desktop's font changed

private slots:
    void portalSetting(const QString &group, const QString &key, const QDBusVariant &value);

private:
    void sync();
    void schemeChanged();
    void rebuildPresets();

    Controller *eq_;
    const QByteArray startedFrom_; // identifies the program file, see updated()
    int portalScheme_ = -1; // what the portal says: 0 no preference, 1 dark, 2 light; -1 nothing
    QSystemTrayIcon icon_;
    QMenu menu_;
    QMenu presets_;
    QString presetsKey_;
    QAction *enable_ = nullptr;
};
