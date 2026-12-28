#include "controller.h"
#include "pulse.h"
#include "shell.h"
#include <QHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <algorithm>
#include <array>
#include <cmath>

// Read-only starter presets: dB at 60, 150, 400, 1k, 2.4k and 15k Hz (Spotify-style
// 6-point curves), spread over the 10-band graphic EQ by fromPoints() so the
// sliders show them. Names stay stable: devices remember presets by name.
static const double kPointHz[6] = {60, 150, 400, 1000, 2400, 15000};
static const QList<QPair<QString, std::array<double, 6>>> kBuiltins = {
    {"Flat", {0, 0, 0, 0, 0, 0}},
    {"Acoustic", {3.9, 3.2, 1.7, 1.4, 2.9, 1.7}},
    {"Bass Booster", {3.5, 2.9, 1.1, 0, 0, 0}},
    {"Bass Reducer", {-3.4, -2.8, -1, 0, 0, 0}},
    {"Classical", {3.1, 2.4, -1.2, -1.2, 0, 3.1}},
    {"Dance", {5.3, 4, 1.5, 3, 4.1, 0}},
    {"Deep", {2.9, 1.4, 2.3, 2, 1.2, -1.6}},
    {"Electronic", {3.1, 1, -1.6, 1.8, 0.7, 3.9}},
    {"Hip-Hop", {3.5, 1.2, -0.8, -0.8, 1.2, 2.4}},
    {"Jazz", {2.4, 1.2, -1.2, -1.2, 0, 3.1}},
    {"Latin", {2.4, 0, -1.2, -1.2, -1.2, 3.6}},
    {"Loudness", {3.3, 0, -1.5, 0, -0.8, 0.9}},
    {"Lounge", {-1.2, -0.4, 3.3, 2, 0, 0.9}},
    {"Piano", {1.6, 0, 2.4, 1.2, 2.9, 2.9}},
    {"Pop", {-0.8, 0, 3.3, 3.3, 1.6, -1.2}},
    {"R&B", {5.6, 4.5, -1.7, -1.2, 1.8, 3.1}},
    {"Rock", {3.3, 2.4, -0.4, -0.8, 0.5, 3.6}},
    {"Small Speakers", {3.5, 2.9, 1.1, 0, -1, -3.4}},
    {"Spoken Word", {-0.4, 0, 2.8, 3.7, 3.9, 0}},
    {"Treble Booster", {0, 0, 0, 1.1, 2, 4.4}},
    {"Treble Reducer", {0, 0, 0, -1, -1.9, -4.3}},
    {"Vocal Booster", {-2.3, -2.3, 3.1, 3.1, 2.4, -1.2}},
    // Everyday situations, for people who'd rather not think about frequencies.
    {"Laptop Speakers", {-4, 2, 1, 1, 2.5, 2}}, // no sub-bass they can't play; fuller, clearer
    {"Movies", {3, 1.5, -0.5, 1.5, 2.5, 1}},    // rumble and clear dialogue
    {"Gaming", {-1, -1, -1, 1, 4, 2.5}},       // footsteps and cues (2-5 kHz) stand out
    {"Late Night", {-5, -3, 0, 1, 1, -2}},     // soft bass for neighbours, voices kept
    {"Warm", {2.5, 2, 1, 0, -1, -2}},          // relaxed, less bright: long listening
    {"Video Call", {-6, -3, 0, 2, 3, -2}},     // voices clear, hum and hiss down
};

