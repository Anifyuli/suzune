#include "backend.h"
#include "softclip.h"
#include <QCoreApplication>
#include <QFileInfo>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QProcess>
#include <QStandardPaths>
#include <QThread>
#include <pulse/error.h>
#include <pulse/simple.h>
#include <sys/prctl.h>
#include <array>
#include <atomic>
#include <csignal>
#include <cmath>
#include <mutex>
#include <thread>
#include <vector>

QString run(const QString &program, const QStringList &args)
{
    QProcess p;
    p.start(program, args);
    p.waitForFinished(3000);
    return QString::fromUtf8(p.readAllStandardOutput()).trimmed();
}

static bool sinkExists()
{
    return run("pactl", {"list", "short", "sinks"}).contains(QString("\t") + kSink + "\t");
}

static QString num(double v) { return QString::number(v, 'f', 4); } // locale-independent

// The soft-clip LADSPA plugin: next to the binary in a build dir, else installed.
static QString softClipPlugin()
{
    const QString dir = QCoreApplication::applicationDirPath();
    for (const QString &p : {dir + "/suzune-softclip.so", dir + "/" SUZUNE_PLUGIN_RELDIR "/suzune-softclip.so"})
        if (QFileInfo::exists(p)) return QFileInfo(p).canonicalFilePath();
    return {};
}

// ---------------------------------------------------------------- PipeWire
// Runs a separate `pipewire -c conf` client hosting libpipewire-module-filter-chain.
class PipeWireBackend : public Backend {
    QProcess proc;
    QString target;
    QStringList shape; // band types; a change here needs a graph rebuild
    int nodeId = -1;
    const QString clipPlugin = softClipPlugin(); // empty: plugin missing, no soft clip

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
        QStringList nodes{QString(R"({ type = builtin name = pre label = bq_highshelf control = { "Freq" = 0.0 "Q" = 1.0 "Gain" = %1 } })").arg(num(p.preamp))};
        QStringList links;
        QString prev = "pre";
        for (int i = 0; i < p.bands.size(); ++i) {
            const Band &b = p.bands[i];
            nodes << QString(R"({ type = builtin name = b%1 label = %2 control = { "Freq" = %3 "Q" = %4 "Gain" = %5 } })")
                         .arg(i).arg(pwLabel(b.type), num(b.freq), num(b.q), num(b.gain));
            links << QString(R"({ output = "%1:Out" input = "b%2:In" })").arg(prev).arg(i);
            prev = QString("b%1").arg(i);
        }
        // Always in the graph when installed, so turning it on or off is a param change.
        if (!clipPlugin.isEmpty()) {
            nodes << QString(R"({ type = ladspa name = clip plugin = "%1" label = suzune_softclip control = { "Enable" = %2 } })")
                         .arg(clipPlugin).arg(p.softClip ? 1 : 0);
            links << QString(R"({ output = "%1:Out" input = "clip:In" })").arg(prev);
        }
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
            }
            capture.props  = { node.name = "%3" media.class = Audio/Sink }
            playback.props = { node.name = "%3.out" node.passive = true target.object = "%4" }
        }
    }
]
)").arg(nodes.join("\n"), links.join("\n"), kSink, target);
    }

    int findNode() const
    {
        const auto all = QJsonDocument::fromJson(run("pw-dump", {}).toUtf8()).array();
        for (const auto &v : all) {
            const auto o = v.toObject();
            if (o["info"].toObject()["props"].toObject()["node.name"].toString() == kSink)
                return o["id"].toInt();
        }
        return -1;
    }

