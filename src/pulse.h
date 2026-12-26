#pragma once
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>

// One lasting connection to the sound server over libpulse: PulseAudio itself, or
// PipeWire through pipewire-pulse. Calls block until the server answers (well under a
// millisecond); use from the GUI thread. Without a server they return nothing.
struct SinkInfo {
    QString name, description, port, portDescription, portType; // port: the active one
    int ports = 0;
    double volume = 100; // percent
    quint32 index = 0;
    QHash<QString, QString> props;
};

struct InputInfo { // an app's playback stream
    quint32 index = 0, sink = 0;
    QHash<QString, QString> props;
    QString spec; // "float32le 2ch 48000Hz"
    double volume = 100, latencyMs = 0;
    bool muted = false, paused = false;
};

class Pulse : public QObject {
    Q_OBJECT
public:
    static Pulse &get();

    bool isPipeWire();
    QList<SinkInfo> sinks();
    QList<InputInfo> inputs();
    QString defaultSink();
    void setDefaultSink(const QString &name);
    void moveInput(quint32 index, const QString &sink);
    void setInputVolume(quint32 index, double percent);
    void setInputMuted(quint32 index, bool muted);
    bool loadModule(const QString &name, const QString &args);
    void unloadModules(const QString &argsContain);

signals:
    void inputsChanged(bool added); // app streams; added: a new one
    void outputsChanged();          // sinks, cards or the default; also after a reconnect
    void lost();                    // connection gone; reconnects by itself

private:
    Pulse();
    ~Pulse() override;
    struct Private;
    Private *d;
};