// One line under each built-in on the Presets page: what it's good for. The names are
// marked here for presetTitle(); everywhere else the English one identifies the preset.
static const QHash<QString, const char *> kHints = {
    {QT_TRANSLATE_NOOP("Controller", "Flat"), QT_TRANSLATE_NOOP("Controller", "No change: the sound as it is")},
    {QT_TRANSLATE_NOOP("Controller", "Acoustic"), QT_TRANSLATE_NOOP("Controller", "Guitars and unplugged music")},
    {QT_TRANSLATE_NOOP("Controller", "Bass Booster"), QT_TRANSLATE_NOOP("Controller", "More bass")},
    {QT_TRANSLATE_NOOP("Controller", "Bass Reducer"), QT_TRANSLATE_NOOP("Controller", "Less bass")},
    {QT_TRANSLATE_NOOP("Controller", "Classical"), QT_TRANSLATE_NOOP("Controller", "Orchestras and classical")},
    {QT_TRANSLATE_NOOP("Controller", "Dance"), QT_TRANSLATE_NOOP("Controller", "Punchy beats")},
    {QT_TRANSLATE_NOOP("Controller", "Deep"), QT_TRANSLATE_NOOP("Controller", "Dark, full sound")},
    {QT_TRANSLATE_NOOP("Controller", "Electronic"), QT_TRANSLATE_NOOP("Controller", "EDM and electronic")},
    {QT_TRANSLATE_NOOP("Controller", "Hip-Hop"), QT_TRANSLATE_NOOP("Controller", "Hip-hop and rap")},
    {QT_TRANSLATE_NOOP("Controller", "Jazz"), QT_TRANSLATE_NOOP("Controller", "Jazz")},
    {QT_TRANSLATE_NOOP("Controller", "Latin"), QT_TRANSLATE_NOOP("Controller", "Latin music")},
    {QT_TRANSLATE_NOOP("Controller", "Loudness"), QT_TRANSLATE_NOOP("Controller", "Fuller sound at low volume")},
    {QT_TRANSLATE_NOOP("Controller", "Lounge"), QT_TRANSLATE_NOOP("Controller", "Laid-back background music")},
    {QT_TRANSLATE_NOOP("Controller", "Piano"), QT_TRANSLATE_NOOP("Controller", "Piano and keys")},
    {QT_TRANSLATE_NOOP("Controller", "Pop"), QT_TRANSLATE_NOOP("Controller", "Pop and vocals up front")},
    {QT_TRANSLATE_NOOP("Controller", "R&B"), QT_TRANSLATE_NOOP("Controller", "R&B and soul")},
    {QT_TRANSLATE_NOOP("Controller", "Rock"), QT_TRANSLATE_NOOP("Controller", "Rock and guitars")},
    {QT_TRANSLATE_NOOP("Controller", "Small Speakers"), QT_TRANSLATE_NOOP("Controller", "Small or portable speakers")},
    {QT_TRANSLATE_NOOP("Controller", "Spoken Word"), QT_TRANSLATE_NOOP("Controller", "Podcasts and audiobooks")},
    {QT_TRANSLATE_NOOP("Controller", "Treble Booster"), QT_TRANSLATE_NOOP("Controller", "More detail and sparkle")},
    {QT_TRANSLATE_NOOP("Controller", "Treble Reducer"), QT_TRANSLATE_NOOP("Controller", "Less harsh, less hiss")},
    {QT_TRANSLATE_NOOP("Controller", "Vocal Booster"), QT_TRANSLATE_NOOP("Controller", "Voices up front")},
    {QT_TRANSLATE_NOOP("Controller", "Laptop Speakers"), QT_TRANSLATE_NOOP("Controller", "Built-in laptop speakers")},
    {QT_TRANSLATE_NOOP("Controller", "Movies"), QT_TRANSLATE_NOOP("Controller", "Films and series: rumble and clear dialogue")},
    {QT_TRANSLATE_NOOP("Controller", "Gaming"), QT_TRANSLATE_NOOP("Controller", "Games: footsteps and cues stand out")},
    {QT_TRANSLATE_NOOP("Controller", "Late Night"), QT_TRANSLATE_NOOP("Controller", "Quiet hours: soft bass, clear voices")},
    {QT_TRANSLATE_NOOP("Controller", "Warm"), QT_TRANSLATE_NOOP("Controller", "Relaxed, easy on the ears")},
    {QT_TRANSLATE_NOOP("Controller", "Video Call"), QT_TRANSLATE_NOOP("Controller", "Meetings and calls")},
};

static Preset builtin(const std::array<double, 6> &db)
{
    QList<QPair<double, double>> pts;
    for (int i = 0; i < 6; ++i) pts << qMakePair(kPointHz[i], db[i]);
    return fromPoints(pts);
}

static const QStringList kTypes{"PK", "LSC", "HSC"};

static QString presetDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/presets";
}

// A user preset is a file by its name.
static bool usableName(const QString &name)
{
    return !name.isEmpty() && !name.contains('/') && !name.startsWith('.');
}

static bool save(const QString &path, const QByteArray &data) // whole, or not at all
{
    QSaveFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(data) == data.size() && f.commit();
}

static QString groupOf(const QVariantMap &dev)
{
    return "devices/" + dev.value("key").toString().replace('/', '_');
}

