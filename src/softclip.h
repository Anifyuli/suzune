#pragma once
#include <algorithm>
#include <cmath>

// Soft clipper for the end of the EQ chain. Samples up to -3 dBFS pass bit-exact;
// above that a tanh knee bends peaks so they approach, but never pass, 0 dBFS
// (a boost with the preamp at 0 then rounds off instead of cracking).
inline float softClip(float x)
{
    constexpr float knee = 0.70794578f; // -3 dBFS
    const float a = std::fabs(x);
    if (a <= knee) return x;
    const float y = knee + (1 - knee) * std::tanh((a - knee) / (1 - knee));
    return std::copysign(y, x);
}

// The end of the EQ chain, where left and right meet: crossfeed, balance, limiter,
// soft clip. Changes glide over 20 ms, so nothing clicks; everything off is a bit-exact copy.
class Finish {
    // Crossfeed after Bauer / bs2b's default (700 Hz, 4.5 dB): each ear also gets the other
    // side's lows, as from speakers, and a little less of its own. A centred bass keeps its level.
    float lowIn, lowKeep, highIn, highKeep, level;
    float low[2]{}, high[2]{}, before[2]{};
    float step, attack, release;
    float blend = 0, side = 0, gain = 1; // crossfeed, balance and limiter right now

    void glide(float &now, float to) const { now += std::clamp(to - now, -step, step); }

public:
    explicit Finish(float rate)
    {
        const float lowDb = 4.5f * -5 / 6 - 3, highDb = 4.5f / 6 - 3;
        const float gLow = std::pow(10.f, lowDb / 20), gHigh = 1 - std::pow(10.f, highDb / 20);
        const float fHigh = 700 * std::pow(2.f, (lowDb - 20 * std::log10(gHigh)) / 12);
        lowKeep = std::exp(-6.2831853f * 700 / rate);
        lowIn = gLow * (1 - lowKeep);
        highKeep = std::exp(-6.2831853f * fHigh / rate);
        highIn = 1 - gHigh * (1 - highKeep);
        level = 1 / (1 - gHigh + gLow);
        step = 1 / (0.02f * rate);
        attack = 1 - std::exp(-1 / (0.001f * rate));
        release = 1 - std::exp(-1 / (0.4f * rate)); // slow, so it doesn't pump or distort bass
    }

    // balance -1 (left only) .. 1 (right only): turns the other side down.
    // limit: turns loud moments down for as long as they last, instead of clipping them.
    void process(float &l, float &r, bool crossfeed, float balance, bool clip, bool limit)
    {
        glide(blend, crossfeed);
        glide(side, balance);
        if (blend > 0) {
            const float in[2] = {l, r};
            for (int c = 0; c < 2; ++c) {
                low[c] = lowIn * in[c] + lowKeep * low[c] + 1e-20f; // the tiny term keeps denormals away
                high[c] = highIn * in[c] - highKeep * before[c] + highKeep * high[c] + 1e-20f;
                before[c] = in[c];
            }
            l += ((high[0] + low[1]) * level - l) * blend;
            r += ((high[1] + low[0]) * level - r) * blend;
        }
        if (side > 0) l *= 1 - side;
        else if (side < 0) r *= 1 + side;
        if (limit || gain < 1) {
            constexpr float top = 0.9f;
            const float peak = std::max(std::fabs(l), std::fabs(r));
            const float to = limit && peak > top ? top / peak : 1;
            gain += (to - gain) * (to < gain ? attack : release);
            if (to == 1 && gain > 0.999f) gain = 1; // floats stall just short of it
            l *= gain;
            r *= gain;
        }
        if (clip || limit || gain < 1) { l = softClip(l); r = softClip(r); }
    }
};
