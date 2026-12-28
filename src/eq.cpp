#include "eq.h"
#include <functional>
#include <QRegularExpression>
#include <QStringList>
#include <algorithm>
#include <bit>
#include <cmath>
#include <complex>

struct ToneSpec { const char *key; double def, min, max; };
static const ToneSpec kTone[] = {
    {"bass_gain", 0, -12, 12},     {"bass_freq", 105, 20, 500},       {"bass_q", 0.7, 0.1, 3},
    {"treble_gain", 0, -12, 12},   {"treble_freq", 10000, 1000, 20000}, {"treble_q", 0.7, 0.1, 3},
    {"tilt", 0, -2, 2},            {"auto_preamp", 0, 0, 1},
    // 10-band graphic EQ (octave peaks), key = "g" + centre in Hz.
    {"g31", 0, -12, 12}, {"g62", 0, -12, 12}, {"g125", 0, -12, 12}, {"g250", 0, -12, 12}, {"g500", 0, -12, 12},
    {"g1000", 0, -12, 12}, {"g2000", 0, -12, 12}, {"g4000", 0, -12, 12}, {"g8000", 0, -12, 12}, {"g16000", 0, -12, 12},
};

static const ToneSpec *spec(const QString &key)
{
    for (const auto &t : kTone)
        if (key == t.key) return &t;
    return nullptr;
}

QStringList toneKeys()
{
    QStringList l;
    for (const auto &t : kTone) l << t.key;
    return l;
}

double toneValue(const Preset &p, const QString &key)
{
    const ToneSpec *t = spec(key);
    return t ? p.tone.value(key, t->def) : 0;
}

bool setToneValue(Preset &p, const QString &key, double v)
{
    const ToneSpec *t = spec(key);
    if (!t || std::isnan(v)) return false;
    v = std::clamp(v, t->min, t->max);
    if (key == "auto_preamp") v = v >= 0.5 ? 1 : 0;
    if (std::abs(v - t->def) < 1e-9) p.tone.remove(key);
    else p.tone[key] = v;
    return true;
}

static double peakDb(const Preset &p) // highest point, 0 if it never goes above
{
    double peak = 0;
    for (int i = 0; i < 256; ++i) peak = std::max(peak, responseDb(p, 20 * std::pow(1000.0, i / 255.0)));
    return peak;
}

Preset effective(const Preset &p)
{
    Preset e;
    e.bands = p.bands;
    auto t = [&](const char *k) { return toneValue(p, k); };
    e.bands << Band{"LSC", t("bass_freq"), t("bass_gain"), t("bass_q")}
            << Band{"HSC", t("treble_freq"), t("treble_gain"), t("treble_q")};
    // ponytail: tilt = two gentle opposite shelves at 1 kHz, ~linear dB/oct over
    // 20 Hz..20 kHz (+-1 dB off). A true tilt would need a cascade of shelves.
    const double tilt = t("tilt") * 5;
    e.bands << Band{"LSC", 1000, -tilt, 0.4} << Band{"HSC", 1000, tilt, 0.4};
    for (const auto &s : kTone)
        if (s.key[0] == 'g') e.bands << Band{"PK", QString(s.key + 1).toDouble(), t(s.key), 1.41}; // Q 1.41 = one octave
    if (t("auto_preamp") > 0) { // AutoEQ-style: cancel the highest boost so nothing clips
        e.preamp = -peakDb(e);
    } else {
        e.preamp = p.preamp;
    }
    return e;
}

Lift loudnessLift(int strength, double volumeDb)
{
    if (strength <= 0) return {0, 0};
    const double bass = std::min(0.1 * strength * std::max(0.0, -volumeDb), 4.0 + 2 * strength);
    return {bass, 0.4 * bass};
}

void addLoudness(Preset &e, Lift lift)
{
    e.bands << Band{"LSC", 120, lift.bass, 0.7} << Band{"HSC", 8000, lift.treble, 0.7};
    e.limit = lift.bass > 0;
}

static constexpr double kMusicLo = 25, kMusicHi = 18000;

double musicBandHz(int b) { return kMusicLo * std::pow(kMusicHi / kMusicLo, (b + 0.5) / kMusicBands); }

int musicBandOf(double hz)
{
    const double b = std::log(hz / kMusicLo) / std::log(kMusicHi / kMusicLo) * kMusicBands;
    return b >= 0 && b < kMusicBands ? int(b) : -1;
}

