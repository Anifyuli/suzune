#pragma once
#include <QByteArray>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>
#include <complex>
#include <vector>

// AutoEQ filter types: PK (peaking), LSC (low shelf), HSC (high shelf).
struct Band {
    QString type = "PK";
    double freq = 1000, gain = 0, q = 1;
};

struct Preset {
    double preamp = 0;
    QList<Band> bands;
    // AutoEQ-style tone layer on top of the bands; only non-default values stored.
    // Keys: bass_gain bass_freq bass_q treble_gain treble_freq treble_q tilt auto_preamp,
    // plus the graphic EQ g31 g62 g125 g250 g500 g1000 g2000 g4000 g8000 g16000 (dB)
    QMap<QString, double> tone;
    // Settings, not saved in presets: set on the DSP copy only.
    bool softClip = false, crossfeed = false, limit = false;
    double balance = 0; // -1 (left only) .. 1 (right only)
};

QStringList toneKeys();
double toneValue(const Preset &p, const QString &key);
bool setToneValue(Preset &p, const QString &key, double v); // clamps; false if unknown key

// Bands + tone filters + (auto) preamp, ready for DSP. The tone filters are
// always present (maybe at 0 dB) so the filter graph shape never changes.
Preset effective(const Preset &p);
// Ears lose the lows first, then the highs, as sound gets quieter: adds that back to an
// effective() preset, more the further the output's volume is below 0 dB. Always two
// filters (0 dB at full volume). The rest keeps its level: the limiter catches the peaks.
struct Lift { double bass, treble; }; // dB
Lift loudnessLift(int strength, double volumeDb); // strength 0 (off) .. 3 (strong)
void addLoudness(Preset &e, Lift lift);
// Music as power in kMusicBands log-spaced bands, for loudnessChange().
inline constexpr int kMusicBands = 64;
double musicBandHz(int band);  // its centre
int musicBandOf(double hz);    // -1: outside
// How much louder (dB) an effective() preset makes this music to the ear (weighted like
// LUFS). Empty or silent: pink noise, a fair average.
double loudnessChange(const Preset &e, const QList<double> &music = {});
// effective() with 0 dB filters dropped and no tone: plain AutoEQ for other apps.
Preset baked(const Preset &p);
// Same curve (bands + tone) re-expressed on the 10-band graphic EQ, so the sliders show it.
// Keeps the preamp; approximate (octave peaks can't copy every shape exactly).
Preset toGraphic(const Preset &p);
// Graphic-EQ preset that follows a few (Hz, dB) points, interpolated on a log-frequency
// axis and held flat past the ends. Preamp cancels the highest boost.
Preset fromPoints(const QList<QPair<double, double>> &points);

// An imported AutoEQ preset spread over the controls, sounding exactly the same:
// its first low/high shelf go to the bass/treble knobs, the sliders show the rest of
// the curve, and the peaks plus one inverse peak per slider (cancelling the slider's
// approximation) stay as filters, so the total response is unchanged. A preset that
// already has a tone layer (one of ours) is returned as is.
Preset forControls(const Preset &p);

// AutoEQ / EqualizerAPO "ParametricEQ.txt" format. The tone layer is kept in a
// "# suzune key=value ..." comment line, which other EQ apps ignore. Reads EqualizerAPO's
// filter types by its own rules; what Suzune has no filter for (LP, HP, BP, GraphicEQ)
// is matched with shelves and peaks. "Channel:" sections: the left side is used for both.
Preset parseAutoEq(const QString &text);
QString toAutoEq(const Preset &p);
// A convolver impulse response (.irs/.wav, mono or stereo) as filters: its tone curve,
// averaged over both channels. No bands if unreadable or if it is a room/reverb.
Preset fromImpulse(const QByteArray &wav);
// (Hz, dB) points of a measurement or target file: REW exports, "20.3 102.9 29.1" lines.
using Curve = QList<QPair<double, double>>;
Curve parseCurve(const QString &text);
// Filters that take headphones from their measurements (averaged) to a target curve.
// calibration: the measuring rig's own error, taken off them. No bands if a curve is missing.
Preset fromMeasurement(const QList<Curve> &measured, const Curve &target, const Curve &calibration = {});

// RBJ cookbook biquad, normalized (a0 = 1). Same math PipeWire's bq_* use.
struct Coefs { double b0, b1, b2, a1, a2; };
Coefs design(const Band &b, double fs);

double responseDb(const Preset &p, double freq, double fs = 48000);
QString pwLabel(const QString &type); // PK -> bq_peaking, ...

// In-place iterative radix-2 FFT; size must be a power of two.
void fft(std::vector<std::complex<double>> &a);