Controller::Controller(bool live, QObject *parent)
    : QObject(parent), backend_(makeBackend()), live_(live)
{
    connect(this, &Controller::bandsChanged, this, &Controller::valuesChanged); // a load/add/remove changes values too
    connect(this, &Controller::stateChanged, this, &Controller::loudnessNowChanged);
    // stateChanged fires on every tweak; the per-output list (a Repeater of combo
    // boxes in Settings) is only re-sent when it actually changed.
    connect(this, &Controller::stateChanged, this, [this] {
        QVariantList now = devicePresets();
        if (now != devicePresetsSeen_) { devicePresetsSeen_ = std::move(now); emit devicePresetsChanged(); }
    });
    // Edits closer together than this are one undo step (a drag, a scroll).
    burst_.setSingleShot(true);
    burst_.setInterval(700);
    connect(&burst_, &QTimer::timeout, this, [this] { settled_ = snapshot(); });

    QDir().mkpath(presetDir());
    refreshDevices();
    QVariantMap dev = findDevice(wantedSink());
    if (dev.isEmpty() && !devices_.isEmpty()) dev = devices_.first().toMap(); // stale suzune_eq default
    if (!dev.isEmpty()) setDevice(dev);

    if (!live_) {
        enabled_ = QSettings().value("enabled").toBool();
        return;
    }

    debounce_.setSingleShot(true);
    debounce_.setInterval(10); // a drag moves many times per frame
    connect(&debounce_, &QTimer::timeout, this, [this] { if (enabled_) backend_->update(dsp()); });

    // Follow outputs like EasyEffects does: default sink changes, headphones
    // plugged into the jack (port change), Bluetooth devices coming and going.
    // A burst of sound server events is one check.
    poll_.setSingleShot(true);
    poll_.setInterval(20);
    connect(&Pulse::get(), &Pulse::outputsChanged, this, &Controller::outputsChanged);
    setExcluded(QSettings().value("excluded").toStringList());
    connect(&poll_, &QTimer::timeout, this, &Controller::poll);

    calm_.setSingleShot(true);
    calm_.setInterval(30000);
    connect(&calm_, &QTimer::timeout, this, [this] { tries_ = 0; });

    // At login the sound server may not be up yet: then the EQ starts once an output appears.
    enabled_ = QSettings().value("enabled").toBool();
    revive();
}

Controller::~Controller() = default; // backend dtor removes the EQ sink

void Controller::refreshDevices()
{
    QVariantList l;
    QHash<QString, double> volumes;
    for (const SinkInfo &s : Pulse::get().sinks()) {
        if (s.name == kSink) continue;
        volumes[s.name] = s.volume;
        const bool bt = s.props["device.bus"] == "bluetooth" || s.props["device.api"] == "bluez5";

        QString kind = "Output";
        if (bt) kind = "Bluetooth";
        else if (!s.portType.isEmpty()) kind = s.portType; // Speaker, Headphones, HDMI...
        else if (s.props["device.bus"] == "usb") kind = "USB";

        const QString label = (!bt && s.ports > 1 && !s.portDescription.isEmpty()) ? s.portDescription + " — " + s.description : s.description;
        l << QVariantMap{{"key", s.port.isEmpty() ? s.name : s.name + "#" + s.port},
                         {"sink", s.name}, {"label", label}, {"kind", kind}};
    }
    if (volumes != volumes_) {
        volumes_ = volumes;
        if (live_ && enabled_ && loudness() != "off") debounce_.start();
        emit loudnessNowChanged();
    }
    if (l != devices_) {
        devices_ = l;
        for (const auto &d : l) qCDebug(lcSuzune).noquote() << "output found:" << d.toMap()["label"].toString() << "·" << d.toMap()["key"].toString();
        emit devicesChanged();
    }
}

QString Controller::wantedSink() const
{
    const QString chosen = QSettings().value("output").toString(); // manual choice in Settings
    if (!chosen.isEmpty() && !findDevice(chosen).isEmpty()) return chosen;
    const QString sink = Pulse::get().defaultSink();
    if (sink.isEmpty() || sink == kSink) return device_.value("sink").toString(); // stale: see poll()
    return sink;
}

void Controller::setOutput(const QString &sink)
{
    QSettings().setValue("output", sink);
    emit stateChanged();
    if (live_) poll();
    else if (QVariantMap dev = findDevice(wantedSink()); !dev.isEmpty() && dev["key"] != device_["key"]) setDevice(dev);
}

QString Controller::output() const { return QSettings().value("output").toString(); }

QVariantMap Controller::findDevice(const QString &sink) const
{
    for (const auto &d : devices_)
        if (d.toMap()["sink"] == sink) return d.toMap();
    return {};
}

void Controller::setExcluded(const QStringList &apps) { backend_->setExcluded(apps); }

