#include "eq.h"
#include <functional>
#include <QRegularExpression>
#include <QStringList>
#include <algorithm>
#include <cmath>
#include <complex>

static QString normType(const QString &t)
{
    const QString u = t.toUpper();
    if (u == "PK" || u == "PEQ") return "PK";
    if (u == "LSC" || u == "LS") return "LSC";
    if (u == "HSC" || u == "HS") return "HSC";
    return {};
}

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
        double peak = 0;
        for (int i = 0; i < 256; ++i) peak = std::max(peak, responseDb(e, 20 * std::pow(1000.0, i / 255.0)));
        e.preamp = -peak;
    } else {
        e.preamp = p.preamp;
    }
    return e;
}

Preset baked(const Preset &p)
{
    Preset e = effective(p);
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

Preset fromPoints(const QList<QPair<double, double>> &pts)
{
    auto target = [&](double f) {
        if (pts.isEmpty()) return 0.0;
        if (f <= pts.first().first) return pts.first().second;
        for (int i = 1; i < pts.size(); ++i)
            if (f <= pts[i].first) {
                const double t = std::log(f / pts[i - 1].first) / std::log(pts[i].first / pts[i - 1].first);
                return pts[i - 1].second + t * (pts[i].second - pts[i - 1].second);
            }
        return pts.last().second;
    };
    Preset g = fitGraphic(target);
    double peak = 0;
    for (int i = 0; i < 256; ++i) peak = std::max(peak, responseDb(effective(g), 20 * std::pow(1000.0, i / 255.0)));
    g.preamp = -std::ceil(peak * 10) / 10; // nothing clips
    return g;
}

Preset parseAutoEq(const QString &text)
{
    static const QRegularExpression pre(R"(^\s*Preamp:\s*([-+]?[\d.]+)\s*dB)",
                                        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression flt(
        R"(^\s*Filter\s*\d*:\s*ON\s+(\w+)\s+Fc\s+([\d.]+)\s*Hz(?:\s+Gain\s+([-+]?[\d.]+)\s*dB)?(?:\s+Q\s+([\d.]+))?)",
        QRegularExpression::CaseInsensitiveOption);

    Preset p;
    for (const QString &line : text.split('\n')) {
        if (line.startsWith("# suzune ")) {
            for (const QString &kv : line.mid(9).split(' ', Qt::SkipEmptyParts)) {
                bool ok;
                const double v = kv.section('=', 1).toDouble(&ok);
                if (ok) setToneValue(p, kv.section('=', 0, 0), v);
            }
        } else if (auto m = pre.match(line); m.hasMatch()) {
            p.preamp = std::clamp(m.captured(1).toDouble(), -30.0, 30.0);
        } else if (auto m = flt.match(line); m.hasMatch()) {
            const QString type = normType(m.captured(1));
            if (type.isEmpty()) continue; // unsupported filter type, skip
            Band b;
            b.type = type;
            b.freq = std::clamp(m.captured(2).toDouble(), 20.0, 20000.0);
            b.gain = std::clamp(m.captured(3).toDouble(), -30.0, 30.0);
            b.q = m.captured(4).isEmpty() ? 0.707 : std::clamp(m.captured(4).toDouble(), 0.1, 10.0);
            p.bands << b;
        }
    }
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
    for (int i = 0; i < p.bands.size(); ++i) {
        const Band &b = p.bands[i];
        s += QString("Filter %1: ON %2 Fc %3 Hz Gain %4 dB Q %5\n")
                 .arg(i + 1).arg(b.type, n(b.freq), n(b.gain), n(b.q));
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