public:
    ~PipeWireBackend() override { stop(); }
    QString name() const override { return "PipeWire"; }

    bool start(const Preset &raw, const QString &tgt) override
    {
        const Preset p = padded(raw);
        stop();
        target = tgt;
        shape = shapeOf(p);
        nodeId = -1;

        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(dir);
        const QString path = dir + "/filter-chain.conf";
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
        f.write(conf(p).toUtf8());
        f.close();

        // Child dies with us, so a crash never leaves a dangling sink.
        proc.setChildProcessModifier([] { prctl(PR_SET_PDEATHSIG, SIGTERM); });
        proc.start("pipewire", {"-c", path});
        if (!proc.waitForStarted()) return false;
        for (int i = 0; i < 40 && !sinkExists(); ++i) QThread::msleep(50);
        if (!sinkExists()) { stop(); return false; }
        run("pactl", {"set-default-sink", kSink});
        return true;
    }

    void update(const Preset &raw) override
    {
        if (proc.state() != QProcess::Running) return;
        const Preset p = padded(raw);
        if (shapeOf(p) != shape) { start(raw, target); return; }
        if (nodeId < 0) nodeId = findNode();
        if (nodeId < 0) return;
        QStringList params{QString(R"("pre:Gain" %1)").arg(num(p.preamp))};
        for (int i = 0; i < p.bands.size(); ++i) {
            const Band &b = p.bands[i];
            params << QString(R"("b%1:Freq" %2 "b%1:Q" %3 "b%1:Gain" %4)")
                          .arg(i).arg(num(b.freq), num(b.q), num(b.gain));
        }
        if (!clipPlugin.isEmpty()) params << QString(R"("clip:Enable" %1)").arg(p.softClip ? 1 : 0);
        QProcess cli;
        cli.setProgram("pw-cli");
        cli.setArguments({"set-param", QString::number(nodeId), "Props",
                          "{ params = [ " + params.join(' ') + " ] }"});
        cli.setStandardOutputFile(QProcess::nullDevice());
        cli.startDetached();
    }

    void stop() override
    {
        if (proc.state() == QProcess::NotRunning) return;
        run("pactl", {"set-default-sink", target});
        proc.terminate();
        if (!proc.waitForFinished(1000)) proc.kill();
    }
};

// -------------------------------------------------------------- PulseAudio
// null-sink + our own biquad DSP: monitor -> filters -> real output.
class PulseBackend : public Backend {
    std::thread worker;
    std::atomic<bool> running{false};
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
                                     "EQ output", &ss, nullptr, &play, &err);
        if (!in || !o) qWarning("PulseAudio stream failed: %s", pa_strerror(err));

        std::vector<Coefs> c;
        std::vector<std::array<double, 4>> z; // per band: s1,s2 for L and R
        double gain = 1;
        bool clip = false;
        float buf[frames * 2];
        while (in && o && running) {
            if (pa_simple_read(in, buf, bytes, &err) < 0) break;
            if (std::unique_lock l(m, std::try_to_lock); l && dirty) {
                c.clear();
                for (const Band &b : pending.bands) c.push_back(design(b, ss.rate));
                if (z.size() != c.size()) z.assign(c.size(), {});
                gain = std::pow(10.0, pending.preamp / 20);
                clip = pending.softClip;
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
                buf[i] = clip ? softClip(float(x)) : float(x);
            }
            if (pa_simple_write(o, buf, bytes, &err) < 0) break;
        }
        if (in) pa_simple_free(in);
        if (o) pa_simple_free(o);
    }

    static void unloadOurModules()
    {
        for (const QString &line : run("pactl", {"list", "short", "modules"}).split('\n'))
            if (line.contains(QString("sink_name=") + kSink))
                run("pactl", {"unload-module", line.section('\t', 0, 0)});
    }

public:
    ~PulseBackend() override { stop(); }
    QString name() const override { return "PulseAudio"; }

    bool start(const Preset &p, const QString &tgt) override
    {
        stop();
        unloadOurModules(); // leftovers from a crash
        target = tgt;
        run("pactl", {"load-module", "module-null-sink", QString("sink_name=") + kSink,
                      "sink_properties=device.description=\"Suzune Simpletune\""});
        if (!sinkExists()) return false;
        update(p);
        running = true;
        worker = std::thread(&PulseBackend::loop, this, target.toStdString());
        run("pactl", {"set-default-sink", kSink});
        return true;
    }

    void update(const Preset &p) override
    {
        std::lock_guard l(m);
        pending = p;
        dirty = true;
    }

    void stop() override
    {
        if (!worker.joinable()) return;
        run("pactl", {"set-default-sink", target});
        running = false;
        worker.join();
        unloadOurModules();
    }
};

std::unique_ptr<Backend> makeBackend()
{
    const bool pw = run("pactl", {"info"}).contains("PipeWire")
                    && !QStandardPaths::findExecutable("pipewire").isEmpty();
    if (pw) return std::make_unique<PipeWireBackend>();
    return std::make_unique<PulseBackend>();
}
