#include "cli.h"
#include "controller.h"
#include "shell.h"
#include <QRegularExpression>
#include <QSettings>
#include <QCoreApplication>
#include <QUrl>
#include <algorithm>

static const char *kUsage = R"(Usage: suzune [command]

Without a command the window opens (or an open window is raised).

  --headless                    run the equalizer without a window
  --verbose                     also print what Suzune is doing, for bug reports
  status                        show output device, preset and filters
  on | off                      enable or disable the equalizer
  config                        list the settings
  config <key> [value]          show or change one, e.g. config theme light
                                keys: loudness crossfeed balance softclip
                                      autostart tray visualizer
                                      visualizer-style mode font theme accent language
                                loudness is off, subtle, normal or strong;
                                balance goes from -100 (left) to 100 (right)
  compare [on|off]              hear the original at the same loudness (on), or the
                                EQ again (off); alone it switches (bind it to a key)
  devices                       list detected outputs
  presets                       list presets (* = active)
  load <preset>                 load a preset for the current output
  next | prev                   switch to the next/previous preset: your pinned
                                ones if any, else all (bind it to a shortcut key)
  undo | redo                   undo or redo the last change (running instance)
  save <name>                   save the current filters as a preset
  delete <preset>               delete a user preset
  rename <preset> <new name>    rename a user preset
  describe <preset> <text>      add a description to a user preset ("" removes it)
  import <file>                 import an EQ file and load it: AutoEQ/EqualizerAPO
                                text, or an impulse response (.irs, .wav)
  export <file>                 export the current filters (AutoEQ format)
  backup <file>                 save all settings and your presets in one file
  restore <file>                bring them back (replaces the current settings)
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
        << "EQ:      " << (eq.enabled() ? "on" : "off") << ", " << eq.backendName()
        << (eq.loudness() != "off" ? ", loudness " + eq.loudness() : QString()) << (eq.crossfeed() ? ", crossfeed" : "")
        << (eq.balance() ? QString(", balance %1").arg(eq.balance()) : QString())
        << (eq.softClip() ? ", soft clip" : "") << "\n"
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

// ------------------------------------------------------------------ config
// The Settings page, from a terminal. A running instance applies the change at
// once (through Shell / Main.qml); otherwise it is stored for the next start.
namespace {
struct Setting {
    const char *key;
    QStringList values;  // allowed; empty = free form (checked by `valid`)
    const char *storeKey; // QSettings key when no instance runs
    QString def;
};

QString onOff(bool b) { return b ? "on" : "off"; }

const QList<Setting> &settings()
{
    static const QList<Setting> s{
        {"loudness", Controller::loudnessLevels(), "loudness", "off"},
        {"crossfeed", {"on", "off"}, nullptr, "off"}, // of the output in use
        {"balance", {}, "balance", "0"},
        {"softclip", {"on", "off"}, "softClip", "off"},
        {"autostart", {"on", "off"}, nullptr, "off"},
        {"tray", {"on", "off"}, "tray", "on"},
        {"visualizer", {"on", "off"}, "visualizer", "on"},
        {"visualizer-style", {"bars", "peaks", "mirror", "dots", "line", "wave"}, "appearance/visualizerStyle", "bars"},
        {"mode", {"simple", "advanced"}, "advanced", "simple"},
        {"font", {"roboto", "system"}, "systemFont", "roboto"},
        {"theme", {"dark", "light", "system", "desktop"}, "appearance/theme", "system"},
        {"language", Shell::languages(), "language", "system"},
        {"accent", {}, "appearance/accent", "#8BD8A8"}, // #rrggbb or "system"
    };
    return s;
}

// Stored form <-> CLI form: bools are stored as true/false, mode/font as bools too.
QString shown(const Setting &s, const QVariant &v)
{
    const QString k = s.key;
    if (k == "mode") return v.toBool() ? "advanced" : "simple";
    if (k == "font") return v.toBool() ? "system" : "roboto";
    if (s.values == QStringList{"on", "off"}) return onOff(v.toBool());
    return v.toString();
}

QString current(const Setting &s, Controller &eq)
{
    if (QString(s.key) == "autostart") return onOff(Shell::autostartOn());
    if (QString(s.key) == "crossfeed") return onOff(eq.crossfeed());
    if (QString(s.key) == "softclip") return onOff(eq.softClip());
    const QSettings q;
    if (!q.contains(s.storeKey)) return s.def;
    return shown(s, q.value(s.storeKey));
}

int config(Controller &eq, Shell *shell, const QStringList &a, QTextStream &out)
{
    if (a.isEmpty()) {
        for (const Setting &s : settings()) out << QString("%1 %2\n").arg(s.key, -17).arg(current(s, eq));
        return 0;
    }
    const auto it = std::find_if(settings().begin(), settings().end(), [&](const Setting &s) { return a[0] == s.key; });
    if (it == settings().end()) { out << "error: unknown setting \"" << a[0] << "\" (see: suzune config)\n"; return 1; }
    const Setting &s = *it;
    if (a.size() == 1) { out << current(s, eq) << "\n"; return 0; }

    const QString v = a[1];
    const QString k = s.key;
    bool isNumber;
    if (const int n = v.toInt(&isNumber); k == "balance") {
        if (!isNumber || n < -100 || n > 100) { out << "error: balance takes a number from -100 (left) to 100 (right)\n"; return 1; }
        eq.setBalance(n);
        if (!eq.live()) out << "Suzune is not running: saved, applied on next start.\n";
        return 0;
    }
    if (k == "accent" ? !(v == "system" || QRegularExpression("^#[0-9a-fA-F]{6}$").match(v).hasMatch())
                      : !s.values.contains(v)) {
        out << "error: " << k << " takes " << (k == "accent" ? QString("#rrggbb or system") : s.values.join(" | ")) << "\n";
        return 1;
    }
    const bool on = v == "on" || v == "advanced" || v == "system";

    if (k == "softclip") eq.setSoftClip(on);
    else if (k == "loudness") eq.setLoudness(v);
    else if (k == "crossfeed") eq.setCrossfeed(on);
    else if (k == "autostart") { if (!Shell::writeAutostart(on)) { out << "error: could not write the autostart entry\n"; return 1; } }
    else if (shell && k == "tray") shell->setTray(on);
    else if (shell && k == "visualizer") shell->setVisualizer(on);
    else if (shell && k == "mode") shell->setAdvanced(on);
    else if (shell && k == "font") shell->setSystemFont(on);
    else if (k == "language") { if (shell) shell->setLanguage(v); else QSettings().setValue(s.storeKey, v); }
    else if (QString(s.storeKey).startsWith("appearance/")) {
        // Stored here too: a tray-only instance has no window (no Main.qml) to store it.
        QSettings().setValue(s.storeKey, v);
        if (shell) emit shell->appearanceRequested(QString(s.storeKey).section('/', 1), v);
    }
    else QSettings().setValue(s.storeKey, on);
    if (shell && k == "autostart") emit shell->changed();

    if (!eq.live() && k != "autostart") out << "Suzune is not running: saved, applied on next start.\n";
    return 0;
}
} // namespace

