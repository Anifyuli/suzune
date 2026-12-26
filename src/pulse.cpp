#include "pulse.h"
#include <QTimer>
#include <pulse/pulseaudio.h>

struct Pulse::Private {
    pa_threaded_mainloop *loop = nullptr;
    pa_context *ctx = nullptr;

    struct Lock {
        pa_threaded_mainloop *l;
        explicit Lock(pa_threaded_mainloop *loop) : l(loop) { pa_threaded_mainloop_lock(l); }
        ~Lock() { pa_threaded_mainloop_unlock(l); }
    };

    bool ready() const { return ctx && pa_context_get_state(ctx) == PA_CONTEXT_READY; }

    void drop()
    {
        if (!ctx) return;
        pa_context_set_state_callback(ctx, nullptr, nullptr);
        pa_context_set_subscribe_callback(ctx, nullptr, nullptr);
        pa_context_disconnect(ctx);
        pa_context_unref(ctx);
        ctx = nullptr;
    }

    // Lock held. A lost connection cancels the operation, and the state callback wakes us.
    void wait(pa_operation *op)
    {
        if (!op) return;
        while (pa_operation_get_state(op) == PA_OPERATION_RUNNING) pa_threaded_mainloop_wait(loop);
        pa_operation_unref(op);
    }

    static void done(pa_context *, int, void *self) { wake(self); }
    static void wake(void *self) { pa_threaded_mainloop_signal(static_cast<Private *>(self)->loop, 0); }
};

template <class T> struct Reply { void *d; T value{}; };

static QHash<QString, QString> toHash(pa_proplist *p)
{
    QHash<QString, QString> h;
    void *it = nullptr;
    while (const char *k = pa_proplist_iterate(p, &it))
        if (const char *v = pa_proplist_gets(p, k)) h[k] = QString::fromUtf8(v);
    return h;
}

static QString portType(int t) // the kinds the app has an icon or a name for
{
    switch (t) {
    case PA_DEVICE_PORT_TYPE_SPEAKER: return "Speaker";
    case PA_DEVICE_PORT_TYPE_HEADPHONES: return "Headphones";
    case PA_DEVICE_PORT_TYPE_HEADSET: return "Headset";
    case PA_DEVICE_PORT_TYPE_HANDSET: return "Handset";
    case PA_DEVICE_PORT_TYPE_EARPIECE: return "Earpiece";
    case PA_DEVICE_PORT_TYPE_LINE: return "Line";
    case PA_DEVICE_PORT_TYPE_ANALOG: return "Analog";
    case PA_DEVICE_PORT_TYPE_SPDIF: return "SPDIF";
    case PA_DEVICE_PORT_TYPE_HDMI: return "HDMI";
    case PA_DEVICE_PORT_TYPE_TV: return "TV";
    case PA_DEVICE_PORT_TYPE_USB: return "USB";
    case PA_DEVICE_PORT_TYPE_BLUETOOTH: return "Bluetooth";
    case PA_DEVICE_PORT_TYPE_HANDSFREE: return "Handsfree";
    case PA_DEVICE_PORT_TYPE_CAR: return "Car";
    case PA_DEVICE_PORT_TYPE_HIFI: return "HiFi";
    case PA_DEVICE_PORT_TYPE_NETWORK: return "Network";
    default: return {};
    }
}

Pulse &Pulse::get()
{
    static Pulse p;
    return p;
}

