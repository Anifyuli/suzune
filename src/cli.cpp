#include "cli.h"
#include "controller.h"
#include <QCoreApplication>
#include <QUrl>
#include <algorithm>

static const char *kUsage = R"(Usage: suzune [command]

Without a command the window opens (or an open window is raised).

  --headless                    run the equalizer without a window
  status                        show output device, preset and filters
  on | off                      enable or disable the equalizer
  devices                       list detected outputs
  presets                       list presets (* = active)
  load <preset>                 load a preset for the current output
  save <name>                   save the current filters as a preset
  delete <preset>               delete a user preset
  import <ParametricEQ.txt>     import an AutoEQ preset and load it
  export <file>                 export the current filters (AutoEQ format)
  preamp <dB>                   set the preamp
  band add <PK|LSC|HSC> <Hz> <dB> [Q]
  band set <n> [type=..] [freq=..] [gain=..] [q=..]
  band remove <n>
  tone                          show the AutoEQ-style tone settings
  tone <key> <value>            e.g. tone bass_gain 6, tone tilt -0.5, tone auto_preamp on
                                keys: bass_gain bass_freq bass_q treble_gain
                                      treble_freq treble_q tilt auto_preamp
  output [auto|<sink>]          show, or pin the EQ to one output (see devices)
  quit                          stop a running instance
  help                          show this help

Filters apply to the output that is currently active; every output
(speaker, headphones, each Bluetooth device) keeps its own settings.
)";

static QString fmt(double v, int prec = 1) { return QString::number(v, 'f', prec); }

static void printStatus(Controller &eq, QTextStream &out)
{
    out << "Output:  " << eq.deviceLabel() << " (" << eq.deviceKind() << ")\n"
        << "EQ:      " << (eq.enabled() ? "on" : "off") << ", " << eq.backendName() << "\n"
        << "Preset:  " << eq.preset() << (eq.modified() ? " (modified)" : "") << "\n"
        << "Preamp:  " << fmt(eq.preamp()) << " dB\n";
    const QVariantMap tone = eq.tone();
    out << QString("Tone:    bass %1 dB @ %2 Hz Q %3, treble %4 dB @ %5 Hz Q %6, tilt %7 dB/oct%8\n")
               .arg(fmt(tone["bass_gain"].toDouble()), fmt(tone["bass_freq"].toDouble(), 0), fmt(tone["bass_q"].toDouble(), 2),
                    fmt(tone["treble_gain"].toDouble()), fmt(tone["treble_freq"].toDouble(), 0),
                    fmt(tone["treble_q"].toDouble(), 2), fmt(tone["tilt"].toDouble(), 2))
               .arg(tone["auto_preamp"].toDouble() > 0 ? ", auto preamp" : "");
    const auto &bands = eq.current().bands;
    for (int i = 0; i < bands.size(); ++i)
        out << QString("  %1. %2  %3 Hz  %4 dB  Q %5\n")
                   .arg(i + 1, 2).arg(bands[i].type, -3).arg(fmt(bands[i].freq, 0), 6)
                   .arg(fmt(bands[i].gain), 5).arg(fmt(bands[i].q, 2));
}