double loudnessChange(const Preset &e, const QList<double> &music)
{
    const bool known = std::any_of(music.begin(), music.end(), [](double p) { return p > 0; });
    double before = 0, after = 0;
    for (int b = 0; b < kMusicBands; ++b) {
        const double f = musicBandHz(b), f2 = f * f, f4 = f2 * f2;
        const double lows = f2 / (f2 + 38 * 38); // BS.1770: less below 38 Hz, +4 dB above 1.7 kHz
        const double p = (known ? music.value(b) : 1) * lows * lows * (1 + 1.5 * f4 / (f4 + std::pow(1700, 4)));
        before += p;
        after += p * std::pow(10, responseDb(e, f) / 10);
    }
    return 10 * std::log10(after / before);
}

Preset baked(const Preset &p)
{
    Preset e = effective(p);
    // forControls() pairs: a slider and the peak that cancels it.
    for (int i = 0; i < e.bands.size(); ++i)
        for (int j = i + 1; j < e.bands.size(); ++j) {
            const Band &a = e.bands[i], &b = e.bands[j];
            if (a.type != b.type || a.freq != b.freq || a.q != b.q || std::abs(a.gain + b.gain) > 1e-6) continue;
            e.bands.removeAt(j);
            e.bands.removeAt(i--);
            break;
        }
    e.bands.removeIf([](const Band &b) { return std::abs(b.gain) < 0.05; });
    return e;
}

// Sliders whose combined response hits target(f) at every slider centre.
static Preset fitGraphic(const std::function<double(double)> &target)
{
    Preset g;
    QList<const ToneSpec *> keys;
    for (const auto &s : kTone)
        if (s.key[0] == 'g') keys << &s;
    // Neighbouring octave peaks overlap, so fit iteratively: nudge each slider
    // by what is still missing at its centre (converges in a few rounds).
    for (int round = 0; round < 12; ++round) {
        const Preset now = effective(g);
        for (const ToneSpec *s : keys) {
            const double f = QString(s->key + 1).toDouble();
            setToneValue(g, s->key, toneValue(g, s->key) + target(f) - responseDb(now, f));
        }
    }
    for (const ToneSpec *s : keys) setToneValue(g, s->key, std::round(toneValue(g, s->key) * 10) / 10);
    return g;
}

Preset toGraphic(const Preset &p)
{
    Preset src = effective(p);
    src.preamp = 0;
    Preset g = fitGraphic([&](double f) { return responseDb(src, f); });
    g.preamp = p.preamp;
    return g;
}

static double interpolate(const QList<QPair<double, double>> &pts, double f)
{
    if (pts.isEmpty()) return 0;
    if (f <= pts.first().first) return pts.first().second;
    for (int i = 1; i < pts.size(); ++i)
        if (f <= pts[i].first) {
            const double t = std::log(f / pts[i - 1].first) / std::log(pts[i].first / pts[i - 1].first);
            return pts[i - 1].second + t * (pts[i].second - pts[i - 1].second);
        }
    return pts.last().second;
}

Preset fromPoints(const QList<QPair<double, double>> &pts)
{
    Preset g = fitGraphic([&](double f) { return interpolate(pts, f); });
    g.preamp = -std::ceil(peakDb(effective(g)) * 10) / 10; // nothing clips
    return g;
}