Pulse::Pulse() : d(new Private)
{
    d->loop = pa_threaded_mainloop_new();
    pa_threaded_mainloop_start(d->loop);
    Private::Lock lock(d->loop);
    d->ctx = nullptr;
    auto connectNow = [this](bool wait) { // lock held
        d->drop();
        d->ctx = pa_context_new(pa_threaded_mainloop_get_api(d->loop), "Suzune Simpletune");
        pa_context_set_state_callback(d->ctx, [](pa_context *c, void *self) {
            auto *p = static_cast<Pulse *>(self);
            const auto state = pa_context_get_state(c);
            if (state == PA_CONTEXT_READY) {
                pa_context_set_subscribe_callback(c, [](pa_context *, pa_subscription_event_type_t t, uint32_t, void *self) {
                    auto *p = static_cast<Pulse *>(self);
                    const int what = t & PA_SUBSCRIPTION_EVENT_FACILITY_MASK, how = t & PA_SUBSCRIPTION_EVENT_TYPE_MASK;
                    if (what == PA_SUBSCRIPTION_EVENT_SINK_INPUT) emit p->inputsChanged(how == PA_SUBSCRIPTION_EVENT_NEW);
                    else emit p->outputsChanged();
                }, self);
                if (auto *op = pa_context_subscribe(c, pa_subscription_mask_t(PA_SUBSCRIPTION_MASK_SINK_INPUT | PA_SUBSCRIPTION_MASK_SINK
                                                       | PA_SUBSCRIPTION_MASK_CARD | PA_SUBSCRIPTION_MASK_SERVER), nullptr, nullptr))
                    pa_operation_unref(op);
                emit p->outputsChanged();
                emit p->inputsChanged(true);
            } else if (!PA_CONTEXT_IS_GOOD(state)) {
                emit p->lost();
            }
            Private::wake(p->d);
        }, this);
        pa_context_connect(d->ctx, nullptr, PA_CONTEXT_NOFLAGS, nullptr);
        while (wait && PA_CONTEXT_IS_GOOD(pa_context_get_state(d->ctx)) && !d->ready()) pa_threaded_mainloop_wait(d->loop);
    };
    // The sound server restarted (or isn't up yet): keep trying.
    connect(this, &Pulse::lost, this, [this, connectNow] {
        QTimer::singleShot(1000, this, [this, connectNow] {
            Private::Lock lock(d->loop);
            if (!d->ctx || !PA_CONTEXT_IS_GOOD(pa_context_get_state(d->ctx))) connectNow(false);
        });
    }, Qt::QueuedConnection);
    connectNow(true);
}

Pulse::~Pulse()
{
    {
        Private::Lock lock(d->loop);
        d->drop();
    }
    pa_threaded_mainloop_stop(d->loop);
    pa_threaded_mainloop_free(d->loop);
    delete d;
}

bool Pulse::isPipeWire()
{
    Private::Lock lock(d->loop);
    Reply<QString> r{d};
    if (d->ready())
        d->wait(pa_context_get_server_info(d->ctx, [](pa_context *, const pa_server_info *i, void *u) {
            auto *r = static_cast<Reply<QString> *>(u);
            if (i) r->value = i->server_name;
            Private::wake(r->d);
        }, &r));
    return r.value.contains("PipeWire");
}

QString Pulse::defaultSink()
{
    Private::Lock lock(d->loop);
    Reply<QString> r{d};
    if (d->ready())
        d->wait(pa_context_get_server_info(d->ctx, [](pa_context *, const pa_server_info *i, void *u) {
            auto *r = static_cast<Reply<QString> *>(u);
            if (i) r->value = i->default_sink_name;
            Private::wake(r->d);
        }, &r));
    return r.value;
}

QList<SinkInfo> Pulse::sinks()
{
    Private::Lock lock(d->loop);
    Reply<QList<SinkInfo>> r{d};
    if (d->ready())
        d->wait(pa_context_get_sink_info_list(d->ctx, [](pa_context *, const pa_sink_info *i, int end, void *u) {
            auto *r = static_cast<Reply<QList<SinkInfo>> *>(u);
            if (end) return Private::wake(r->d);
            SinkInfo s;
            s.index = i->index;
            s.name = i->name;
            s.description = QString::fromUtf8(i->description);
            s.ports = int(i->n_ports);
            s.volume = pa_cvolume_max(&i->volume) * 100.0 / PA_VOLUME_NORM; // max: not the balance
            s.props = toHash(i->proplist);
            if (i->active_port) {
                s.port = i->active_port->name;
                s.portDescription = QString::fromUtf8(i->active_port->description);
                s.portType = portType(i->active_port->type);
            }
            r->value << s;
        }, &r));
    return r.value;
}

