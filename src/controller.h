#pragma once
#include "backend.h"
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariant>

// Owns the EQ state. The output device is detected automatically (default
// sink + its active port), and every physical output — internal speaker,
// wired headphones/IEM, each Bluetooth device — keeps its own EQ state.
class Controller : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY stateChanged)
    // Rounds off peaks above -3 dBFS at the end of the chain (all outputs, all presets).
    Q_PROPERTY(bool softClip READ softClip WRITE setSoftClip NOTIFY stateChanged)
    // Fuller lows and highs at low volume (all outputs, all presets): off | subtle | normal | strong.
    Q_PROPERTY(QString loudness READ loudness WRITE setLoudness NOTIFY stateChanged)
    Q_PROPERTY(QVariantMap loudnessNow READ loudnessNow NOTIFY loudnessNowChanged) // {volume (%), bass, treble (dB)}
    // -100 (left only) .. 100 (right only); all outputs: it's about the listener's ears.
    Q_PROPERTY(int balance READ balance WRITE setBalance NOTIFY stateChanged)
    // Blends the channels a little, for headphones: kept for each output.
    Q_PROPERTY(bool crossfeed READ crossfeed WRITE setCrossfeed NOTIFY stateChanged)
    // A/B: the sound without Suzune, at the same loudness. Never stored; any change to the
    // sound goes back to the EQ.
    Q_PROPERTY(bool comparing READ comparing WRITE setComparing NOTIFY stateChanged)
    Q_PROPERTY(QString preset READ preset NOTIFY stateChanged)
    Q_PROPERTY(bool modified READ modified NOTIFY stateChanged)
    Q_PROPERTY(QString deviceLabel READ deviceLabel NOTIFY stateChanged)
    Q_PROPERTY(QString deviceKind READ deviceKind NOTIFY stateChanged)
    Q_PROPERTY(QString backend READ backendName NOTIFY stateChanged)
    // bandsChanged fires only on structural changes (load/add/remove), so
    // QML delegates are not rebuilt while a slider is being dragged.
    Q_PROPERTY(QVariantList bands READ bands NOTIFY bandsChanged)
    // Values (tone, preamp) notify on every change: controls show them, they do not
    // move themselves (see FineDrag in Main.qml).
    Q_PROPERTY(double preamp READ preamp WRITE setPreamp NOTIFY valuesChanged)
    Q_PROPERTY(QStringList presets READ presets NOTIFY presetsChanged)
    Q_PROPERTY(QStringList pinned READ pinned NOTIFY presetsChanged) // shown first, in pin order
    Q_PROPERTY(QVariantMap tone READ tone NOTIFY valuesChanged)
    Q_PROPERTY(double effectivePreamp READ effectivePreamp NOTIFY responseChanged)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(QString output READ output WRITE setOutput NOTIFY stateChanged) // "" = automatic
    Q_PROPERTY(QString sink READ sink NOTIFY stateChanged)
    // Every output seen so far with the preset it uses (EasyEffects-style autoload):
    // {group, label, preset, modified, connected, current}; current first.
    Q_PROPERTY(QVariantList devicePresets READ devicePresets NOTIFY devicePresetsChanged)
    // Undo/redo of the sound on this output: a drag or a burst of scrolling is one step.
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)