// Filters whose summed response follows target(f) (dB), with the level in the preamp:
// two shelves (they land on the bass/treble knobs) plus peaks, each added where the fit
// is worst, all tuned by a pattern search.
static Preset fitCurve(const std::function<double(double)> &target)
{
    constexpr int N = 160, kPeaks = 14;
    std::vector<double> f(N), want(N), rest(N);
    for (int i = 0; i < N; ++i) want[i] = target(f[i] = 20 * std::pow(1000.0, i / double(N - 1)));
    const double floor = *std::max_element(want.begin(), want.end()) - 40; // deeper than this is just "silent"
    for (double &w : want) w = std::max(w, floor);
    std::vector<double> sorted = want;
    std::nth_element(sorted.begin(), sorted.begin() + N / 2, sorted.end());
    Preset out;
    out.preamp = sorted[N / 2];
    for (int i = 0; i < N; ++i) rest[i] = want[i] - out.preamp;

    auto curve = [&](const Band &b) {
        std::vector<double> c(N);
        const Preset one{0, {b}};
        for (int i = 0; i < N; ++i) c[i] = responseDb(one, f[i]);
        return c;
    };
    struct Fit { Band b; std::vector<double> c; double step[3] = {1, 0.1, 0.3}; }; // gain, ln freq, ln Q
    std::vector<Fit> fits;
    auto add = [&](const Band &b) {
        fits.push_back({b, curve(b)});
        for (int i = 0; i < N; ++i) rest[i] -= fits.back().c[i];
    };
    auto refine = [&](int rounds) {
        while (rounds--)
            for (Fit &t : fits)
                for (int k = 0; k < (t.b.type == "PK" ? 3 : 2); ++k) { // shelves keep their Q
                    auto cost = [&](const Band &b, const std::vector<double> &c) {
                        double e = 0.002 * b.gain * b.gain; // no huge filters cancelling each other
                        for (int i = 0; i < N; ++i) e += std::pow(rest[i] + t.c[i] - c[i], 2);
                        return e;
                    };
                    const double now = cost(t.b, t.c);
                    bool better = false;
                    for (double dir : {1.0, -1.0}) {
                        Band b = t.b;
                        const double d = dir * t.step[k];
                        if (k == 0) b.gain = std::clamp(b.gain + d, b.type == "PK" ? -30.0 : -12.0, b.type == "PK" ? 30.0 : 12.0);
                        else if (k == 1) b.freq = std::clamp(b.freq * std::exp(d), b.type == "HSC" ? 1000.0 : 20.0, b.type == "LSC" ? 500.0 : 20000.0);
                        else b.q = std::clamp(b.q * std::exp(d), 0.3, 10.0);
                        auto c = curve(b);
                        if (cost(b, c) >= now) continue;
                        for (int i = 0; i < N; ++i) rest[i] += t.c[i] - c[i];
                        t.b = b;
                        t.c = std::move(c);
                        better = true;
                        break;
                    }
                    t.step[k] *= better ? 1.5 : 0.5;
                    t.step[k] = std::clamp(t.step[k], 1e-3, 3.0);
                }
    };
    add({"LSC", 105, 0, 0.7});
    add({"HSC", 10000, 0, 0.7});
    refine(15);
    for (int n = 0; n < kPeaks; ++n) {
        const auto worst = std::max_element(rest.begin(), rest.end(), [](double a, double b) { return std::abs(a) < std::abs(b); });
        if (std::abs(*worst) < 0.25) break;
        add({"PK", f[worst - rest.begin()], *worst, 1});
        refine(15);
    }
    refine(80);
    for (const Fit &t : fits) {
        const Band b{t.b.type, std::round(t.b.freq * 10) / 10, std::round(t.b.gain * 100) / 100, std::round(t.b.q * 1000) / 1000};
        if (std::abs(b.gain) >= 0.05) out.bands << b;
    }
    return out;
}

// EqualizerAPO's shelf slope S (1 = 12 dB/oct) as a Q.
static double slopeQ(double gain, double s)
{
    const double A = std::pow(10.0, gain / 40);
    return 1 / std::sqrt(std::max(1e-4, (A + 1 / A) * (1 / s - 1) + 2));
}

