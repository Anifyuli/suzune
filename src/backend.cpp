#include "backend.h"
#include "pulse.h"
#include "pwcontrol.h"
#include "softclip.h"
#include <QCoreApplication>
#include <QFileInfo>
#include <QDir>
#include <QFile>
#include <QLibrary>
#include <QMap>
#include <QProcess>
#include <QStandardPaths>
#include <pulse/error.h>
#include <pulse/simple.h>
#include <sys/prctl.h>
#include <array>
#include <atomic>
#include <csignal>
#include <cmath>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

Q_LOGGING_CATEGORY(lcSuzune, "suzune", QtInfoMsg)

// The default stays on the real output, so nothing "switches" at login; Streams moves
// the apps into the EQ. Only an output picked in Settings needs to become the default.
static void ensureDefault(const QString &target)
{
    if (Pulse::get().defaultSink() != target) Pulse::get().setDefaultSink(target);
}

static QString num(double v) { return QString::number(v, 'f', 4); } // locale-independent

// Our own plugins: next to the binary in a build dir, else installed.
static QString pluginPath(const QString &file)
{
    const QString dir = QCoreApplication::applicationDirPath();
    for (const QString &p : {dir + "/" + file, dir + "/" SUZUNE_PLUGIN_RELDIR "/" + file})
        if (QFileInfo::exists(p)) return QFileInfo(p).canonicalFilePath();
    return {};
}

// ---------------------------------------------------------------- PipeWire
// Runs a separate `pipewire -c conf` client hosting libpipewire-module-filter-chain, and
// controls it over our own PipeWire connection.
class PipeWireBackend : public Backend {
    QProcess proc;
    QString target;
    QStringList shape; // band types; a change here needs a graph rebuild
    std::unique_ptr<PwControl> pw;
    std::map<std::string, float> sent; // control values the running graph has
    QStringList excluded;
    const QString clipPlugin = pluginPath("suzune-softclip.so"); // empty: plugin missing, no crossfeed, balance or soft clip

    static QStringList shapeOf(const Preset &p)
    {
        QStringList s;
        for (const Band &b : p.bands) s << b.type;
        return s;
    }

    // Biquads in series commute, so sort bands into fixed pools per type and pad
    // with 0 dB (identity) filters. Switching presets then only changes params:
    // no graph rebuild, no sink teardown, no audio dropout. Pools only grow
    // (one rebuild) for a preset bigger than this.
    QMap<QString, int> pools{{"PK", 40}, {"LSC", 8}, {"HSC", 8}};

    Preset padded(const Preset &p)
    {
        Preset out;
        out.preamp = p.preamp;
        out.softClip = p.softClip;
        out.crossfeed = p.crossfeed;
        out.balance = p.balance;
        out.limit = p.limit;
        for (auto it = pools.begin(); it != pools.end(); ++it) {
            int n = 0;
            for (const Band &b : p.bands)
                if (b.type == it.key()) { out.bands << b; ++n; }
            it.value() = std::max(it.value(), n);
            for (; n < it.value(); ++n) out.bands << Band{it.key(), 1000, 0, 1};
        }
        return out;
    }

    QString conf(const Preset &p) const
    {
        QStringList nodes, links, outputs;
        for (const QString ch : {"L", "R"}) {
            QString prev = "pre" + ch;
            nodes << QString(R"({ type = builtin name = %1 label = bq_highshelf control = { "Freq" = 0.0 "Q" = 1.0 "Gain" = %2 } })").arg(prev, num(p.preamp));
            for (int i = 0; i < p.bands.size(); ++i) {
                const Band &b = p.bands[i];
                const QString name = QString("b%1%2").arg(i).arg(ch);
                nodes << QString(R"({ type = builtin name = %1 label = %2 control = { "Freq" = %3 "Q" = %4 "Gain" = %5 } })")
                             .arg(name, pwLabel(b.type), num(b.freq), num(b.q), num(b.gain));
                links << QString(R"({ output = "%1:Out" input = "%2:In" })").arg(prev, name);
                prev = name;
            }
            if (!clipPlugin.isEmpty()) links << QString(R"({ output = "%1:Out" input = "end:In%2" })").arg(prev, ch);
            outputs << (clipPlugin.isEmpty() ? QString(R"("%1:Out")").arg(prev) : QString(R"("end:Out%1")").arg(ch));
        }
        // Always in the graph when installed, so turning things on or off is a param change.
        if (!clipPlugin.isEmpty())
            nodes << QString(R"({ type = ladspa name = end plugin = "%1" label = suzune_finish control = { "Crossfeed" = %2 "Balance" = %3 "Clip" = %4 "Limit" = %5 } })")
                         .arg(clipPlugin).arg(int(p.crossfeed)).arg(num(p.balance)).arg(int(p.softClip)).arg(int(p.limit));
        return QString(R"(
context.properties = { log.level = 0 }
context.spa-libs = {
    audio.convert.* = audioconvert/libspa-audioconvert
    support.*       = support/libspa-support
}
context.modules = [
    { name = libpipewire-module-rt args = { } flags = [ ifexists nofail ] }
    { name = libpipewire-module-protocol-native }
    { name = libpipewire-module-client-node }
    { name = libpipewire-module-adapter }
    { name = libpipewire-module-filter-chain
        args = {
            node.description = "Suzune Simpletune"
            media.name       = "Suzune Simpletune"
            audio.channels   = 2
            audio.position   = [ FL FR ]
            filter.graph = {
                nodes = [ %1 ]
                links = [ %2 ]
                inputs = [ "preL:In" "preR:In" ]
                outputs = [ %5 ]
            }
            capture.props  = { node.name = "%3" media.class = Audio/Sink }
            playback.props = { node.name = "%3.out" node.passive = true target.object = "%4" state.restore-target = false }
        }
    }
]
)").arg(nodes.join("\n"), links.join("\n"), kSink, target, outputs.join(" "));
    }

