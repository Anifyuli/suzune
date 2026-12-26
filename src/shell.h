#pragma once
#include <QAction>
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
    Q_PROPERTY(bool systemFont READ systemFont WRITE setSystemFont NOTIFY changed)
    Q_PROPERTY(QString systemFontFamily READ systemFontFamily NOTIFY changed)
    // The desktop's font size and font DPI against the common default (10 pt at 96 DPI).
    Q_PROPERTY(qreal fontScale READ fontScale NOTIFY changed)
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
    bool systemFont() const;
    void setSystemFont(bool on);
    QString systemFontFamily() const;
    qreal fontScale() const;
    QVariantList techStack() const;
    Q_INVOKABLE void copyText(const QString &text) const; // to the clipboard
    Q_INVOKABLE QString changelog() const; // CHANGELOG.md, bundled

signals:
    void changed();
    // `suzune config theme|accent|visualizer-style ...` on a running instance: Main.qml
    // owns those (its Settings group "appearance") and applies them.
    void appearanceRequested(const QString &key, const QString &value);
    void toggleWindowRequested();
    void showWindowRequested();

protected:
    bool eventFilter(QObject *o, QEvent *e) override; // the desktop's font changed

private:
    void sync();
    void rebuildPresets();

    Controller *eq_;
    QSystemTrayIcon icon_;
    QMenu menu_;
    QMenu presets_;
    QString presetsKey_;
    QAction *enable_ = nullptr;
};