void Controller::outputsChanged()
{
    if (live_ && !poll_.isActive()) poll_.start();
}

void Controller::poll()
{
    refreshDevices();
    QVariantMap dev = findDevice(wantedSink());
    if (dev.isEmpty()) {
        // Our output vanished (Bluetooth off, USB DAC unplugged): step aside and
        // take whatever output the session manager falls back to.
        if (!device_.isEmpty()) qCDebug(lcSuzune).noquote() << "output gone:" << device_["key"].toString();
        backend_->stop();
        device_.clear();
        refreshDevices();
        dev = findDevice(Pulse::get().defaultSink());
        if (dev.isEmpty() && !devices_.isEmpty()) dev = devices_.first().toMap();
        if (dev.isEmpty()) { emit stateChanged(); return; }
    }
    if (dev["key"] != device_["key"]) setDevice(dev);
    revive();
    // Up to 0.1.3 the EQ sink was the default, and the session manager remembers that.
    if (enabled_ && Pulse::get().defaultSink() == kSink)
        Pulse::get().setDefaultSink(device_["sink"].toString());
}

bool Controller::startEq()
{
    // We came up before the sound server did, and it turns out to be PipeWire.
    if (!backend_->running() && backend_->name() != "PipeWire" && Pulse::get().isPipeWire()) {
        backend_ = makeBackend();
        setExcluded(QSettings().value("excluded").toStringList());
    }
    const bool ok = backend_->start(dsp(), device_["sink"].toString());
    qCDebug(lcSuzune).noquote() << "equalizer" << (ok ? "running through" : "FAILED to start through") << backend_->name() << "to" << device_["sink"].toString();
    return ok;
}

// On, but not running: the sound server restarted, or the filter process died. Gives up
// after a few tries in a row, so a broken setup isn't restarted forever; the setting stays
// on for the next launch.
void Controller::revive()
{
    if (!live_ || !enabled_ || device_.isEmpty() || backend_->running()) return;
    if (++tries_ > 5) {
        qCWarning(lcSuzune, "the equalizer keeps stopping: giving up until it's turned on again");
        backend_->stop();
        enabled_ = false;
    } else {
        calm_.start();
        if (!startEq()) QTimer::singleShot(1000, this, &Controller::outputsChanged);
    }
    emit stateChanged();
}

void Controller::setDevice(const QVariantMap &dev)
{
    const bool sinkChanged = dev["sink"] != device_["sink"];
    device_ = dev;
    comparing_ = false;
    QSettings s;
    s.beginGroup(groupOf(dev));
    if (s.contains("state")) {
        cur_ = parseAutoEq(s.value("state").toString());
        preset_ = s.value("preset", "Flat").toString();
        modified_ = s.value("modified").toBool();
    } else {
        cur_ = {};
        preset_ = "Flat";
        modified_ = false;
    }
    s.endGroup();
    qCDebug(lcSuzune).noquote() << "output in use:" << dev["label"].toString() << "· preset" << preset_ << "·" << cur_.bands.size() << "bands";
    saveState(); // also records the device label
    resetHistory();

    emit bandsChanged();
    emit responseChanged();
    emit stateChanged();
    if (live_ && enabled_) {
        if (sinkChanged) startEq(); // poll() retries if it fails
        else debounce_.start(); // same sink, other port (jack): just swap filters
    }
}

void Controller::saveState() const
{
    if (device_.isEmpty()) return;
    QSettings s;
    s.beginGroup(groupOf(device_));
    s.setValue("label", device_["label"]);
    s.setValue("state", toAutoEq(cur_));
    s.setValue("preset", preset_);
    s.setValue("modified", modified_);
}

QVariantList Controller::devicePresets() const
{
    const QString currentGroup = device_.isEmpty() ? QString() : groupOf(device_).mid(8); // drop "devices/"
    QStringList connected;
    for (const auto &d : devices_) connected << groupOf(d.toMap()).mid(8);
    QSettings s;
    s.beginGroup("devices");
    QVariantList now, on, off;
    for (const QString &g : s.childGroups()) {
        const QVariantMap e{{"group", g},
                            {"label", s.value(g + "/label", g).toString()},
                            {"preset", s.value(g + "/preset", "Flat").toString()},
                            {"modified", s.value(g + "/modified").toBool()},
                            {"connected", connected.contains(g)},
                            {"current", g == currentGroup}};
        (g == currentGroup ? now : connected.contains(g) ? on : off) << e;
    }
    return now + on + off;
}

