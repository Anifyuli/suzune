#include "../src/eq.h"
#include "../src/autoeq.h"
#include <cassert>
#include <cmath>
#include <cstdio>

static bool near(double a, double b, double eps = 0.05) { return std::fabs(a - b) < eps; }

int main()
{
    { // AutoEQ INDEX.md: names and paths with brackets and spaces; search order
        const QString md = "# Index\n\n"
            "- [1MORE Aero (ANC Off)](./HypetheSonics/GRAS%20RA0045%20in-ear/1MORE%20Aero%20(ANC%20Off)) by HypetheSonics on GRAS RA0045\n"
            "- [QKZ AK6](./crinacle/711%20in-ear/QKZ%20AK6) by crinacle on 711\n"
            "- [Moondrop x QKZ](./oratory1990/in-ear/Moondrop%20x%20QKZ) by oratory1990\n"
            "not a list line\n";
        const auto all = parseAutoEqIndex(md);
        assert(all.size() == 3);
        assert(all[0].name == "1MORE Aero (ANC Off)");
        assert(all[0].path == "HypetheSonics/GRAS%20RA0045%20in-ear/1MORE%20Aero%20(ANC%20Off)");
        assert(all[0].source == "HypetheSonics on GRAS RA0045");
        assert(all[1].path.section('/', -1) == "QKZ%20AK6");
        const auto hits = searchAutoEq(all, "qkz");
        assert(hits.size() == 2 && hits[0] == 1 && hits[1] == 2); // "QKZ…" before "…QKZ"
        assert(searchAutoEq(all, "aero anc").size() == 1);
        assert(searchAutoEq(all, "  ").isEmpty());
    }

    // Real AutoEQ output style, plus EqualizerAPO aliases and an unsupported type.
    const Preset p = parseAutoEq(
        "Preamp: -6.2 dB\r\n"
        "Filter 1: ON LSC Fc 105 Hz Gain 5.5 dB Q 0.70\n"
        "Filter 2: ON PK Fc 2000 Hz Gain -3.0 dB Q 1.41\n"
        "Filter 3: OFF PK Fc 3000 Hz Gain 9 dB Q 1\n"
        "Filter 4: ON LP Fc 18000 Hz\n"
        "Filter: ON HS Fc 10000 Hz Gain 2 dB Q 0.7\n");
    assert(near(p.preamp, -6.2));
    assert(p.bands.size() == 3);
    assert(p.bands[0].type == "LSC" && near(p.bands[0].freq, 105) && near(p.bands[0].q, 0.7));
    assert(p.bands[2].type == "HSC");

    // Round trip.
    const Preset r = parseAutoEq(toAutoEq(p));
    assert(r.bands.size() == p.bands.size() && near(r.bands[1].gain, -3.0));

    // Peaking: exact gain at its centre frequency.
    assert(near(responseDb({0, {{"PK", 1000, 6, 1}}}, 1000), 6));
    // Shelves: full gain far inside the shelf, ~0 far outside.
    assert(near(responseDb({0, {{"LSC", 100, 6, 0.7}}}, 20), 6, 0.2));
    assert(near(responseDb({0, {{"LSC", 100, 6, 0.7}}}, 10000), 0, 0.1));
    assert(near(responseDb({0, {{"HSC", 5000, -4, 0.7}}}, 20000), -4, 0.3));
    // Flat + preamp.
    assert(near(responseDb({-3, {}}, 440), -3));

    // Garbage input never yields bands, and values are clamped.
    assert(parseAutoEq("hello\nFilter 1: ON PK Fc abc").bands.isEmpty());
    assert(near(parseAutoEq("Filter 1: ON PK Fc 99999 Hz Gain 80 dB Q 0").bands[0].freq, 20000));

    // Tone layer: survives a round trip, is clamped, ignores unknown keys.
    Preset t;
    assert(setToneValue(t, "bass_gain", 6) && setToneValue(t, "tilt", 9) && !setToneValue(t, "nope", 1));
    assert(near(toneValue(t, "tilt"), 2) && near(toneValue(t, "bass_freq"), 105));
    const Preset t2 = parseAutoEq(toAutoEq(t));
    assert(near(toneValue(t2, "bass_gain"), 6) && t2.tone.size() == 2);
    // Bass boost = low shelf: +6 dB deep bass, ~0 at 5 kHz (tilt off).
    setToneValue(t, "tilt", 0);
    assert(near(responseDb(effective(t), 20), 6, 0.3) && near(responseDb(effective(t), 5000), 0, 0.2));
    // Tilt 1 dB/oct: ~10 dB between 20 Hz and 20 kHz.
    Preset tl;
    setToneValue(tl, "tilt", 1);
    const double span = responseDb(effective(tl), 20000) - responseDb(effective(tl), 20);
    assert(span > 8.5 && span < 10.5);
    // toGraphic: a bass shelf moves the low sliders, keeps the curve close, leaves no bands.
    const Preset shelf = parseAutoEq("Preamp: -6 dB\nFilter: ON LSC Fc 105 Hz Gain 6 dB Q 0.7");
    const Preset gs = toGraphic(shelf);
    assert(gs.bands.isEmpty() && near(gs.preamp, -6) && toneValue(gs, "g31") > 4 && near(toneValue(gs, "g4000"), 0, 0.5));
    for (double f : {31.0, 125.0, 1000.0, 8000.0})
        assert(near(responseDb(effective(gs), f), responseDb(effective(shelf), f), 0.6));
    // fromPoints: the curve passes near each point (preamp aside) and the preamp prevents clipping.
    const Preset fp = fromPoints({{60, 5.3}, {150, 4}, {400, 1.5}, {1000, 3}, {2400, 4.1}, {15000, 0}});
    for (auto [f, db] : QList<QPair<double, double>>{{60, 5.3}, {400, 1.5}, {1000, 3}, {2400, 4.1}})
        assert(near(responseDb(effective(fp), f) - fp.preamp, db, 0.8));
    assert(fp.preamp <= -5);
    // Graphic EQ: +6 dB at 1 kHz peaks there and leaves 31 Hz alone.
    Preset g;
    assert(setToneValue(g, "g1000", 6));
    assert(near(responseDb(effective(g), 1000), 6, 0.2) && near(responseDb(effective(g), 31), 0, 0.3));
    // Auto preamp cancels the peak; baked() drops the 0 dB tone filters.
    setToneValue(t, "auto_preamp", 1);
    assert(near(effective(t).preamp, -6, 0.2));
    assert(baked(t).bands.size() == 1 && baked(t).tone.isEmpty());

    // FFT: a sine on bin 37 peaks exactly there.
    std::vector<std::complex<double>> x(1024);
    for (size_t i = 0; i < x.size(); ++i) x[i] = std::sin(2 * M_PI * 37 * i / 1024.0);
    fft(x);
    size_t peak = 1;
    for (size_t k = 1; k < 512; ++k) if (std::abs(x[k]) > std::abs(x[peak])) peak = k;
    assert(peak == 37 && near(std::abs(x[37]), 512, 1e-6));

    // An AutoEQ import spread over knobs + sliders sounds exactly like the file,
    // including a narrow notch the octave sliders can't draw.
    {
        const Preset src = parseAutoEq("Preamp: -4.25 dB\n"
                                       "Filter 1: ON LSC Fc 105.0 Hz Gain -3.2 dB Q 0.70\n"
                                       "Filter 2: ON PK Fc 873.3 Hz Gain 4.4 dB Q 0.96\n"
                                       "Filter 3: ON PK Fc 5143.3 Hz Gain -5.8 dB Q 5.97\n"
                                       "Filter 4: ON HSC Fc 10000.0 Hz Gain 2.5 dB Q 0.70\n");
        const Preset c = forControls(src);
        assert(near(toneValue(c, "bass_gain"), -3.2, 1e-9) && near(toneValue(c, "treble_gain"), 2.5, 1e-9));
        assert(toneValue(c, "g1000") > 1); // the sliders show the 873 Hz bump
        assert(c.preamp == src.preamp);
        for (int i = 0; i < 300; ++i) {
            const double f = 20 * std::pow(1000.0, i / 299.0);
            assert(near(responseDb(effective(c), f), responseDb(effective(src), f), 1e-6));
        }
        assert(forControls(c).tone == c.tone); // already spread: left alone

        // Saved and reloaded, the import keeps AutoEQ's exact numbers (no rounding).
        const Preset back = parseAutoEq(toAutoEq(c));
        assert(back.preamp == -4.25);
        assert(back.bands.size() == c.bands.size());
        for (int i = 0; i < c.bands.size(); ++i)
            assert(back.bands[i].type == c.bands[i].type && near(back.bands[i].freq, c.bands[i].freq, 1e-6)
                   && near(back.bands[i].gain, c.bands[i].gain, 1e-6) && near(back.bands[i].q, c.bands[i].q, 1e-6));
        assert(back.bands[1].freq == 5143.3 && back.bands[1].q == 5.97);
        assert(back.tone == c.tone);
    }

    std::puts("eq_test: ok");
}
