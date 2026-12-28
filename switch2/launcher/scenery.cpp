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

void scenery::Rooftops(Picture& far, Picture& near, int width, int height)
{
    width += kDrift;
    far.Make(width, height);
    const float w = float(width), h = float(height);
    const float moonX = w * 0.735f, moonY = h * 0.43f, moon = h * 0.335f;
    // A red sky, and the moon behind the town.
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++)
        {
            const float u = float(x) / w, v = float(y) / h;
            const float dx = float(x) - moonX, dy = float(y) - moonY, d = std::sqrt(dx * dx + dy * dy) / moon;
            const float cloud = Smoke(u * 11, v * 6, 41);
            Light l = Light(0.120f, 0.014f, 0.018f) * (0.45f + v * 0.9f) * (0.45f + cloud);
            l = l + Light(0.80f, 0.085f, 0.075f) * (0.42f / (0.6f + d * d * 0.55f)) * (0.35f + cloud * 0.8f);
            if (d < 1.02f)
            {
                const float round = std::sqrt(std::max(0.0f, 1 - d * d));
                const float marks = Smoke(dx / moon * 2.3f + 9, dy / moon * 2.3f + 4, 63);
                const Light face = Light(1.0f, 0.17f, 0.14f) * (0.50f + 0.42f * round) * (0.66f + 0.56f * marks);
                l = Between(l, Between(face, l, Clamp((cloud - 0.52f) * 3.0f) * 0.7f), Clamp((1.0f - d) * moon * 0.7f));
            }
            far.Row(y)[x] = Store(l, x, y);
        }
    ui::Canvas distant(far);
    // Two crossed blades before the moon, their grips down.
    for (int side = -1; side <= 1; side += 2)
    {
        const float s = float(side), reach = moon * 1.20f;
        const float ax = -s * 0.70f, ay = 0.714f;       // from the tip to the pommel
        const float px = -ay, py = ax;                  // across it
        const float tx = moonX + s * 0.70f * reach, ty = moonY - 0.714f * reach - moon * 0.10f;
        auto at = [&](float along, float across) { return ui::Point{ tx + ax * along + px * across, ty + ay * along + py * across }; };
        const float blade = reach * 1.36f, grip = reach * 0.46f, half = h * 0.0145f;
        const Color steel{ 24, 7, 9 };
        distant.Shape({ at(0, half * s), at(half * 5, -half), at(blade, -half), at(blade, half), at(half * 2, half) }, steel);
        distant.Line(at(half * 5, -half * s).x, at(half * 5, -half * s).y, at(blade, -half * s).x, at(blade, -half * s).y, 2.2f, { 255, 150, 130 }, 0.85f);
        distant.Shape({ at(blade, -half * 3.6f), at(blade + half * 1.5f, -half * 3.6f), at(blade + half * 1.5f, half * 3.6f), at(blade, half * 3.6f) }, steel);
        distant.Shape({ at(blade, -half * 1.25f), at(blade + grip, -half * 1.25f), at(blade + grip, half * 1.25f), at(blade, half * 1.25f) }, steel);
        for (int i = 1; i < 7; i++)
        {
            const float g = blade + grip * float(i) / 7;
            distant.Line(at(g, -half).x, at(g, -half).y, at(g + half, half).x, at(g + half, half).y, 2, { 150, 26, 26 }, 0.8f);
        }
    }
    // Three rows of buildings, the last in the near picture, drawn on black with its opacity apart.
    Picture colour, cover;
    colour.Make(width, height, 0xFF000000u);
    cover.Make(width, height, 0xFF000000u);
    ui::Canvas front(colour), mask(cover);
    for (uint32_t layer = 0; layer < 3; layer++)
    {
        const bool last = layer == 2;
        const Color wall = layer == 0 ? Color{ 74, 16, 18 } : layer == 1 ? Color{ 36, 9, 11 } : Color{ 10, 5, 6 };
        const float ground = h * (layer == 0 ? 0.84f : layer == 1 ? 0.92f : 1.0f);
        float x = -20;
        for (uint32_t i = 0; x < w; i++)
        {
            const float wide = (last ? 96.0f : layer ? 62.0f : 38.0f) * (0.6f + Unit(i, 1, 300 + layer) * 0.95f);
            // Low before the moon, so that it and the blades are seen.
            const float rise = Unit(i, 2, 300 + layer) * (std::fabs(x + wide / 2 - moonX) < moon * 1.25f ? 0.25f : 1.0f);
            const float top = ground - h * ((last ? 0.15f : layer ? 0.15f : 0.13f) + rise * rise * (last ? 0.20f : 0.24f));
            auto block = [&](float bx, float by, float bw, float bh) {
                if (last) { front.Rect(bx, by, bw, bh, wall); mask.Rect(bx, by, bw, bh, { 255, 255, 255 }); }
                else distant.Rect(bx, by, bw, bh, wall);
            };
            block(x, top, wide, h - top);
            if (Unit(i, 3, 300) < 0.5f) block(x + wide * 0.2f, top - 12 - 14 * rise, wide * 0.5f, 40);
            if (last && Unit(i, 6, 300) < 0.30f)        // a water tank on its legs
            {
                const float c = x + wide * 0.6f, r = 17;
                block(c - r, top - 62, r * 2, 34);
                front.Shape({ { c - r - 3, top - 61 }, { c, top - 80 }, { c + r + 3, top - 61 } }, wall);
                mask.Shape({ { c - r - 3, top - 61 }, { c, top - 80 }, { c + r + 3, top - 61 } }, { 255, 255, 255 });
                block(c - r + 3, top - 30, 3, 32);
                block(c + r - 6, top - 30, 3, 32);
            }
            else if (Unit(i, 4, 300 + layer) < 0.30f) block(x + wide * 0.45f, top - 56, last ? 4.0f : 2.0f, 64);
            const float step = last ? 12.0f : layer ? 9.0f : 7.0f, pane = last ? 3.4f : 2.2f;
            uint32_t n = 0;
            for (float wy = top + 12; wy < ground - 6; wy += step * 1.25f)
                for (float wx = x + 8; wx < x + wide - 8; wx += step, n++)
                    if (Unit(n, i, 900 + layer) < 0.13f) (last ? front : distant).Rect(wx, wy, pane, pane * 1.5f, { 255, 168, 96 }, last ? 0.7f : layer ? 0.5f : 0.35f);
            x += wide + (Unit(i, 5, 300) < 0.3f ? 9.0f : 1.0f);
        }
        if (!last) distant.Shade(0, int(h * 0.55f), width, int(h * 0.45f), { 120, 22, 22 }, 0, layer ? 0.36f : 0.30f);
    }
    // The left goes dark, for the words on it.
    near.Make(width, height);
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++)
        {
            const uint32_t c = colour.Row(y)[x], a = cover.Row(y)[x] & 255;
            const float u = float(x) / w, v = float(y) / h;
            const float shade = 0.86f * Clamp((0.52f - u) / 0.40f) * Clamp((v - 0.10f) / 0.40f);
            auto part = [&](int shift) { return uint32_t(float((c >> shift & 255) * a / 255) * (1 - shade)) << shift; };
            near.Row(y)[x] = part(0) | part(8) | part(16) | uint32_t(float(a) + (255 - float(a)) * shade) << 24;
        }
}
