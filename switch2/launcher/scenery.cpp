#include "scenery.h"

#include <algorithm>
#include <cmath>

namespace
{
    using ui::Clamp;
    using ui::Color;
    using ui::Mix;
    using ui::Picture;

    uint32_t Hash(uint32_t x, uint32_t y, uint32_t seed)
    {
        uint32_t h = x * 374761393u + y * 668265263u + seed * 2246822519u;
        h = (h ^ h >> 13) * 1274126177u;
        return h ^ h >> 16;
    }
    float Unit(uint32_t x, uint32_t y, uint32_t seed) { return float(Hash(x, y, seed) & 0xFFFF) / 65535.0f; }

    // Smooth noise, 0 to 1.
    float Noise(float x, float y, uint32_t seed)
    {
        const float fx = std::floor(x), fy = std::floor(y);
        const uint32_t ix = uint32_t(int(fx)), iy = uint32_t(int(fy));
        float u = x - fx, v = y - fy;
        u = u * u * (3 - 2 * u);
        v = v * v * (3 - 2 * v);
        return Mix(Mix(Unit(ix, iy, seed), Unit(ix + 1, iy, seed), u), Mix(Unit(ix, iy + 1, seed), Unit(ix + 1, iy + 1, seed), u), v);
    }
    float Smoke(float x, float y, uint32_t seed)
    {
        return Noise(x, y, seed) * 0.53f + Noise(x * 2.1f, y * 2.1f, seed + 1) * 0.27f + Noise(x * 4.3f, y * 4.3f, seed + 2) * 0.13f +
               Noise(x * 8.7f, y * 8.7f, seed + 3) * 0.07f;
    }

    struct Light
    {
        float r = 0, g = 0, b = 0;
        Light() = default;
        Light(float r, float g, float b) : r(r), g(g), b(b) {}
        Light operator+(const Light& o) const { return { r + o.r, g + o.g, b + o.b }; }
        Light operator*(float k) const { return { r * k, g * k, b * k }; }
    };
    Light Between(const Light& a, const Light& b, float t) { return a * (1 - t) + b * t; }

    // A little noise under the last bit, so that a long slope of colour shows
    // no steps.
    uint32_t Store(const Light& l, int x, int y, float opacity = 1)
    {
        const float d = Unit(uint32_t(x), uint32_t(y), 77) - 0.5f;
        auto byte = [&](float v) { return uint32_t(Clamp(v * opacity * 255 + d + 0.5f, 0, 255)); };
        return byte(l.r) | byte(l.g) << 8 | byte(l.b) << 16 | uint32_t(Clamp(opacity) * 255 + 0.5f) << 24;
    }
}

void scenery::Backdrop(Picture& out, int width, int height)
{
    out.Make(width, height);
    for (int y = 0; y < height; y++)
    {
        const float v = float(y) / float(height);
        for (int x = 0; x < width; x++)
        {
            const float u = float(x) / float(width);
            Light l = Between({ 0.050f, 0.053f, 0.060f }, { 0.018f, 0.018f, 0.021f }, v);
            const float warm = std::exp(-((u - 0.86f) * (u - 0.86f) * 3.2f + (v - 1.08f) * (v - 1.08f) * 5.5f));
            const float cold = std::exp(-((u - 0.05f) * (u - 0.05f) * 5.0f + (v + 0.05f) * (v + 0.05f) * 7.0f));
            const float smoke = Smoke(u * 5.2f, v * 3.4f, 5);
            l = l + Light(0.30f, 0.030f, 0.030f) * (warm * (0.35f + smoke * 0.85f)) + Light(0.045f, 0.060f, 0.075f) * (cold * (0.5f + smoke));
            // Slanted hairlines, only in the corners away from the words.
            const int slant = (x + y) % 14;
            if (slant < 1) l = l * (1 + 0.55f * Clamp(warm * 1.5f + cold * 0.8f));
            const float edge = std::max(std::fabs(u - 0.5f), std::fabs(v - 0.5f)) * 2;
            out.Row(y)[x] = Store(l * (1 - 0.35f * edge * edge * edge), x, y);
        }
    }
}