bool Controller::setDevicePreset(const QString &group, const QString &name)
{
    if (!device_.isEmpty() && group == groupOf(device_).mid(8)) return loadPreset(name);
    Preset p;
    if (group.isEmpty() || group.contains('/') || !readPreset(name, p)) return false;
    QSettings s;
    s.beginGroup("devices/" + group);
    s.setValue("state", toAutoEq(p));
    s.setValue("preset", name);
    s.setValue("modified", false);
    s.endGroup();
    emit stateChanged();
    return true;
}

void Controller::forgetDevice(const QString &group)
{
    if (group.isEmpty() || group.contains('/') || (!device_.isEmpty() && group == groupOf(device_).mid(8))) return;
    QSettings().remove("devices/" + group);
    emit stateChanged();
}

bool Controller::softClip() const { return QSettings().value("softClip").toBool(); }

void Controller::setSoftClip(bool on)
{
    if (on == softClip()) return;
    QSettings().setValue("softClip", on);
    settingChanged();
}

void Controller::setComparing(bool on)
{
    if (on == comparing_ || !live_ || !enabled_) return;
    comparing_ = on;
    debounce_.start();
    emit stateChanged();
}

bool Controller::neverUsed() const { return !QSettings().contains("enabled"); }

void Controller::settingChanged()
{
    comparing_ = false;
    if (live_) debounce_.start();
    emit stateChanged();
}

QString Controller::loudness() const
{
    const QString level = QSettings().value("loudness").toString();
    return loudnessLevels().contains(level) ? level : "off";
}

void Controller::setLoudness(const QString &level)
{
    if (level == loudness() || !loudnessLevels().contains(level)) return;
    QSettings().setValue("loudness", level);
    settingChanged();
}

Lift Controller::lift() const // the sound server's percent is a cubic scale
{
    return loudnessLift(int(loudnessLevels().indexOf(loudness())), 60 * std::log10(std::clamp(volume() / 100, 0.01, 1.0)));
}

QVariantMap Controller::loudnessNow() const
{
    const Lift l = lift();
    return {{"volume", qRound(volume())}, {"bass", l.bass}, {"treble", l.treble}};
}

int Controller::balance() const { return std::clamp(QSettings().value("balance").toInt(), -100, 100); }

void Controller::setBalance(int percent)
{
    percent = std::clamp(percent, -100, 100);
    if (percent == balance()) return;
    QSettings().setValue("balance", percent);
    settingChanged();
}

bool Controller::crossfeed() const
{
    return !device_.isEmpty() && QSettings().value(groupOf(device_) + "/crossfeed").toBool();
}

void Controller::setCrossfeed(bool on)
{
    if (device_.isEmpty() || on == crossfeed()) return;
    QSettings().setValue(groupOf(device_) + "/crossfeed", on);
    settingChanged();
}

// What the backend runs: the current preset, plus the settings that apply to any preset.
Preset Controller::dsp()
{
    Preset e = effective(cur_);
    e.softClip = softClip();
    e.crossfeed = crossfeed();
    e.balance = balance() / 100.0;
    addLoudness(e, lift());
    if (comparing_) { // same filters at 0 dB, so switching is only a change of values
        const double level = loudnessChange(e, music_);
        for (Band &b : e.bands) b.gain = 0;
        e.preamp = level;
        e.limit = level > 0;
        e.crossfeed = false;
    }
    bandGain_.resize(kMusicBands);
    for (int b = 0; b < kMusicBands; ++b) bandGain_[b] = std::pow(10, responseDb(e, musicBandHz(b)) / 10);
    return e;
}

void Controller::hear(const QList<double> &music)
{
    if (!enabled_ || bandGain_.size() != music.size()) return;
    music_.resize(music.size());
    for (int b = 0; b < music.size(); ++b) music_[b] += 0.01 * (music[b] / bandGain_[b] - music_[b]); // ~3 s at 30 a second
}

void Controller::setEnabled(bool on)
{
    if (on == enabled_) return;
    comparing_ = false;
    if (!live_) enabled_ = on;
    else if (on) { tries_ = 0; enabled_ = !device_.isEmpty() && startEq(); }
    else { backend_->stop(); enabled_ = false; }
    qCDebug(lcSuzune) << "equalizer turned" << (on ? "on" : "off");
    QSettings().setValue("enabled", enabled_);
    emit stateChanged();
}

QVariantList Controller::bands() const
{
    QVariantList l;
    for (const Band &b : cur_.bands)
        l << QVariantMap{{"type", b.type}, {"freq", b.freq}, {"gain", b.gain}, {"q", b.q}};
    return l;
}

