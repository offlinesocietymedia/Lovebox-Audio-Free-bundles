#pragma once
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>

// The six ducking curves. Value 1 = full volume, 0 = silence, over one quarter note (phase 0..1).
// Curve 0 ("Punch") follows the Kickstart-style shape: tiny dip right at the kick, smooth S-shaped
// recovery, flat at full volume until the next beat.
namespace pumpcurves
{
    constexpr int numCurves = 6;
    constexpr int tableSize = 2048;

    struct Pt { float x, y; };

    inline std::vector<Pt> points (int c)
    {
        switch (c)
        {
            default:
            case 0: // PUNCH
                return { {0,0.11f},{0.03f,0.055f},{0.08f,0.0f},{0.12f,0.07f},{0.16f,0.22f},{0.20f,0.37f},{0.227f,0.49f},
                         {0.26f,0.62f},{0.294f,0.73f},{0.33f,0.83f},{0.36f,0.90f},{0.40f,0.96f},{0.45f,0.995f},{0.50f,1.0f},{1.0f,1.0f} };
            case 1: // SOFT
                return { {0,0.10f},{0.04f,0.02f},{0.08f,0.0f},{0.20f,0.12f},{0.35f,0.40f},{0.50f,0.72f},{0.62f,0.92f},{0.75f,0.99f},{0.85f,1.0f},{1.0f,1.0f} };
            case 2: // LATE
                return { {0,0.0f},{0.10f,0.0f},{0.20f,0.06f},{0.30f,0.30f},{0.40f,0.65f},{0.50f,0.88f},{0.60f,0.98f},{0.70f,1.0f},{1.0f,1.0f} };
            case 3: // SNAP
                return { {0,0.0f},{0.04f,0.25f},{0.10f,0.55f},{0.20f,0.82f},{0.30f,0.95f},{0.40f,0.995f},{0.50f,1.0f},{1.0f,1.0f} };
            case 4: // GATE
                return { {0,0.0f},{0.25f,0.0f},{0.30f,0.05f},{0.38f,0.50f},{0.46f,0.90f},{0.52f,0.99f},{0.60f,1.0f},{1.0f,1.0f} };
            case 5: // LONG
                return { {0,0.15f},{0.10f,0.05f},{0.20f,0.08f},{0.40f,0.30f},{0.60f,0.62f},{0.80f,0.90f},{0.95f,0.99f},{1.0f,1.0f} };
        }
    }

    // monotone cubic (PCHIP-style, Fritsch-Carlson) through the points, so there is never any overshoot
    inline std::array<float, tableSize + 1> buildTable (int c)
    {
        const auto p = points (c);
        const int n = (int) p.size();
        std::vector<float> d ((size_t) n - 1), m ((size_t) n);
        for (int i = 0; i < n - 1; ++i) d[(size_t) i] = (p[(size_t) i + 1].y - p[(size_t) i].y) / (p[(size_t) i + 1].x - p[(size_t) i].x);
        m[0] = d[0]; m[(size_t) n - 1] = d[(size_t) n - 2];
        for (int i = 1; i < n - 1; ++i)
            m[(size_t) i] = (d[(size_t) i - 1] * d[(size_t) i] <= 0.0f) ? 0.0f : 0.5f * (d[(size_t) i - 1] + d[(size_t) i]);
        for (int i = 0; i < n - 1; ++i)
        {
            if (std::fabs (d[(size_t) i]) < 1.0e-9f) { m[(size_t) i] = m[(size_t) i + 1] = 0.0f; continue; }
            const float a = m[(size_t) i] / d[(size_t) i], b = m[(size_t) i + 1] / d[(size_t) i], s = a * a + b * b;
            if (s > 9.0f) { const float t = 3.0f / std::sqrt (s); m[(size_t) i] = t * a * d[(size_t) i]; m[(size_t) i + 1] = t * b * d[(size_t) i]; }
        }
        std::array<float, tableSize + 1> t {};
        int seg = 0;
        for (int k = 0; k <= tableSize; ++k)
        {
            const float x = (float) k / (float) tableSize;
            while (seg < n - 2 && x > p[(size_t) seg + 1].x) ++seg;
            const float h = p[(size_t) seg + 1].x - p[(size_t) seg].x, u = (x - p[(size_t) seg].x) / h;
            const float u2 = u * u, u3 = u2 * u;
            const float v = (2*u3 - 3*u2 + 1) * p[(size_t) seg].y + (u3 - 2*u2 + u) * h * m[(size_t) seg]
                          + (-2*u3 + 3*u2) * p[(size_t) seg + 1].y + (u3 - u2) * h * m[(size_t) seg + 1];
            t[(size_t) k] = std::min (1.0f, std::max (0.0f, v));
        }
        return t;
    }

    inline const std::array<std::array<float, tableSize + 1>, numCurves>& tables()
    {
        static const auto all = [] { std::array<std::array<float, tableSize + 1>, numCurves> a {}; for (int c = 0; c < numCurves; ++c) a[(size_t) c] = buildTable (c); return a; }();
        return all;
    }

    inline float value (int curve, float phase) noexcept
    {
        const auto& t = tables()[(size_t) std::min (numCurves - 1, std::max (0, curve))];
        const float x = std::min (1.0f, std::max (0.0f, phase)) * (float) tableSize;
        const int i = std::min (tableSize - 1, (int) x);
        const float f = x - (float) i;
        return t[(size_t) i] + (t[(size_t) i + 1] - t[(size_t) i]) * f;
    }

    inline const char* name (int c) { static const char* n[] = { "Punch", "Soft", "Late", "Snap", "Gate", "Long" }; return n[std::min (5, std::max (0, c))]; }
}
