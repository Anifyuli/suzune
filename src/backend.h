#pragma once
#include "eq.h"
#include <QStringList>
#include <memory>

inline constexpr const char *kSink = "suzune_eq";

// Creates a virtual sink "suzune_eq", makes it the default sink and sends
// the equalized audio to `target` (a real output device).
class Backend {
public:
    virtual ~Backend() = default;
    virtual bool start(const Preset &p, const QString &target) = 0;
    virtual void update(const Preset &p) = 0;
    virtual void stop() = 0;
    virtual QString name() const = 0;
};

std::unique_ptr<Backend> makeBackend(); // PipeWire if available, else PulseAudio
QString run(const QString &program, const QStringList &args);