void Controller::setPreamp(double db)
{
    cur_.preamp = std::clamp(db, -30.0, 30.0);
    touched();
}

void Controller::setBand(int i, const QString &key, const QVariant &v)
{
    if (i < 0 || i >= cur_.bands.size()) return;
    Band &b = cur_.bands[i];
    if (key == "type") {
        if (!kTypes.contains(v.toString())) return;
        b.type = v.toString();
    }
    else if (key == "freq") b.freq = std::clamp(v.toDouble(), 20.0, 20000.0);
    else if (key == "gain") b.gain = std::clamp(v.toDouble(), -30.0, 30.0);
    else if (key == "q") b.q = std::clamp(v.toDouble(), 0.1, 10.0);
    else return;
    if (key != "gain") emit bandsChanged(); // gain is slider-driven: don't rebuild delegates mid-drag
    touched();
}

void Controller::addBand(const QString &type, double freq, double gain, double q)
{
    if (!kTypes.contains(type)) return;
    cur_.bands << Band{type, std::clamp(freq, 20.0, 20000.0), std::clamp(gain, -30.0, 30.0), std::clamp(q, 0.1, 10.0)};
    emit bandsChanged();
    touched();
}

void Controller::removeBand(int i)
{
    if (i < 0 || i >= cur_.bands.size()) return;
    cur_.bands.removeAt(i);
    emit bandsChanged();
    touched();
}

QVariantMap Controller::tone() const
{
    QVariantMap m;
    for (const QString &k : toneKeys()) m[k] = toneValue(cur_, k);
    return m;
}

QVariantMap Controller::presetTone(const QString &name) const
{
    Preset p;
    readPreset(name, p); // unknown preset: p stays default, so this gives the defaults
    QVariantMap m;
    for (const QString &k : toneKeys()) m[k] = toneValue(p, k);
    return m;
}

bool Controller::setTone(const QString &key, double value)
{
    if (!setToneValue(cur_, key, value)) return false;
    if (key == "auto_preamp") emit bandsChanged(); // preamp slider enable state
    touched();
    return true;
}

double Controller::effectivePreamp() const { return effective(cur_).preamp; }

void Controller::touched()
{
    if (!burst_.isActive()) { // first edit of a burst: what came before is the undo step
        undo_ << settled_;
        if (undo_.size() > 100) undo_.removeFirst();
        redo_.clear();
        emit historyChanged();
    }
    burst_.start();
    comparing_ = false;
    emit valuesChanged();
    modified_ = true;
    saveState();
    emit responseChanged();
    emit stateChanged();
    if (live_) debounce_.start();
}

// The user's note on a preset is a comment line in its file, so it goes along when the
// preset is renamed, backed up or copied; other EQ apps skip it.
static const QString kNote = "# suzune-note: ";

static QString noteOf(const QString &name)
{
    if (name.contains('/')) return {};
    QFile f(presetDir() + "/" + name + ".txt");
    if (!f.open(QIODevice::ReadOnly)) return {};
    const QString first = QString::fromUtf8(f.readLine()).trimmed();
    return first.startsWith(kNote) ? first.mid(kNote.size()) : QString();
}

bool Controller::setPresetNote(const QString &name, const QString &raw)
{
    if (isBuiltin(name) || !usableName(name)) return false;
    const QString note = raw.simplified().left(120); // one line
    if (note == noteOf(name)) return true;
    QFile f(presetDir() + "/" + name + ".txt");
    if (!f.open(QIODevice::ReadOnly)) return false;
    QByteArray text = f.readAll();
    if (text.startsWith(kNote.toUtf8())) text = text.mid(text.indexOf('\n') + 1);
    if (!note.isEmpty()) text.prepend((kNote + note + "\n").toUtf8());
    if (!save(f.fileName(), text)) return false;
    emit presetsChanged();
    return true;
}

QString Controller::presetTitle(const QString &name) const
{
    return isBuiltin(name) ? tr(name.toUtf8().constData()) : name;
}

QString Controller::presetHint(const QString &name, bool translated) const
{
    const char *h = kHints.value(name);
    return !h ? noteOf(name) : translated ? tr(h) : QString::fromUtf8(h);
}

bool Controller::isBuiltin(const QString &name) const
{
    return std::any_of(kBuiltins.begin(), kBuiltins.end(), [&](auto &b) { return b.first == name; });
}