int runCli(Controller &eq, Shell *shell, const QStringList &a, const QDir &cwd, QTextStream &out)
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
            out << (p == eq.preset() ? "* " : "  ") << p << (eq.isBuiltin(p) ? "  [built-in]" : "")
                << (eq.presetHint(p, false).isEmpty() ? QString() : "  " + eq.presetHint(p, false)) << "\n";
        return 0;
    }
    if (cmd == "on" || cmd == "off") {
        eq.setEnabled(cmd == "on");
        if (eq.enabled() != (cmd == "on")) return fail("could not enable the equalizer");
        return changed();
    }
    if (cmd == "compare" && (a.size() == 1 || a.value(1) == "on" || a.value(1) == "off")) {
        if (!eq.live() || !eq.enabled()) return fail("the equalizer is not running");
        eq.setComparing(a.size() == 1 ? !eq.comparing() : a[1] == "on");
        out << (eq.comparing() ? "original" : "equalizer") << "\n";
        return 0;
    }
    if (cmd == "config" && a.size() <= 3) return config(eq, shell, a.mid(1), out);
    if (cmd == "quit") {
        if (!eq.live()) return fail("Suzune is not running");
        QMetaObject::invokeMethod(qApp, &QCoreApplication::quit, Qt::QueuedConnection);
        return 0;
    }
    if (a.size() == 1 && (cmd == "next" || cmd == "prev")) {
        const QStringList ring = eq.pinned().isEmpty() ? eq.presets() : eq.pinned();
        if (ring.isEmpty()) return fail("no presets");
        const int at = ring.indexOf(eq.preset()); // -1 (not in the ring): next = first
        const int n = ring.size();
        const int to = cmd == "next" ? (at + 1) % n : (at < 0 ? n - 1 : (at - 1 + n) % n);
        if (!eq.loadPreset(ring[to])) return fail("could not load '" + ring[to] + "'");
        out << ring[to] << "\n";
        return 0;
    }
    if (a.size() == 1 && (cmd == "undo" || cmd == "redo")) {
        if (!eq.live()) return fail("Suzune is not running (undo history lives in the running instance)");
        if (!(cmd == "undo" ? eq.undo() : eq.redo())) return fail("nothing to " + cmd);
        return changed();
    }
    if (a.size() == 2 && cmd == "load")
        return eq.loadPreset(a[1]) ? changed() : fail("no preset named '" + a[1] + "'");
    if (a.size() == 2 && cmd == "save")
        return eq.savePreset(a[1]) ? 0 : fail("invalid name, or it belongs to a built-in preset");
    if (a.size() == 3 && cmd == "rename")
        return eq.renamePreset(a[1], a[2]) ? 0 : fail("no user preset named '" + a[1] + "', or the new name is taken or not allowed");
    if (a.size() == 3 && cmd == "describe")
        return eq.setPresetNote(a[1], a[2]) ? 0 : fail("no user preset named '" + a[1] + "'");
    if (a.size() == 2 && cmd == "delete")
        return eq.deletePreset(a[1]) ? 0 : fail("no user preset named '" + a[1] + "'");
    if (a.size() == 2 && cmd == "import") {
        if (!eq.importFile(QUrl::fromLocalFile(cwd.absoluteFilePath(a[1]))))
            return fail("no EQ curve in this file (needs AutoEQ/EqualizerAPO text, or an .irs/.wav that is not a room or reverb)");
        out << "Imported as '" << eq.preset() << "'\n";
        return changed();
    }
    if (a.size() == 2 && cmd == "export")
        return eq.exportFile(QUrl::fromLocalFile(cwd.absoluteFilePath(a[1]))) ? 0 : fail("cannot write " + a[1]);
    if (a.size() == 2 && cmd == "backup")
        return eq.backup(QUrl::fromLocalFile(cwd.absoluteFilePath(a[1]))) ? 0 : fail("cannot write " + a[1]);
    if (a.size() == 2 && cmd == "restore") {
        if (!eq.restoreBackup(QUrl::fromLocalFile(cwd.absoluteFilePath(a[1])))) return fail("not a Suzune backup, or it could not be restored");
        out << "Restored. The previous settings are in " << Controller::beforeRestore() << "\n";
        if (shell) emit shell->restartRequested(false);
        return 0;
    }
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
