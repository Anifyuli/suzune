#pragma once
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
