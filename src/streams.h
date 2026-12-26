#pragma once
#include <QObject>
#include <QTimer>
#include <QQuickImageProvider>
#include <QVariantList>

class Controller;

// Apps playing audio (PulseAudio sink-inputs, also served by pipewire-pulse):
// per-app volume/mute, and "Exclude" = play that app straight to the real
// output, bypassing the EQ sink. Follows sound server events (Pulse).
class Streams : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList ids READ ids NOTIFY idsChanged)    // only changes when apps come/go
    Q_PROPERTY(QVariantList list READ list NOTIFY listChanged) // details, changes often

public:
    explicit Streams(Controller *eq, QObject *parent = nullptr);

    QVariantList ids() const { return ids_; }
    QVariantList list() const { return list_; }
    Q_INVOKABLE void setVolume(int index, double percent);
    Q_INVOKABLE void setMuted(int index, bool muted);
    Q_INVOKABLE void setExcluded(const QString &app, bool excluded);

signals:
    void idsChanged();
    void listChanged();

private:
    void refresh();

    Controller *eq_;
    QTimer debounce_;
    QVariantList ids_, list_;
};

// image://appicon/<name or absolute path>: renders through QIcon, so app icons
// follow the system icon theme.
class AppIconProvider : public QQuickImageProvider {
public:
    AppIconProvider() : QQuickImageProvider(Pixmap) {}
    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requested) override;
};
