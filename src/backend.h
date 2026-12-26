#pragma once
#include "eq.h"
#include <QLoggingCategory>
#include <QStringList>
#include <memory>

Q_DECLARE_LOGGING_CATEGORY(lcSuzune) // qCDebug(lcSuzune): shown with --verbose

inline constexpr const char *kSink = "suzune_eq";

// Creates a virtual sink "suzune_eq" and sends the equalized audio to `target`
// (a real output device), which stays the default sink. Streams moves apps in.
class Backend {
public:
    virtual ~Backend() = default;
    virtual bool start(const Preset &p, const QString &target) = 0; // running: switches to that output
    virtual void update(const Preset &p) = 0;
    virtual void stop() = 0;
    virtual bool running() = 0; // false after a sound server restart, until start()
    virtual void setExcluded(const QStringList &) {} // apps that bypass the EQ
    virtual QString name() const = 0;
};

std::unique_ptr<Backend> makeBackend(); // PipeWire if available, else PulseAudio