public:
    // live = false: CLI without a running instance; edits only the stored state.
    explicit Controller(bool live, QObject *parent = nullptr);
    ~Controller() override;

    bool softClip() const;
    void setSoftClip(bool on);
    static QStringList loudnessLevels() { return {"off", "subtle", "normal", "strong"}; }
    bool comparing() const { return comparing_; }
    void setComparing(bool on);
    Q_INVOKABLE bool neverUsed() const; // the EQ was never turned on: time for the guide
    QString loudness() const;
    void setLoudness(const QString &level);
    QVariantMap loudnessNow() const;
    int balance() const;
    void setBalance(int percent);
    bool crossfeed() const;
    void setCrossfeed(bool on);

    bool enabled() const { return enabled_; }
    void setEnabled(bool on);
    QString preset() const { return preset_; }
    bool modified() const { return modified_; }
    QString deviceLabel() const { return device_.value("label").toString(); }
    QString deviceKind() const { return device_.value("kind").toString(); }
    QString backendName() const { return backend_->name(); }
    QVariantList bands() const;
    double preamp() const { return cur_.preamp; }
    void setPreamp(double db);
    QStringList presets() const;
    QVariantList devices() const { return devices_; }
    const Preset &current() const { return cur_; }
    QVariantMap tone() const;
    double effectivePreamp() const;
    QString output() const;
    void setOutput(const QString &sink);
    QString sink() const { return device_.value("sink").toString(); }
    bool live() const { return live_; }
    void outputsChanged(); // a sink, card or the default changed: check soon
    void setExcluded(const QStringList &apps); // these bypass the EQ
    void hear(const QList<double> &music); // the output's spectrum, for a fair A/B

    bool canUndo() const { return !undo_.isEmpty(); }
    bool canRedo() const { return !redo_.isEmpty(); }
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();

    Q_INVOKABLE void setBand(int i, const QString &key, const QVariant &value);
    Q_INVOKABLE void addBand(const QString &type = "PK", double freq = 1000, double gain = 0, double q = 1);
    Q_INVOKABLE void removeBand(int i);
    Q_INVOKABLE bool setTone(const QString &key, double value);
    Q_INVOKABLE bool loadPreset(const QString &name);
    Q_INVOKABLE QVariantMap presetTone(const QString &name) const; // tone values as saved in a preset (defaults if none)
    Q_INVOKABLE bool savePreset(const QString &name);
    Q_INVOKABLE bool deletePreset(const QString &name);
    Q_INVOKABLE bool renamePreset(const QString &from, const QString &to); // false: bad name, or taken
    Q_INVOKABLE bool isBuiltin(const QString &name) const;
    Q_INVOKABLE QString presetTitle(const QString &name) const; // the name to show: a built-in's is translated
    Q_INVOKABLE QString presetHint(const QString &name, bool translated = true) const; // what a built-in is for, or the user's own note
    Q_INVOKABLE bool setPresetNote(const QString &name, const QString &note); // user presets
    Q_INVOKABLE void setPinned(const QString &name, bool pinned);
    QStringList pinned() const;
    QVariantList devicePresets() const;
    // Assign a preset to an output; it loads now if that output is in use, else when it shows up.
    Q_INVOKABLE bool setDevicePreset(const QString &group, const QString &preset);
    Q_INVOKABLE void forgetDevice(const QString &group); // not for the output in use
    Q_INVOKABLE bool importFile(const QUrl &url);
    Q_INVOKABLE bool exportFile(const QUrl &url) const;
    // All settings and the user's own presets in one file. Restoring replaces the settings,
    // keeps presets the file doesn't have, and needs a restart to show (see Shell). What was
    // there before goes to beforeRestore().
    Q_INVOKABLE bool backup(const QUrl &url) const;
    Q_INVOKABLE bool restoreBackup(const QUrl &url); // false: not a backup (nothing changed), or not writable
    static QString beforeRestore();
    Q_INVOKABLE bool takeRestored(); // true once after a restore, for the window to say so
    Q_INVOKABLE QVariantList bandsNow() const { return bands(); } // live values, for painting
    Q_INVOKABLE QVariantList response(int points, const QString &preset = {}) const; // dB, 20 Hz..20 kHz log-spaced; preset "" = current

signals:
    void stateChanged();
    void loudnessNowChanged(); // also when the output's volume does
    void bandsChanged();
    void valuesChanged(); // tone/preamp; also follows bandsChanged
    void devicePresetsChanged(); // only when the list would differ (not on every slider step)
    void responseChanged();
    void presetsChanged();
    void devicesChanged();
    void historyChanged();

private:
    Preset dsp();
    double volume() const { return volumes_.value(sink(), 100); }
    Lift lift() const;
    void settingChanged();
    void touched();
    void saveState() const;
    void poll();
    bool startEq();
    void revive();
    void refreshDevices();
    void setDevice(const QVariantMap &dev);
    QVariantMap findDevice(const QString &sink) const;
    QString wantedSink() const;
    bool readPreset(const QString &name, Preset &out) const;

    struct Snapshot { Preset sound; QString preset; bool modified; };
    Snapshot snapshot() const { return {cur_, preset_, modified_}; }
    void settle();                     // ends the current burst of edits
    void checkpoint();                 // before a one-off change (preset load)
    void restore(const Snapshot &s);
    void resetHistory();               // another output: its own history

    std::unique_ptr<Backend> backend_;
    Preset cur_;
    QString preset_ = "Flat";
    QVariantMap device_; // key, sink, label, kind
    bool live_, enabled_ = false, modified_ = false, comparing_ = false;
    QVariantList devices_;
    QList<double> music_;      // the last few seconds of it, without the EQ
    QList<double> bandGain_;   // power gain of the running filters in each band
    QHash<QString, double> volumes_; // sink -> percent, for loudness
    QVariantList devicePresetsSeen_; // last list QML was told about
    QTimer debounce_, poll_, burst_, calm_;
    int tries_ = 0; // restarts of the EQ since it was last calm
    QList<Snapshot> undo_, redo_;
    Snapshot settled_; // the sound before the current burst of edits
};