    std::map<std::string, float> controls(const Preset &p) const
    {
        std::map<std::string, float> c;
        for (const std::string ch : {"L", "R"}) {
            c["pre" + ch + ":Gain"] = float(p.preamp);
            for (int i = 0; i < p.bands.size(); ++i) {
                const std::string b = "b" + std::to_string(i) + ch;
                c[b + ":Freq"] = float(p.bands[i].freq);
                c[b + ":Q"] = float(p.bands[i].q);
                c[b + ":Gain"] = float(p.bands[i].gain);
            }
        }
        if (!clipPlugin.isEmpty()) {
            c["end:Crossfeed"] = p.crossfeed;
            c["end:Balance"] = float(p.balance);
            c["end:Clip"] = p.softClip;
            c["end:Limit"] = p.limit;
        }
        return c;
    }

    void route()
    {
        std::set<std::string> x;
        for (const QString &app : excluded) x.insert(app.toStdString());
        pw->route(kSink, target.toStdString(), x);
    }

public:
    explicit PipeWireBackend(PwControl *control) : pw(control) {}
    ~PipeWireBackend() override { stop(); }
    QString name() const override { return "PipeWire"; }

    // Null without libpipewire or a `pipewire` program to run.
    static PwControl *connectPw()
    {
        if (QStandardPaths::findExecutable("pipewire").isEmpty()) return nullptr;
        static const auto make = reinterpret_cast<MakePwControl>(QLibrary::resolve(pluginPath("suzune-pipewire.so"), "makePwControl"));
        return make ? make() : nullptr;
    }

    bool start(const Preset &raw, const QString &tgt) override
    {
        const Preset p = padded(raw);
        // Another output with the graph running: play it there, no teardown. The filters
        // change first, so the new output never gets the old one's sound.
        if (proc.state() == QProcess::Running && shapeOf(p) == shape && pw->connected()) {
            update(raw);
            if (pw->moveNode(std::string(kSink) + ".out", tgt.toStdString())) {
                target = tgt;
                ensureDefault(target);
                route();
                return true;
            }
        }
        stop();
        if (!pw || !pw->connected()) pw.reset(connectPw()); // the sound server restarted
        if (!pw) return false;
        target = tgt;
        ensureDefault(target);
        shape = shapeOf(p);

        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(dir);
        const QString path = dir + "/filter-chain.conf";
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
        f.write(conf(p).toUtf8());
        f.close();
        sent = controls(p);

        // Child dies with us, so a crash never leaves a dangling sink.
        proc.setChildProcessModifier([] { prctl(PR_SET_PDEATHSIG, SIGTERM); });
        if (lcSuzune().isDebugEnabled()) proc.setProcessChannelMode(QProcess::ForwardedErrorChannel);
        qCDebug(lcSuzune) << "starting: pipewire -c" << path;
        proc.start("pipewire", {"-c", path});
        if (!proc.waitForStarted()) { qCWarning(lcSuzune) << "could not start pipewire:" << proc.errorString(); return false; }
        if (!pw->waitForNode(kSink, 2000)) { qCWarning(lcSuzune, "the EQ output did not appear"); stop(); return false; }
        route();
        return true;
    }

    void update(const Preset &raw) override
    {
        if (proc.state() != QProcess::Running) return;
        const Preset p = padded(raw);
        if (shapeOf(p) != shape) { stop(); start(raw, target); return; }
        std::vector<std::pair<std::string, float>> changed;
        for (const auto &[key, value] : controls(p))
            if (float &old = sent[key]; old != value) changed.emplace_back(key, old = value);
        pw->setParams(kSink, changed);
    }

    // The filter process outlives a PipeWire restart, but its sink doesn't.
    bool running() override
    {
        return proc.state() == QProcess::Running && pw && pw->connected() && pw->waitForNode(kSink, 0);
    }

    void setExcluded(const QStringList &apps) override
    {
        excluded = apps;
        if (proc.state() == QProcess::Running) route();
    }

    void stop() override
    {
        if (proc.state() == QProcess::NotRunning) return;
        if (pw) pw->route({}, {}, {});
        proc.terminate();
        if (!proc.waitForFinished(1000)) proc.kill();
    }
};