QList<InputInfo> Pulse::inputs()
{
    Private::Lock lock(d->loop);
    Reply<QList<InputInfo>> r{d};
    if (d->ready())
        d->wait(pa_context_get_sink_input_info_list(d->ctx, [](pa_context *, const pa_sink_input_info *i, int end, void *u) {
            auto *r = static_cast<Reply<QList<InputInfo>> *>(u);
            if (end) return Private::wake(r->d);
            InputInfo s;
            s.index = i->index;
            s.sink = i->sink;
            s.props = toHash(i->proplist);
            if (!s.props.contains("media.name")) s.props["media.name"] = QString::fromUtf8(i->name);
            char spec[PA_SAMPLE_SPEC_SNPRINT_MAX];
            s.spec = pa_sample_spec_snprint(spec, sizeof spec, &i->sample_spec);
            if (i->has_volume) s.volume = pa_cvolume_avg(&i->volume) * 100.0 / PA_VOLUME_NORM;
            s.latencyMs = double(i->buffer_usec + i->sink_usec) / 1000;
            s.muted = i->mute;
            s.paused = i->corked;
            r->value << s;
        }, &r));
    return r.value;
}

void Pulse::setDefaultSink(const QString &name)
{
    Private::Lock lock(d->loop);
    if (d->ready()) d->wait(pa_context_set_default_sink(d->ctx, name.toUtf8(), Private::done, d));
}

void Pulse::moveInput(quint32 index, const QString &sink)
{
    Private::Lock lock(d->loop);
    if (d->ready()) d->wait(pa_context_move_sink_input_by_name(d->ctx, index, sink.toUtf8(), Private::done, d));
}

void Pulse::setInputVolume(quint32 index, double percent)
{
    Private::Lock lock(d->loop);
    if (!d->ready()) return;
    struct Channels : Reply<int> {} r;
    r.d = d;
    d->wait(pa_context_get_sink_input_info(d->ctx, index, [](pa_context *, const pa_sink_input_info *i, int end, void *u) {
        auto *r = static_cast<Channels *>(u);
        if (!end) r->value = i->volume.channels;
        else Private::wake(r->d);
    }, &r));
    if (r.value < 1) return;
    pa_cvolume v;
    pa_cvolume_set(&v, unsigned(r.value), pa_volume_t(percent / 100 * PA_VOLUME_NORM + 0.5));
    d->wait(pa_context_set_sink_input_volume(d->ctx, index, &v, Private::done, d));
}

void Pulse::setInputMuted(quint32 index, bool muted)
{
    Private::Lock lock(d->loop);
    if (d->ready()) d->wait(pa_context_set_sink_input_mute(d->ctx, index, muted, Private::done, d));
}

bool Pulse::loadModule(const QString &name, const QString &args)
{
    Private::Lock lock(d->loop);
    Reply<quint32> r{d, PA_INVALID_INDEX};
    if (d->ready())
        d->wait(pa_context_load_module(d->ctx, name.toUtf8(), args.toUtf8(), [](pa_context *, uint32_t index, void *u) {
            auto *r = static_cast<Reply<quint32> *>(u);
            r->value = index;
            Private::wake(r->d);
        }, &r));
    return r.value != PA_INVALID_INDEX;
}

void Pulse::unloadModules(const QString &argsContain)
{
    Private::Lock lock(d->loop);
    if (!d->ready()) return;
    Reply<QList<QPair<quint32, QString>>> r{d};
    d->wait(pa_context_get_module_info_list(d->ctx, [](pa_context *, const pa_module_info *i, int end, void *u) {
        auto *r = static_cast<Reply<QList<QPair<quint32, QString>>> *>(u);
        if (end) Private::wake(r->d);
        else if (i->argument) r->value << QPair{i->index, QString::fromUtf8(i->argument)};
    }, &r));
    for (const auto &[index, args] : r.value)
        if (args.contains(argsContain)) d->wait(pa_context_unload_module(d->ctx, index, Private::done, d));
}