// One "Filter: ON ..." line by EqualizerAPO's rules (BiQuadFilterFactory.cpp).
static bool parseFilter(QString line, Band &b)
{
    using RE = QRegularExpression;
    constexpr auto ci = RE::CaseInsensitiveOption;
    #define NUM R"(([-+]?(?:\d+\.?\d*|\.\d+)(?:e[-+]?\d+)?))"
    static const RE head(R"(^\s*Filter\s*\d*\s*:\s*ON\s+([a-z]+)\s*(.*)$)", ci), thousands(R"((\d)[,\x{A0}](\d{3})(?=(?:\.\d+)?\s*Hz))", ci),
        fc(R"(\bFc\s*)" NUM R"(\s*Hz)", ci), gain(R"(\bGain\s*)" NUM R"(\s*dB)", ci), qual(R"(\bQ\s*)" NUM, ci),
        bw(R"(\bBW\s+Oct\s*)" NUM, ci), slope("^" NUM R"(\s*dB)", ci);
    #undef NUM
    line.replace(thousands, "\\1\\2").replace(',', '.'); // 1,234 Hz; then decimal commas
    const auto h = head.match(line);
    if (!h.hasMatch()) return false;
    const QString type = h.captured(1).toUpper(), rest = h.captured(2);
    auto num = [&](const RE &re) { const auto m = re.match(rest); return m.hasMatch() ? m.captured(1).toDouble() : NAN; };
    static const QMap<QString, QString> types{
        {"PK", "PK"}, {"PEQ", "PK"}, {"MODAL", "PK"}, {"LS", "LSC"}, {"LSC", "LSC"}, {"LSQ", "LSC"}, // LSQ/HSQ: squig.link
        {"HS", "HSC"}, {"HSC", "HSC"}, {"HSQ", "HSC"}, {"LP", "LP"}, {"LPQ", "LP"}, {"HP", "HP"}, {"HPQ", "HP"}, {"BP", "BP"}, {"NO", "NO"}};
    b.type = types.value(type);
    b.freq = num(fc);
    if (b.type.isEmpty() || !(b.freq > 0)) return false; // AP and IIR too: nothing Suzune can show
    b.freq = std::min(b.freq, 23000.0); // below Nyquist
    b.gain = std::isnan(num(gain)) ? 0 : std::clamp(num(gain), -30.0, 30.0);
    double q = num(qual);
    if (b.type == "LSC" || b.type == "HSC") {
        const double s = num(slope) / 12, A = std::pow(10.0, b.gain / 40);
        if (s > 0) q = slopeQ(b.gain, s);
        if (q > 0 && !type.endsWith('C') && !type.endsWith('Q')) { // LS/HS: Fc is the corner, not the middle
            const double S = s > 0 ? s : 1 / ((1 / (q * q) - 2) / (A + 1 / A) + 1);
            const double shift = std::pow(10.0, std::abs(b.gain) / 80 / S);
            b.freq = b.type == "LSC" ? b.freq * shift : b.freq / shift;
        }
        if (!(q > 0)) q = slopeQ(b.gain, 0.9);
    } else {
        const double w0 = 2 * M_PI * b.freq / 48000;
        if (const double oct = num(bw); oct > 0) q = 1 / (2 * std::sinh(M_LN2 / 2 * oct * w0 / std::sin(w0)));
        if (!(q > 0)) q = b.type == "NO" ? 30 : M_SQRT1_2;
    }
    if (b.type == "NO") { // a -30 dB peak with the notch's own poles
        b.type = "PK";
        b.gain = -30;
        q /= std::pow(10.0, b.gain / 40);
    }
    b.q = std::clamp(q, 0.1, 100.0);
    return true;
}