// -------------------------------------------------------------- PulseAudio
// null-sink + our own biquad DSP: monitor -> filters -> real output.
class PulseBackend : public Backend {
    static constexpr const char *kOutput = "EQ output"; // our playback stream
    std::thread worker;
    std::atomic<bool> streaming{false};
    std::mutex m;
    Preset pending;
    bool dirty = false;
    QString target;

    void loop(std::string out)
    {
        const pa_sample_spec ss{PA_SAMPLE_FLOAT32LE, 48000, 2};
        constexpr uint32_t frames = 512, bytes = frames * 2 * sizeof(float);
        const pa_buffer_attr rec{uint32_t(-1), uint32_t(-1), uint32_t(-1), uint32_t(-1), bytes};
        const pa_buffer_attr play{uint32_t(-1), bytes * 4, uint32_t(-1), uint32_t(-1), uint32_t(-1)};
        const std::string mon = std::string(kSink) + ".monitor";
        int err = 0;
        pa_simple *in = pa_simple_new(nullptr, "Suzune Simpletune", PA_STREAM_RECORD, mon.c_str(),
                                      "EQ input", &ss, nullptr, &rec, &err);
        pa_simple *o = pa_simple_new(nullptr, "Suzune Simpletune", PA_STREAM_PLAYBACK, out.c_str(),
                                     kOutput, &ss, nullptr, &play, &err);
        if (!in || !o) qWarning("PulseAudio stream failed: %s", pa_strerror(err));

        std::vector<Coefs> c;
        std::vector<std::array<double, 4>> z; // per band: s1,s2 for L and R
        double gain = 1;
        bool clip = false, crossfeed = false, limit = false;
        float balance = 0;
        Finish finish(ss.rate);
        float buf[frames * 2];
        while (in && o && streaming) {
            if (pa_simple_read(in, buf, bytes, &err) < 0) break;
            if (std::unique_lock l(m, std::try_to_lock); l && dirty) {
                c.clear();
                for (const Band &b : pending.bands) c.push_back(design(b, ss.rate));
                if (z.size() != c.size()) z.assign(c.size(), {});
                gain = std::pow(10.0, pending.preamp / 20);
                clip = pending.softClip;
                crossfeed = pending.crossfeed;
                balance = float(pending.balance);
                limit = pending.limit;
                dirty = false;
            }
            for (uint32_t i = 0; i < frames * 2; ++i) {
                const int ch = (i & 1) * 2;
                double x = buf[i] * gain;
                for (size_t k = 0; k < c.size(); ++k) { // transposed direct form II
                    auto &s = z[k];
                    const double y = c[k].b0 * x + s[ch];
                    s[ch] = c[k].b1 * x - c[k].a1 * y + s[ch + 1];
                    s[ch + 1] = c[k].b2 * x - c[k].a2 * y;
                    x = y;
                }
                buf[i] = float(x);
            }
            for (uint32_t i = 0; i < frames * 2; i += 2) finish.process(buf[i], buf[i + 1], crossfeed, balance, clip, limit);
            if (pa_simple_write(o, buf, bytes, &err) < 0) break;
        }
        if (in) pa_simple_free(in);
        if (o) pa_simple_free(o);
        streaming = false;
    }

    static void unloadOurModules()
    {
        Pulse::get().unloadModules(QString("sink_name=") + kSink);
    }

public:
    ~PulseBackend() override { stop(); }
    QString name() const override { return "PulseAudio"; }

    bool start(const Preset &p, const QString &tgt) override
    {
        // Another output while running: move our stream there, no teardown.
        if (worker.joinable())
            for (const InputInfo &i : Pulse::get().inputs())
                if (i.props["application.process.id"] == QString::number(QCoreApplication::applicationPid())
                    && i.props["media.name"] == kOutput) {
                    update(p);
                    Pulse::get().moveInput(i.index, tgt);
                    target = tgt;
                    ensureDefault(target);
                    return true;
                }
        stop();
        unloadOurModules(); // leftovers from a crash
        target = tgt;
        ensureDefault(target);
        if (!Pulse::get().loadModule("module-null-sink", QString("sink_name=") + kSink
                                     + " sink_properties=device.description=\"Suzune\\ Simpletune\"")) return false;
        update(p);
        streaming = true;
        worker = std::thread(&PulseBackend::loop, this, target.toStdString());
        return true;
    }

    void update(const Preset &p) override
    {
        std::lock_guard l(m);
        pending = p;
        dirty = true;
    }

    bool running() override
    {
        if (streaming)
            for (const SinkInfo &s : Pulse::get().sinks())
                if (s.name == kSink) return true;
        return false;
    }

    void stop() override
    {
        if (!worker.joinable()) return;
        streaming = false;
        worker.join();
        unloadOurModules();
    }
};

std::unique_ptr<Backend> makeBackend()
{
    if (Pulse::get().isPipeWire())
        if (PwControl *pw = PipeWireBackend::connectPw()) return std::make_unique<PipeWireBackend>(pw);
    return std::make_unique<PulseBackend>(); // also works on PipeWire, through pipewire-pulse
}
