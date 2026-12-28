#include "../src/eq.h"
#include "../src/autoeq.h"
#include "../src/softclip.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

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

        // suzune-presets lists files, by codec ID
        const auto own = parseAutoEqIndex("- [ThinkPad X1 (2293) Warm](./ThinkPad/X1%20%282293%29/X1%20%282293%29%20Warm.txt) by 17aa:2293\n");
        assert(own.size() == 1 && own[0].source == "17aa:2293" && own[0].path.endsWith("%20Warm.txt"));
        const auto few = parseAutoEqIndex("- [A 1 Warm](./A/A%201/A%201%20Warm.txt) by 1:1\n- [A 1 Even](./A/A%201/A%201%20Even.txt) by 1:1\n"
                                          "- [B (2)](./B/B%20%282%29/B%20%282%29.txt) by 2:2\n- [C](./C/C/C.txt) by 3:3\n");
        assert((someLaptops(few, {"3:3"}) == QStringList{"A 1", "B (2)"}) && someLaptops(few, {}, 1).size() == 1 && someLaptops({}, {}).isEmpty());
        assert(codecIds("Codec: Realtek ALC257\nVendor Id: 0x10ec0257\nSubsystem Id: 0x17aa5092\nRevision Id: 0x100001\n") == QStringList{"17aa:5092"});
    }

    { // squig.link: phone book with one or several files per model, and filters from a measurement
        const QByteArray book = "\xEF\xBB\xBF" R"x([{"name":"_EQ","phones":[{"name":"Sandbox","file":"x"}]},
            {"name":"64 Audio","phones":[{"name":"Duo","file":"64 Audio Duo"},
             {"name":"Aspire","file":["A 1","A 1 (deep)"],"suffix":["","(insert: deep)"]}]}])x";
        const auto all = parseAutoEqIndex(squigIndex(book, "data/", "Someone (in-ear)"));
        assert(all.size() == 3 && all[0].name == "64 Audio Duo" && all[0].path == "data/64%20Audio%20Duo" && all[0].source == "Someone (in-ear)");
        assert(all[1].name == "64 Audio Aspire" && all[2].name == "64 Audio Aspire (insert: deep)" && all[2].path == "data/A%201%20%28deep%29");
        assert(squigIndex("<html>", "data/", "x").isEmpty());

        const Curve c = parseCurve("* REW\n* Freq(Hz)\tSPL(dB)\n20.5\t100.5\t29\r\n100, 90\n50 1\nnan 3\n");
        assert((c == Curve{{20.5, 100.5}, {100, 90}}) && parseCurve("<!DOCTYPE html>").isEmpty());

        Preset off; // what's wrong with the headphones
        off.bands << Band{"LSC", 105, 5, 0.7} << Band{"PK", 3000, 4, 1};
        Curve left, right, target, cal;
        for (double f = 20; f < 20000; f *= 1.02) {
            const double shape = 3 * std::sin(std::log(f)), rig = f < 1000 ? 1 : 0;
            target << qMakePair(f, shape);
            cal << qMakePair(f, rig);
            left << qMakePair(f, 80 + shape + rig + responseDb(off, f) + 1);
            right << qMakePair(f, 80 + shape + rig + responseDb(off, f) - 1);
        }
        const Preset fix = fromMeasurement({left, right}, target, cal);
        const double level = responseDb(fix, 700) + responseDb(off, 700);
        for (double f = 25; f < 9000; f *= 1.3) assert(near(responseDb(fix, f) + responseDb(off, f), level, 1.0));
        for (double f = 20; f < 20000; f *= 1.1) assert(responseDb(fix, f) < 0.1); // nothing clips
        for (auto &pt : left) if (pt.first < 60) pt.second -= 30;
        const Preset weak = fromMeasurement({left}, target, cal);
        assert(!weak.bands.isEmpty() && weak.preamp > -9); // a hole in the bass isn't filled at any price
        assert(fromMeasurement({}, target).bands.isEmpty() && fromMeasurement({left}, {}).bands.isEmpty());
    }

    // Real AutoEQ output style, plus EqualizerAPO aliases and an unsupported type.
    const Preset p = parseAutoEq(
        "Preamp: -6.2 dB\r\n"
        "Filter 1: ON LSC Fc 105 Hz Gain 5.5 dB Q 0.70\n"
        "Filter 2: ON PK Fc 2000 Hz Gain -3.0 dB Q 1.41\n"
        "Filter 3: OFF PK Fc 3000 Hz Gain 9 dB Q 1\n"
        "Filter 4: ON AP Fc 900 Hz Q 0.7\n"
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
        assert(baked(c).bands.size() == 4); // exported as the four filters it came with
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

    { // EqualizerAPO's own rules
        auto one = [](const char *t) { const auto b = parseAutoEq(t).bands; assert(b.size() == 1); return b[0]; };
        assert(near(parseAutoEq("Preamp: -6 dB\nPreamp: -1,5 dB").preamp, -7.5, 1e-9)); // they add up
        assert(near(one("Filter 1: ON PK Fc 1,234 Hz Gain -3,5 dB Q 2,5").freq, 1234, 1e-9));
        assert(near(one("Filter 1: ON PK Fc 1,234 Hz Gain -3,5 dB Q 2,5").gain, -3.5, 1e-9));
        assert(near(one("Filter: ON PEQ Fc 100 Hz Gain 1.0 dB BW Oct 1").q, 1.414, 0.001));
        assert(near(one("Filter: ON Modal Fc 100 Hz Gain 3 dB Q 5.41 T60 target 100 ms").q, 5.41, 1e-9));
        assert(near(one("Filter: ON PK Fc 60 Hz Gain -9 dB Q 25").q, 25, 1e-9)); // REW room modes
        assert(near(one("Filter: ON LSC 12 dB Fc 300 Hz Gain 5 dB").q, 0.707, 0.001) && near(one("Filter: ON LSC 12 dB Fc 300 Hz Gain 5 dB").freq, 300));
        assert(near(one("Filter: ON LS 12dB Fc 300 Hz Gain 8 dB").freq, 300 * std::pow(10, 0.1), 0.01)); // corner frequency
        assert(near(one("Filter: ON HSQ Fc 9000 Hz Gain 2 dB Q 0.7").freq, 9000)); // squig.link
        assert(responseDb(parseAutoEq("Filter: ON NO Fc 50 Hz Q 5"), 50) < -25);
        // Left section only, not both on top of each other.
        const Preset lr = parseAutoEq("Channel: L\nFilter: ON PK Fc 100 Hz Gain 3 dB Q 1\nChannel: R\nPreamp: -9 dB\n"
                                      "Filter: ON PK Fc 100 Hz Gain 5 dB Q 1\nChannel: all\nFilter: ON PK Fc 900 Hz Gain 1 dB Q 1");
        assert(lr.bands.size() == 2 && near(lr.bands[0].gain, 3) && lr.preamp == 0);
        // Exports never look like REW thousands to EqualizerAPO, and read back the same.
        const QString out = toAutoEq({0, {{"PK", 873.123, 1, 1}}});
        assert(out.contains("873.1230 Hz") && near(one(out.toUtf8().constData()).freq, 873.123, 1e-9));
        // High-pass and GraphicEQ become shelves and peaks.
        const Preset hp = parseAutoEq("Filter: ON HP Fc 100 Hz");
        assert(near(responseDb(hp, 100), -3, 0.5) && near(responseDb(hp, 50), -12.3, 0.7) && near(responseDb(hp, 1000), 0, 0.3));
        const Preset ge = parseAutoEq("GraphicEQ: 20 -1; 100 -1; 200 -8; 1000 -6; 3000 -1; 8000 -9; 20000 -6");
        for (auto [f, db] : QList<QPair<double, double>>{{50, -1}, {200, -8}, {1000, -6}, {3000, -1}, {8000, -9}, {15000, -7}})
            assert(near(responseDb(ge, f), db, 1.0));
    }
    { // Impulse responses: the curve of known filters comes back, a room is refused
        const Preset src{0, {{"LSC", 105, 5, 0.7}, {"PK", 900, -9, 3}, {"PK", 7000, 6, 1.2}}};
        auto wav = [](const std::vector<double> &x, int bits) { // stereo; 16 = PCM, 32 = float
            QByteArray d;
            auto u = [&](quint32 v, int n) { while (n--) { d += char(v); v >>= 8; } };
            const int size = int(x.size()) * bits / 4;
            d += "RIFF"; u(36 + size, 4); d += "WAVEfmt "; u(16, 4); u(bits == 16 ? 1 : 3, 2); u(2, 2); u(48000, 4);
            u(48000 * bits / 4, 4); u(bits / 4, 2); u(bits, 2); d += "data"; u(size, 4);
            for (double v : x)
                for (int c = 0; c < 2; ++c) {
                    const float f = float(v);
                    quint32 raw;
                    std::memcpy(&raw, &f, 4);
                    bits == 16 ? u(quint32(qRound(v * 32767)), 2) : u(raw, 4);
                }
            return d;
        };
        std::vector<double> ir(8192);
        ir[0] = 0.4;
        for (const Band &b : src.bands) {
            const Coefs c = design(b, 48000);
            double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
            for (double &v : ir) {
                const double y = c.b0 * v + c.b1 * x1 + c.b2 * x2 - c.a1 * y1 - c.a2 * y2;
                x2 = x1; x1 = v; y2 = y1; y1 = v = y;
            }
        }
        for (int bits : {16, 32}) {
            const Preset p = fromImpulse(wav(ir, bits));
            const double level = responseDb(p, 300) - responseDb(src, 300);
            double top = -99;
            for (int i = 0; i < 100; ++i) {
                const double f = 25 * std::pow(640.0, i / 99.0);
                assert(near(responseDb(p, f) - level, responseDb(src, f), 1.0));
                top = std::max(top, responseDb(p, f));
            }
            assert(top <= 0.05 && top > -0.5); // as loud as goes without clipping
        }
        std::vector<double> room(48000);
        for (size_t i = 0; i < room.size(); ++i) room[i] = std::exp(-double(i) / 12000) * std::sin(double(i * i % 7919));
        assert(fromImpulse(wav(room, 32)).bands.isEmpty());
        assert(fromImpulse("RIFF....WAVEfmt ").bands.isEmpty() && fromImpulse(wav(ir, 32).left(60)).bands.isEmpty());
    }

    { // A/B level: a plain gain counts in full, a cut in one place only a little
        Preset p;
        assert(near(loudnessChange(effective(p)), 0));
        p.preamp = -6;
        assert(near(loudnessChange(effective(p)), -6));
        assert(near(loudnessChange(effective(p), QList<double>(kMusicBands, 0.5)), -6));
        p.bands << Band{"PK", 1000, 6, 1};
        assert(loudnessChange(effective(p)) > -6 && loudnessChange(effective(p)) < -3);
        QList<double> voice(kMusicBands, 0.0);
        voice[musicBandOf(1000)] = 1; // all of it where the boost is
        assert(near(loudnessChange(effective(p), voice), 0, 0.1));
        assert(musicBandOf(musicBandHz(0)) == 0 && musicBandOf(musicBandHz(63)) == 63 && musicBandOf(20000) == -1);
    }

    { // loudness: more at lower volume, none at full, the mids keep their level
        Preset full = effective({}), low = full, quiet = full;
        addLoudness(full, loudnessLift(2, 0));
        addLoudness(low, loudnessLift(2, -24));
        addLoudness(quiet, loudnessLift(2, -60));
        assert(loudnessLift(0, -40).bass == 0 && loudnessLift(1, -24).bass < loudnessLift(2, -24).bass
               && loudnessLift(2, -24).bass < loudnessLift(3, -24).bass && loudnessLift(3, -99).bass <= 10);
        const auto lift = [](const Preset &p, double f) { return responseDb(p, f) - responseDb(p, 1000); };
        assert(full.bands.size() == quiet.bands.size() && near(lift(full, 40), 0) && near(responseDb(full, 1000), 0));
        assert(lift(low, 30) > 4 && lift(quiet, 30) > lift(low, 30) && lift(low, 16000) > 1 && lift(low, 16000) < 3);
        assert(!full.limit && quiet.limit && near(responseDb(low, 1000), 0, 0.5));
    }

    { // crossfeed, balance, soft clip
        Finish f(48000);
        float l = 0.3f, r = -0.9f;
        f.process(l, r, false, 0, false, false);
        assert(l == 0.3f && r == -0.9f); // all off: untouched
        const auto settled = [&](float balance) { // changes glide
            for (int i = 0; i < 4000; ++i) { l = r = 0.4f; f.process(l, r, false, balance, false, false); }
        };
        settled(0.25f);
        assert(near(l, 0.3, 1e-6) && r == 0.4f);
        settled(-1);
        assert(l == 0.4f && near(r, 0, 1e-6));
        settled(0);
        assert(l == 0.4f && r == 0.4f);
        { // limiter: +5 dB of bass comes out below 0 dBFS and clean; then it lets go
            Finish f(48000);
            double sin1 = 0, cos1 = 0, all = 0;
            for (int i = 0; i < 96000; ++i) {
                const double w = 6.283185307 * 50 * i / 48000;
                float l = float(1.78 * std::sin(w)), r = l;
                f.process(l, r, false, 0, false, true);
                assert(std::fabs(l) <= 1);
                if (i >= 48000) { sin1 += l * std::sin(w); cos1 += l * std::cos(w); all += double(l) * l; }
            }
            const double tone = (sin1 * sin1 + cos1 * cos1) / 24000;
            std::printf("limiter distortion %.2f%%\n", 100 * std::sqrt(std::max(0.0, all - tone) / tone));
            assert(all - tone < 0.03 * 0.03 * tone);
            for (int i = 0; i < 240000; ++i) { l = r = 0.4f; f.process(l, r, false, 0, false, false); }
            assert(l == 0.4f);
        }
        // Level at each ear for a tone in the left channel only, or in both.
        const auto level = [](double hz, bool both) {
            Finish f(48000);
            std::pair<double, double> peak;
            for (int i = 0; i < 48000; ++i) {
                float l = float(std::sin(6.283185307 * hz * i / 48000)), r = both ? l : 0;
                f.process(l, r, true, 0, false, false);
                if (i > 24000) peak = {std::max<double>(peak.first, std::fabs(l)), std::max<double>(peak.second, std::fabs(r))};
            }
            return peak;
        };
        assert(near(20 * std::log10(level(50, false).second / level(50, false).first), -4.5, 0.2)); // lows cross over
        assert(20 * std::log10(level(8000, false).second / level(8000, false).first) < -20);      // highs hardly
        assert(near(level(50, true).first, 1, 0.01) && level(3000, true).first < 1);              // centre: no louder
    }

    std::puts("eq_test: ok");
}