QStringList Controller::presets() const
{
    QStringList l;
    for (const auto &b : kBuiltins) l << b.first;
    for (const QString &f : QDir(presetDir()).entryList({"*.txt"}, QDir::Files, QDir::Name | QDir::IgnoreCase))
        if (!isBuiltin(f.chopped(4))) l << f.chopped(4);
    return l;
}

bool Controller::readPreset(const QString &name, Preset &out) const
{
    for (const auto &b : kBuiltins)
        if (b.first == name) {
            static QHash<QString, Preset> fitted; // the slider fit is costly; built-ins never change
            if (!fitted.contains(name)) fitted.insert(name, builtin(b.second));
            out = fitted.value(name);
            return true;
        }
    if (name.contains('/')) return false;
    QFile f(presetDir() + "/" + name + ".txt");
    if (!f.open(QIODevice::ReadOnly)) return false;
    out = parseAutoEq(QString::fromUtf8(f.readAll()));
    return true;
}

void Controller::settle()
{
    if (burst_.isActive()) { burst_.stop(); settled_ = snapshot(); }
}

void Controller::checkpoint()
{
    settle();
    undo_ << snapshot();
    if (undo_.size() > 100) undo_.removeFirst();
    redo_.clear();
    emit historyChanged();
}

void Controller::restore(const Snapshot &s)
{
    comparing_ = false;
    cur_ = s.sound;
    preset_ = s.preset;
    modified_ = s.modified;
    settled_ = s;
    saveState();
    emit bandsChanged();
    emit responseChanged();
    emit stateChanged();
    emit historyChanged();
    if (live_) debounce_.start();
}

void Controller::resetHistory()
{
    burst_.stop();
    undo_.clear();
    redo_.clear();
    settled_ = snapshot();
    emit historyChanged();
}

bool Controller::undo()
{
    settle();
    if (undo_.isEmpty()) return false;
    redo_ << snapshot();
    restore(undo_.takeLast());
    return true;
}

bool Controller::redo()
{
    settle();
    if (redo_.isEmpty()) return false;
    undo_ << snapshot();
    restore(redo_.takeLast());
    return true;
}

bool Controller::loadPreset(const QString &name)
{
    Preset p;
    if (!readPreset(name, p)) return false;
    qCDebug(lcSuzune).noquote() << "preset loaded:" << name;
    checkpoint();
    comparing_ = false;
    cur_ = p;
    preset_ = name;
    modified_ = false;
    settled_ = snapshot();
    saveState();
    emit bandsChanged();
    emit responseChanged();
    emit stateChanged();
    if (live_) debounce_.start();
    return true;
}

// Pins, outputs and the undo history know presets by name: they follow the new one.
bool Controller::renamePreset(const QString &from, const QString &raw)
{
    const QString to = raw.trimmed();
    if (isBuiltin(from) || !usableName(from) || isBuiltin(to) || !usableName(to)) return false;
    if (!QFile::rename(presetDir() + "/" + from + ".txt", presetDir() + "/" + to + ".txt")) return false; // never overwrites
    QSettings s;
    QStringList pins = s.value("pinned").toStringList();
    for (QString &pin : pins)
        if (pin == from) pin = to;
    s.setValue("pinned", pins);
    s.beginGroup("devices");
    for (const QString &g : s.childGroups())
        if (s.value(g + "/preset").toString() == from) s.setValue(g + "/preset", to);
    s.endGroup();
    const auto follow = [&](QString &name) { if (name == from) name = to; };
    follow(preset_);
    follow(settled_.preset);
    for (Snapshot &x : undo_) follow(x.preset);
    for (Snapshot &x : redo_) follow(x.preset);
    emit presetsChanged();
    emit stateChanged();
    return true;
}

bool Controller::savePreset(const QString &raw)
{
    const QString name = raw.trimmed();
    if (!usableName(name) || isBuiltin(name)) return false;
    const QString note = noteOf(name); // saving over a preset keeps it
    if (!save(presetDir() + "/" + name + ".txt", ((note.isEmpty() ? QString() : kNote + note + "\n") + toAutoEq(cur_)).toUtf8())) return false;
    preset_ = name;
    modified_ = false;
    saveState();
    emit presetsChanged();
    emit stateChanged();
    return true;
}

QStringList Controller::pinned() const
{
    QStringList l = QSettings().value("pinned").toStringList();
    const QStringList all = presets();
    l.removeIf([&](const QString &n) { return !all.contains(n); }); // deleted meanwhile
    return l;
}

void Controller::setPinned(const QString &name, bool on)
{
    QStringList l = QSettings().value("pinned").toStringList();
    l.removeAll(name);
    if (on) l << name;
    QSettings().setValue("pinned", l);
    emit presetsChanged();
}

