#pragma once
#include <cmath>
#include <algorithm>

// Small allocation-free helpers shared by the Lovebox plugins.
namespace lovebox
{
    inline float smoothstep (float a, float b, float x) noexcept
    {
        const float t = std::min (1.0f, std::max (0.0f, (x - a) / (b - a)));
        return t * t * (3.0f - 2.0f * t);
    }

    inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }

    // RBJ biquad (transposed direct form II, double precision, two channels of state).
    struct Biquad
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        double z1[2] = { 0.0, 0.0 }, z2[2] = { 0.0, 0.0 };

        void reset() noexcept { z1[0] = z1[1] = z2[0] = z2[1] = 0.0; }

        inline float process (int ch, float x) noexcept
        {
            const double in = (double) x;
            const double out = b0 * in + z1[ch];
            z1[ch] = b1 * in - a1 * out + z2[ch];
            z2[ch] = b2 * in - a2 * out;
            return (float) out;
        }

        void setCoeffs (double nb0, double nb1, double nb2, double a0, double na1, double na2) noexcept
        {
            const double inv = 1.0 / a0;
            b0 = nb0 * inv; b1 = nb1 * inv; b2 = nb2 * inv; a1 = na1 * inv; a2 = na2 * inv;
        }

        static constexpr double kPi = 3.14159265358979323846;

        void setLowpass (double sr, double f, double q) noexcept
        {
            f = std::min (f, sr * 0.45);
            const double w = 2.0 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
            setCoeffs ((1.0 - c) * 0.5, 1.0 - c, (1.0 - c) * 0.5, 1.0 + al, -2.0 * c, 1.0 - al);
        }

        void setHighpass (double sr, double f, double q) noexcept
        {
            f = std::min (f, sr * 0.45);
            const double w = 2.0 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
            setCoeffs ((1.0 + c) * 0.5, -(1.0 + c), (1.0 + c) * 0.5, 1.0 + al, -2.0 * c, 1.0 - al);
        }

        // band-pass with 0 dB gain at the centre frequency
        void setBandpass (double sr, double f, double q) noexcept
        {
            f = std::min (f, sr * 0.45);
            const double w = 2.0 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
            setCoeffs (al, 0.0, -al, 1.0 + al, -2.0 * c, 1.0 - al);
        }

        void setPeaking (double sr, double f, double q, double gainDb) noexcept
        {
            f = std::min (f, sr * 0.45);
            const double A = std::pow (10.0, gainDb / 40.0);
            const double w = 2.0 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
            setCoeffs (1.0 + al * A, -2.0 * c, 1.0 - al * A, 1.0 + al / A, -2.0 * c, 1.0 - al / A);
        }
    };
}