int runCli(Controller &eq, const QStringList &a, const QDir &cwd, QTextStream &out)
{
    const QString cmd = a.value(0);
    auto fail = [&](const QString &msg) { out << "error: " << msg << "\n"; return 1; };
    auto number = [&](const QString &s, double &v) { bool ok; v = s.toDouble(&ok); return ok; };
    auto changed = [&] {
        if (!eq.live()) out << "Suzune is not running: saved, applied on next start.\n";
        return 0;
    };

    if (cmd.isEmpty() || cmd == "help" || cmd == "--help" || cmd == "-h") { out << kUsage; return 0; }
    if (cmd == "status") { printStatus(eq, out); return 0; }
    if (cmd == "devices") {
        for (const auto &d : eq.devices()) {
            const auto m = d.toMap();
            out << (m["label"] == eq.deviceLabel() ? "* " : "  ") << m["label"].toString()
                << " (" << m["kind"].toString() << ")  " << m["sink"].toString() << "\n";
        }
        return 0;
    }
    if (cmd == "presets") {
        for (const QString &p : eq.presets())
            out << (p == eq.preset() ? "* " : "  ") << p << (eq.isBuiltin(p) ? "  [built-in]" : "") << "\n";
        return 0;
    }
    if (cmd == "on" || cmd == "off") {
        eq.setEnabled(cmd == "on");
        if (eq.enabled() != (cmd == "on")) return fail("could not enable the equalizer");
        return changed();
    }
    if (cmd == "quit") {
        if (!eq.live()) return fail("Suzune is not running");
        QMetaObject::invokeMethod(qApp, &QCoreApplication::quit, Qt::QueuedConnection);
        return 0;
    }
    if (a.size() == 2 && cmd == "load")
        return eq.loadPreset(a[1]) ? changed() : fail("no preset named '" + a[1] + "'");
    if (a.size() == 2 && cmd == "save")
        return eq.savePreset(a[1]) ? 0 : fail("invalid name, or it belongs to a built-in preset");
    if (a.size() == 2 && cmd == "delete")
        return eq.deletePreset(a[1]) ? 0 : fail("no user preset named '" + a[1] + "'");
    if (a.size() == 2 && cmd == "import") {
        if (!eq.importFile(QUrl::fromLocalFile(cwd.absoluteFilePath(a[1]))))
            return fail("not a readable AutoEQ ParametricEQ file");
        out << "Imported as '" << eq.preset() << "'\n";
        return changed();
    }
    if (a.size() == 2 && cmd == "export")
        return eq.exportFile(QUrl::fromLocalFile(cwd.absoluteFilePath(a[1]))) ? 0 : fail("cannot write " + a[1]);
    if (a.size() == 2 && cmd == "preamp") {
        double v;
        if (!number(a[1], v)) return fail("preamp must be a number in dB");
        eq.setPreamp(v);
        return changed();
    }
    if (cmd == "tone" && a.size() == 1) {
        const QVariantMap tone = eq.tone();
        for (auto it = tone.begin(); it != tone.end(); ++it) out << it.key() << " = " << it.value().toDouble() << "\n";
        return 0;
    }
    if (cmd == "tone" && a.size() == 3) {
        double v;
        if (a[2] == "on" || a[2] == "off") v = a[2] == "on";
        else if (!number(a[2], v)) return fail("value must be a number (or on/off)");
        return eq.setTone(a[1], v) ? changed() : fail("unknown tone key '" + a[1] + "'");
    }
    if (cmd == "output" && a.size() == 1) {
        out << (eq.output().isEmpty() ? "auto" : eq.output()) << " -> " << eq.deviceLabel() << "\n";
        return 0;
    }
    if (cmd == "output" && a.size() == 2) {
        const QString sink = a[1] == "auto" ? QString() : a[1];
        if (!sink.isEmpty() && std::none_of(eq.devices().begin(), eq.devices().end(),
                                            [&](const QVariant &d) { return d.toMap()["sink"] == sink; }))
            return fail("no output named '" + sink + "' (see: suzune devices)");
        eq.setOutput(sink);
        return changed();
    }
    if (cmd == "band") {
        const QString sub = a.value(1);
        const int n = a.value(2).toInt() - 1;
        const int count = eq.current().bands.size();
        if (sub == "add" && (a.size() == 5 || a.size() == 6)) {
            double f, g, q = 1;
            const QString type = a[2].toUpper();
            if (!QStringList{"PK", "LSC", "HSC"}.contains(type)) return fail("type must be PK, LSC or HSC");
            if (!number(a[3], f) || !number(a[4], g) || (a.size() == 6 && !number(a[5], q)))
                return fail("frequency, gain and Q must be numbers");
            eq.addBand(type, f, g, q);
            return changed();
        }
        if ((sub == "set" || sub == "remove") && (n < 0 || n >= count))
            return fail(QString("band must be between 1 and %1").arg(count));
        if (sub == "remove" && a.size() == 3) { eq.removeBand(n); return changed(); }
        if (sub == "set" && a.size() > 3) {
            for (const QString &kv : a.mid(3)) {
                const QString key = kv.section('=', 0, 0).toLower(), val = kv.section('=', 1);
                double v;
                if (key == "type" && QStringList{"PK", "LSC", "HSC"}.contains(val.toUpper()))
                    eq.setBand(n, key, val.toUpper());
                else if ((key == "freq" || key == "gain" || key == "q") && number(val, v))
                    eq.setBand(n, key, v);
                else
                    return fail("bad setting '" + kv + "'");
            }
            return changed();
        }
    }
    out << kUsage;
    return 2;
}