Preset parseAutoEq(const QString &text)
{
    static const QRegularExpression pre(R"(^\s*Preamp:\s*([-+]?[\d.,]+)\s*dB)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression cmd(R"(^\s*(Channel|GraphicEQ)\s*:(.*)$)", QRegularExpression::CaseInsensitiveOption);

    Preset p, passes; // passes: LP/HP/BP, not filters Suzune has
    QList<QList<QPair<double, double>>> graphics;
    bool left = true; // one curve for both sides: with per-channel sections, the left one
    for (const QString &raw : text.split('\n')) {
        const QString line = raw.trimmed();
        if (line.startsWith("# suzune ")) {
            for (const QString &kv : line.mid(9).split(' ', Qt::SkipEmptyParts)) {
                bool ok;
                const double v = kv.section('=', 1).toDouble(&ok);
                if (ok) setToneValue(p, kv.section('=', 0, 0), v);
            }
            continue;
        }
        const auto c = cmd.match(line);
        if (c.hasMatch() && c.captured(1).compare("Channel", Qt::CaseInsensitive) == 0) {
            const QStringList ch = c.captured(2).toUpper().split(' ', Qt::SkipEmptyParts);
            left = ch.contains("ALL") || ch.contains("L") || ch.contains("1");
            continue;
        }
        if (!left) continue;
        Band b;
        if (c.hasMatch()) {
            QList<QPair<double, double>> pts;
            for (const QString &pt : c.captured(2).replace(',', '.').split(';')) {
                const QStringList v = pt.simplified().split(' ');
                bool okF = false, okG = false;
                const double f = v[0].toDouble(&okF), g = v.value(1).toDouble(&okG);
                if (okF && okG && f > 0 && std::isfinite(f) && std::isfinite(g)) pts << QPair{f, g};
            }
            std::sort(pts.begin(), pts.end());
            if (!pts.isEmpty()) graphics << pts;
        } else if (auto m = pre.match(line); m.hasMatch()) {
            p.preamp += m.captured(1).replace(',', '.').toDouble(); // several add up
        } else if (parseFilter(line, b)) {
            if (b.type == "LP" || b.type == "HP" || b.type == "BP") { passes.bands << b; continue; }
            b.freq = std::clamp(b.freq, 20.0, 20000.0);
            p.bands << b;
        }
    }
    if (!passes.bands.isEmpty() || !graphics.isEmpty()) {
        const Preset fit = fitCurve([&](double f) {
            double db = std::max(responseDb(passes, f), -100.0);
            for (const auto &g : graphics) db += interpolate(g, f);
            return db;
        });
        p.preamp += fit.preamp;
        p.bands << fit.bands;
    }
    p.preamp = std::clamp(p.preamp, -30.0, 30.0);
    return p;
}

// Samples of a WAV file (.irs is one too), one vector per channel; empty if unreadable.
static std::vector<std::vector<double>> readWav(const QByteArray &d, double &rate)
{
    auto u = [&](qsizetype at, int n) { quint64 v = 0; for (int i = n; i--;) v = v << 8 | quint8(d[at + i]); return v; };
    if (d.size() < 12 || !d.startsWith("RIFF") || d.mid(8, 4) != "WAVE") return {};
    int format = 0, channels = 0, bits = 0;
    for (qsizetype at = 12; at + 8 <= d.size();) {
        const QByteArray id = d.mid(at, 4);
        const qsizetype size = u(at + 4, 4);
        at += 8;
        if (size > d.size() - at) return {}; // cut short: half an impulse is another curve
        if (id == "fmt " && size >= 16) {
            format = u(at, 2);
            channels = u(at + 2, 2);
            rate = u(at + 4, 4);
            bits = u(at + 14, 2);
            if (format == 0xFFFE && size >= 26) format = u(at + 24, 2); // WAVE_FORMAT_EXTENSIBLE
        } else if (id == "data") {
            const bool pcm = format == 1 && (bits == 16 || bits == 24 || bits == 32), flt = format == 3 && (bits == 32 || bits == 64);
            if ((!pcm && !flt) || channels < 1 || channels > 2 || rate < 8000 || rate > 384000) return {};
            const int bytes = bits / 8;
            const qsizetype frames = size / (bytes * channels);
            if (frames < 1 || frames > 1 << 20) return {};
            std::vector<std::vector<double>> out(channels, std::vector<double>(frames));
            for (qsizetype i = 0; i < frames; ++i)
                for (int c = 0; c < channels; ++c) {
                    const quint64 v = u(at + (i * channels + c) * bytes, bytes);
                    double &x = out[c][i];
                    if (pcm) x = qint64(v << (64 - bits)) / 9223372036854775808.0;
                    else if (bits == 32) x = std::bit_cast<float>(quint32(v));
                    else x = std::bit_cast<double>(v);
                    if (!std::isfinite(x)) return {};
                }
            return out;
        }
        at += size + (size & 1);
    }
    return {};
}

Preset fromImpulse(const QByteArray &wav)
{
    double rate = 0;
    const auto ch = readWav(wav, rate);
    if (ch.empty()) return {};
    size_t n = 65536;
    while (n < ch[0].size()) n <<= 1;
    std::vector<double> sum(n / 2 + 1); // running total of the power, both channels
    for (const auto &x : ch) {
        // An EQ is over in a moment; an echo or a room goes on, and no filter can do that.
        const auto peak = std::max_element(x.begin(), x.end(), [](double a, double b) { return std::abs(a) < std::abs(b); }) - x.begin();
        double all = 0, near = 0;
        for (size_t i = 0; i < x.size(); ++i) {
            all += x[i] * x[i];
            if (std::abs(double(i) - double(peak)) < 0.05 * rate) near += x[i] * x[i];
        }
        if (!(all > 0) || near < 0.9 * all) return {};
        std::vector<std::complex<double>> a(n);
        std::copy(x.begin(), x.end(), a.begin());
        fft(a);
        for (size_t k = 0; k < n / 2; ++k) sum[k + 1] += std::norm(a[k]) / double(ch.size());
    }
    for (size_t k = 0; k < n / 2; ++k) sum[k + 1] += sum[k];
    Preset p = fitCurve([&](double f) { // mean power over 1/6 octave
        f = std::min(f, 0.45 * rate);
        const size_t lo = std::max(1.0, std::floor(f / 1.06 * n / rate)), hi = std::min(n / 2 - 1.0, std::ceil(f * 1.06 * n / rate));
        return 10 * std::log10((sum[hi + 1] - sum[lo]) / double(hi + 1 - lo) + 1e-20);
    });
    // The level of an impulse response is arbitrary: as loud as goes without clipping.
    p.preamp = 0;
    p.preamp = -std::min(30.0, std::ceil(peakDb(p) * 10) / 10);
    return p;
}

Curve parseCurve(const QString &text)
{
    static const QRegularExpression sep("[\\s,;]+");
    Curve out;
    for (const QString &line : text.split('\n')) {
        const QStringList v = line.trimmed().split(sep);
        if (v.size() < 2) continue;
        bool okF, okDb;
        const double f = v[0].toDouble(&okF), db = v[1].toDouble(&okDb);
        if (okF && okDb && std::isfinite(f) && std::isfinite(db) && f > (out.isEmpty() ? 0 : out.last().first)) out << qMakePair(f, db);
    }
    return out;
}

Preset fromMeasurement(const QList<Curve> &measured, const Curve &target, const Curve &calibration)
{
    // Ear simulators and the fit on the ear say little up there: hold the correction instead.
    constexpr double kTop = 10000, kMaxBoost = 6;
    if (measured.isEmpty() || target.size() < 2) return {};
    for (const Curve &c : measured) if (c.size() < 2) return {};
    auto missing = [&](double f) {
        double db = interpolate(target, f) + interpolate(calibration, f);
        for (const Curve &c : measured) db -= interpolate(c, f) / double(measured.size());
        return db;
    };
    auto mean = [&](double lo, double hi) { // over log frequency
        double sum = 0;
        for (int i = 0; i < 24; ++i) sum += missing(lo * std::pow(hi / lo, (i + 0.5) / 24));
        return sum / 24;
    };
    const double level = mean(300, 3000); // how loud it was measured doesn't matter
    Preset p = fitCurve([&](double f) {
        f = std::min(f, kTop);
        // 1/3 octave, one octave in the treble, where peaks move with the fit on the ear
        const double half = f < 6000 ? 1 / 6.0 : 1 / 2.0;
        return std::min(kMaxBoost, mean(f * std::exp2(-half), f * std::exp2(half)) - level);
    });
    p.preamp = 0;
    p.preamp = -std::ceil(peakDb(p) * 10) / 10; // nothing clips
    return p;
}

Preset forControls(const Preset &p)
{
    if (!p.tone.isEmpty()) return p;
    Preset out;
    out.preamp = p.preamp;
    bool bass = false, treble = false;
    auto fits = [](const Band &b, const char *f, const char *q) {
        const ToneSpec *sf = spec(f), *sq = spec(q), *sg = spec("bass_gain");
        return b.freq >= sf->min && b.freq <= sf->max && b.q >= sq->min && b.q <= sq->max
            && b.gain >= sg->min && b.gain <= sg->max;
    };
    QList<Band> peaks;
    for (const Band &b : p.bands) {
        if (!bass && b.type == "LSC" && fits(b, "bass_freq", "bass_q")) {
            bass = true;
            setToneValue(out, "bass_gain", b.gain); setToneValue(out, "bass_freq", b.freq); setToneValue(out, "bass_q", b.q);
        } else if (!treble && b.type == "HSC" && fits(b, "treble_freq", "treble_q")) {
            treble = true;
            setToneValue(out, "treble_gain", b.gain); setToneValue(out, "treble_freq", b.freq); setToneValue(out, "treble_q", b.q);
        } else {
            peaks << b;
        }
    }
    Preset rest;
    rest.bands = peaks;
    const Preset g = toGraphic(rest);
    out.bands = peaks;
    for (const auto &s : kTone)
        if (s.key[0] == 'g') {
            const double v = toneValue(g, s.key);
            if (v == 0) continue;
            setToneValue(out, s.key, v);
            // Same filter effective() makes for this slider, at minus its gain: an RBJ
            // peak at -G is the exact inverse of the one at +G.
            out.bands << Band{"PK", QString(s.key + 1).toDouble(), -v, 1.41};
        }
    return out;
}

QString toAutoEq(const Preset &p)
{
    QString s;
    if (!p.tone.isEmpty()) {
        s = "# suzune";
        for (auto it = p.tone.begin(); it != p.tone.end(); ++it) s += " " + it.key() + "=" + QString::number(it.value());
        s += "\n";
    }
    // Shortest exact form (873.3, -4.25, 0.7): an imported AutoEQ file saves and
    // reloads with the very numbers it came with, not rounded ones.
    auto n = [](double v) {
        QString s = QString::number(v, 'f', 6); // never exponent form: the parser reads plain decimals
        while (s.endsWith('0')) s.chop(1);
        if (s.endsWith('.')) s.chop(1);
        return s == "-0" ? QString("0") : s;
    };
    s += QString("Preamp: %1 dB\n").arg(n(p.preamp));
    // EqualizerAPO takes "873.123" for 873 thousand (REW writes that), so never end on 3 decimals.
    auto hz = [&](double v) { const QString s = n(v); return s.size() >= 5 && s[s.size() - 4] == '.' ? s + "0" : s; };
    for (int i = 0; i < p.bands.size(); ++i) {
        const Band &b = p.bands[i];
        s += QString("Filter %1: ON %2 Fc %3 Hz Gain %4 dB Q %5\n")
                 .arg(i + 1).arg(b.type, hz(b.freq), n(b.gain), n(b.q));
    }
    return s;
}

Coefs design(const Band &b, double fs)
{
    const double A = std::pow(10.0, b.gain / 40.0);
    const double w0 = 2 * M_PI * b.freq / fs;
    const double cs = std::cos(w0), alpha = std::sin(w0) / (2 * b.q);
    double b0, b1, b2, a0, a1, a2;
    if (b.type == "LSC") {
        const double s = 2 * std::sqrt(A) * alpha;
        b0 = A * ((A + 1) - (A - 1) * cs + s);
        b1 = 2 * A * ((A - 1) - (A + 1) * cs);
        b2 = A * ((A + 1) - (A - 1) * cs - s);
        a0 = (A + 1) + (A - 1) * cs + s;
        a1 = -2 * ((A - 1) + (A + 1) * cs);
        a2 = (A + 1) + (A - 1) * cs - s;
    } else if (b.type == "HSC") {
        const double s = 2 * std::sqrt(A) * alpha;
        b0 = A * ((A + 1) + (A - 1) * cs + s);
        b1 = -2 * A * ((A - 1) + (A + 1) * cs);
        b2 = A * ((A + 1) + (A - 1) * cs - s);
        a0 = (A + 1) - (A - 1) * cs + s;
        a1 = 2 * ((A - 1) - (A + 1) * cs);
        a2 = (A + 1) - (A - 1) * cs - s;
    } else if (b.type == "LP" || b.type == "HP" || b.type == "BP") { // import only: parseAutoEq fits peaks to them
        const double s = b.type == "LP" ? 1 - cs : 1 + cs;
        b0 = b2 = s / 2;
        b1 = b.type == "LP" ? s : -s;
        if (b.type == "BP") { b0 = alpha; b1 = 0; b2 = -alpha; }
        a0 = 1 + alpha;
        a1 = -2 * cs;
        a2 = 1 - alpha;
    } else {
        b0 = 1 + alpha * A;
        b1 = -2 * cs;
        b2 = 1 - alpha * A;
        a0 = 1 + alpha / A;
        a1 = -2 * cs;
        a2 = 1 - alpha / A;
    }
    return {b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0};
}

double responseDb(const Preset &p, double freq, double fs)
{
    const std::complex<double> z = std::polar(1.0, -2 * M_PI * freq / fs); // z^-1
    double db = p.preamp;
    for (const Band &b : p.bands) {
        const Coefs c = design(b, fs);
        const auto h = (c.b0 + c.b1 * z + c.b2 * z * z) / (1.0 + c.a1 * z + c.a2 * z * z);
        db += 20 * std::log10(std::abs(h));
    }
    return db;
}

QString pwLabel(const QString &type)
{
    if (type == "LSC") return "bq_lowshelf";
    if (type == "HSC") return "bq_highshelf";
    return "bq_peaking";
}

void fft(std::vector<std::complex<double>> &a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { // bit-reversal permutation
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const auto w = std::polar(1.0, -2 * M_PI / double(len));
        for (size_t i = 0; i < n; i += len) {
            std::complex<double> wn(1);
            for (size_t k = 0; k < len / 2; ++k, wn *= w) {
                const auto u = a[i + k], v = a[i + k + len / 2] * wn;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
            }
        }
    }
}