bool Controller::deletePreset(const QString &name)
{
    if (isBuiltin(name) || name.contains('/') || !QFile::remove(presetDir() + "/" + name + ".txt"))
        return false;
    setPinned(name, false); // also emits presetsChanged
    if (preset_ == name) { // keep the sound, just detach it from the deleted preset
        modified_ = true;
        saveState();
        emit stateChanged();
    }
    return true;
}

bool Controller::importFile(const QUrl &url)
{
    QFile f(url.toLocalFile());
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QString note = QString::fromUtf8(f.peek(1024)).section('\n', 0, 0);
    const Preset parsed = f.peek(4) == "RIFF" ? fromImpulse(f.read(32 << 20)) // .irs, .wav
                                              : parseAutoEq(QString::fromUtf8(f.read(1 << 20)));
    if (parsed.bands.isEmpty()) return false;
    const Preset p = forControls(parsed); // knobs + sliders show it, same sound
    // autoeq.app names it "… ParametricEq", the AutoEQ repo "… ParametricEQ"
    QString name = QFileInfo(f).completeBaseName().remove(" ParametricEQ", Qt::CaseInsensitive)
                       .remove(" GraphicEQ", Qt::CaseInsensitive).trimmed();
    if (isBuiltin(name)) name += " (AutoEQ)";
    cur_ = p;
    emit bandsChanged();
    touched();
    if (!savePreset(name)) return false;
    if (note.startsWith(kNote)) setPresetNote(name, note.mid(kNote.size()));
    return true;
}

bool Controller::exportFile(const QUrl &url) const
{
    QFile f(url.toLocalFile());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    return f.write(toAutoEq(baked(cur_)).toUtf8()) > 0; // tone baked in, works in any EQ app
}

QString Controller::beforeRestore()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/before-restore.json";
}

bool Controller::backup(const QUrl &url) const
{
    const QSettings s;
    QJsonObject settings, own;
    for (const QString &k : s.allKeys())
        if (const auto v = QJsonValue::fromVariant(s.value(k)); !v.isNull()) settings[k] = v;
    for (const QString &name : presets()) {
        if (isBuiltin(name)) continue;
        QFile f(presetDir() + "/" + name + ".txt");
        if (!f.open(QIODevice::ReadOnly)) return false;
        own[name] = QString::fromUtf8(f.readAll());
    }
    const QJsonObject all{{"suzuneBackup", 1}, {"autostart", Shell::autostartOn()}, {"settings", settings}, {"presets", own}};
    return save(url.toLocalFile(), QJsonDocument(all).toJson());
}

bool Controller::restoreBackup(const QUrl &url)
{
    QFile f(url.toLocalFile());
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonObject all = QJsonDocument::fromJson(f.read(32 << 20)).object();
    if (all["suzuneBackup"].toInt() != 1 || !all["settings"].isObject() || !all["presets"].isObject()) return false;
    const QJsonObject settings = all["settings"].toObject(), own = all["presets"].toObject();
    for (auto it = own.begin(); it != own.end(); ++it) // names become file names
        if (!usableName(it.key()) || isBuiltin(it.key()) || !it->isString()) return false;

    if (!backup(QUrl::fromLocalFile(beforeRestore()))) return false;
    for (auto it = own.begin(); it != own.end(); ++it)
        if (!save(presetDir() + "/" + it.key() + ".txt", it->toString().toUtf8())) return false;
    QSettings s;
    s.clear();
    for (auto it = settings.begin(); it != settings.end(); ++it)
        s.setValue(it.key(), it->isArray() ? QVariant(it->toVariant().toStringList()) : it->toVariant());
    s.setValue("restored", true);
    s.sync();
    if (all["autostart"].isBool() && all["autostart"].toBool() != Shell::autostartOn()) Shell::writeAutostart(all["autostart"].toBool());
    return s.status() == QSettings::NoError;
}

bool Controller::takeRestored()
{
    QSettings s;
    const bool yes = s.value("restored").toBool();
    s.remove("restored");
    return yes;
}

QVariantList Controller::response(int points, const QString &preset) const
{
    Preset eff;
    if (preset.isEmpty()) eff = effective(cur_);
    else if (!readPreset(preset, eff)) return {};
    else eff = effective(eff); // its sliders and knobs too
    QVariantList l;
    for (int i = 0; i < points; ++i)
        l << responseDb(eff, 20 * std::pow(1000.0, double(i) / std::max(1, points - 1)));
    return l;
}
