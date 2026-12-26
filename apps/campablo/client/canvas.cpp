#include "canvas.h"
#include <algorithm>
#include <cmath>

namespace Camp
{
    Colour mix(Colour a, Colour b, float t)
    {
        uint32_t k = uint32_t(std::clamp(t, 0.0f, 1.0f) * 256);
        uint32_t rb = ((a & 0xFF00FF) * (256 - k) + (b & 0xFF00FF) * k) >> 8;
        uint32_t g = ((a & 0x00FF00) * (256 - k) + (b & 0x00FF00) * k) >> 8;
        return (a & 0xFF000000) | (rb & 0xFF00FF) | (g & 0x00FF00);
    }

    Colour scale(Colour c, float f)
    {
        auto channel = [&](int32_t shift) { return uint32_t(std::clamp(float((c >> shift) & 0xFF) * f, 0.0f, 255.0f)) << shift; };
        return (c & 0xFF000000) | channel(0) | channel(8) | channel(16);
    }

    void Bitmap::put(int32_t x, int32_t y, Colour c)
    {
        if (x < 0 || y < 0 || x >= w || y >= h)
            return;
        Colour& to = px[size_t(x + y * w)];
        uint32_t alpha = c >> 24;
        if (alpha == 255 || (to >> 24) == 0)
            to = alpha ? c : to;
        else if (alpha)
            to = mix(to, c, float(alpha) / 255.0f);
    }

    void Bitmap::rect(int32_t x, int32_t y, int32_t width, int32_t height, Colour c)
    {
        for (int32_t j = std::max(0, y); j < std::min(h, y + height); j++)
            for (int32_t i = std::max(0, x); i < std::min(w, x + width); i++)
                put(i, j, c);
    }

    void Bitmap::frame(int32_t x, int32_t y, int32_t width, int32_t height, Colour c)
    {
        rect(x, y, width, 1, c);
        rect(x, y + height - 1, width, 1, c);
        rect(x, y + 1, 1, height - 2, c);
        rect(x + width - 1, y + 1, 1, height - 2, c);
    }

    void Bitmap::line(float x0, float y0, float x1, float y1, float thickness, Colour c)
    {
        float r = thickness / 2;
        float dx = x1 - x0, dy = y1 - y0;
        float lengthSquared = std::max(0.0001f, dx * dx + dy * dy);
        for (int32_t y = int32_t(std::floor(std::min(y0, y1) - r)); y <= int32_t(std::ceil(std::max(y0, y1) + r)); y++)
        {
            for (int32_t x = int32_t(std::floor(std::min(x0, x1) - r)); x <= int32_t(std::ceil(std::max(x0, x1) + r)); x++)
            {
                float fx = float(x) + 0.5f - x0, fy = float(y) + 0.5f - y0;
                float t = std::clamp((fx * dx + fy * dy) / lengthSquared, 0.0f, 1.0f);
                float ex = fx - dx * t, ey = fy - dy * t;
                if (ex * ex + ey * ey <= r * r + 0.05f)
                    put(x, y, c);
            }
        }
    }

    template <typename F> static void eachInEllipse(float cx, float cy, float rx, float ry, F&& f)
    {
        for (int32_t y = int32_t(std::floor(cy - ry)); y <= int32_t(std::ceil(cy + ry)); y++)
        {
            for (int32_t x = int32_t(std::floor(cx - rx)); x <= int32_t(std::ceil(cx + rx)); x++)
            {
                float dx = (float(x) + 0.5f - cx) / rx, dy = (float(y) + 0.5f - cy) / ry;
                float d = dx * dx + dy * dy;
                if (d <= 1)
                    f(x, y, dx, dy, d);
            }
        }
    }

    void Bitmap::ellipse(float cx, float cy, float rx, float ry, Colour c)
    {
        eachInEllipse(cx, cy, rx, ry, [&](int32_t x, int32_t y, float, float, float) { put(x, y, c); });
    }

    void Bitmap::ring(float cx, float cy, float rx, float ry, Colour c)
    {
        float inner = std::max(0.0f, 1 - 2.2f / std::min(rx, ry));
        eachInEllipse(cx, cy, rx, ry, [&](int32_t x, int32_t y, float, float, float d) {
            if (d > inner)
                put(x, y, c);
        });
    }

    void Bitmap::ball(float cx, float cy, float rx, float ry, Colour c)
    {
        const Colour light = mix(scale(c, 1.2f), rgb(0xFFF0C0), 0.12f), dark = mix(scale(c, 0.68f), rgb(0x2A1850), 0.18f);
        eachInEllipse(cx, cy, rx, ry, [&](int32_t x, int32_t y, float dx, float dy, float) {
            float side = dx * 0.6f + dy * 0.8f;
            put(x, y, withAlpha(side < -0.42f ? light : side > 0.38f ? dark : c, c >> 24));
        });
    }

    void Bitmap::poly(const std::vector<std::pair<float, float>>& p, Colour c)
    {
        float top = 1e9f, bottom = -1e9f;
        for (const auto& q : p)
        {
            top = std::min(top, q.second);
            bottom = std::max(bottom, q.second);
        }
        for (int32_t y = int32_t(std::floor(top)); y <= int32_t(std::ceil(bottom)); y++)
        {
            float fy = float(y) + 0.5f;
            std::vector<float> cuts;
            for (size_t i = 0; i < p.size(); i++)
            {
                auto a = p[i], b = p[(i + 1) % p.size()];
                if ((a.second <= fy) != (b.second <= fy))
                    cuts.push_back(a.first + (fy - a.second) / (b.second - a.second) * (b.first - a.first));
            }
            std::sort(cuts.begin(), cuts.end());
            for (size_t i = 0; i + 1 < cuts.size(); i += 2)
                for (int32_t x = int32_t(std::ceil(cuts[i] - 0.5f)); float(x) + 0.5f <= cuts[i + 1]; x++)
                    put(x, y, c);
        }
    }

    void Bitmap::outline(Colour c)
    {
        const Bitmap before = *this;
        auto solid = [&](int32_t x, int32_t y) { return (before.get(x, y) >> 24) > 127; };
        for (int32_t y = 0; y < h; y++)
            for (int32_t x = 0; x < w; x++)
                if (!solid(x, y) && (solid(x - 1, y) || solid(x + 1, y) || solid(x, y - 1) || solid(x, y + 1)))
                    px[size_t(x + y * w)] = c;
    }

    void Bitmap::blit(const Bitmap& src, int32_t x, int32_t y, bool flip, float alpha, Colour flash)
    {
        const uint32_t a = uint32_t(std::clamp(alpha, 0.0f, 1.0f) * 255);
        for (int32_t j = std::max(0, -y); j < src.h && y + j < h; j++)
        {
            for (int32_t i = std::max(0, -x); i < src.w && x + i < w; i++)
            {
                Colour c = src.px[size_t((flip ? src.w - 1 - i : i) + j * src.w)];
                uint32_t own = c >> 24;
                if (!own)
                    continue;
                if (flash)
                    c = mix(c, flash, 0.65f);
                Colour& to = px[size_t(x + i + (y + j) * w)];
                uint32_t both = own * a / 255;
                to = both >= 254 ? c : mix(to, c, float(both) / 255.0f) | (std::max(to >> 24, both) << 24);
            }
        }
    }

    void Bitmap::blitScaled(const Bitmap& src, int32_t x, int32_t y, int32_t factor)
    {
        for (int32_t j = 0; j < src.h * factor; j++)
            for (int32_t i = 0; i < src.w * factor; i++)
                put(x + i, y + j, src.px[size_t(i / factor + j / factor * src.w)]);
    }

    Bitmap Bitmap::rotated() const
    {
        Bitmap out(h, w);
        for (int32_t y = 0; y < h; y++)
            for (int32_t x = 0; x < w; x++)
                out.px[size_t((h - 1 - y) + x * h)] = px[size_t(x + y * w)];
        return out;
    }

    // ---------------------------------------------------------------- text

    // clang-format off
    /// The classic 5x7 terminal font, one byte per column, lowest bit on top
    static const uint8_t font[95][5] = {
        {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},{0x24,0x2A,0x7F,0x2A,0x12},
        {0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x56,0x20,0x50},{0x00,0x08,0x07,0x03,0x00},{0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},
        {0x2A,0x1C,0x7F,0x1C,0x2A},{0x08,0x08,0x3E,0x08,0x08},{0x00,0x80,0x70,0x30,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x00,0x60,0x60,0x00},
        {0x20,0x10,0x08,0x04,0x02},{0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x72,0x49,0x49,0x49,0x46},{0x21,0x41,0x49,0x4D,0x33},
        {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x31},{0x41,0x21,0x11,0x09,0x07},{0x36,0x49,0x49,0x49,0x36},
        {0x46,0x49,0x49,0x29,0x1E},{0x00,0x00,0x14,0x00,0x00},{0x00,0x40,0x34,0x00,0x00},{0x00,0x08,0x14,0x22,0x41},{0x14,0x14,0x14,0x14,0x14},
        {0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x59,0x09,0x06},{0x3E,0x41,0x5D,0x59,0x4E},{0x7C,0x12,0x11,0x12,0x7C},{0x7F,0x49,0x49,0x49,0x36},
        {0x3E,0x41,0x41,0x41,0x22},{0x7F,0x41,0x41,0x41,0x3E},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x41,0x51,0x73},
        {0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},
        {0x7F,0x02,0x1C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},{0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},
        {0x7F,0x09,0x19,0x29,0x46},{0x26,0x49,0x49,0x49,0x32},{0x03,0x01,0x7F,0x01,0x03},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},
        {0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,0x08,0x14,0x63},{0x03,0x04,0x78,0x04,0x03},{0x61,0x59,0x49,0x4D,0x43},{0x00,0x7F,0x41,0x41,0x41},
        {0x02,0x04,0x08,0x10,0x20},{0x00,0x41,0x41,0x41,0x7F},{0x04,0x02,0x01,0x02,0x04},{0x40,0x40,0x40,0x40,0x40},{0x00,0x03,0x07,0x08,0x00},
        {0x20,0x54,0x54,0x78,0x40},{0x7F,0x28,0x44,0x44,0x38},{0x38,0x44,0x44,0x44,0x28},{0x38,0x44,0x44,0x28,0x7F},{0x38,0x54,0x54,0x54,0x18},
        {0x00,0x08,0x7E,0x09,0x02},{0x18,0xA4,0xA4,0x9C,0x78},{0x7F,0x08,0x04,0x04,0x78},{0x00,0x44,0x7D,0x40,0x00},{0x20,0x40,0x40,0x3D,0x00},
        {0x7F,0x10,0x28,0x44,0x00},{0x00,0x41,0x7F,0x40,0x00},{0x7C,0x04,0x78,0x04,0x78},{0x7C,0x08,0x04,0x04,0x78},{0x38,0x44,0x44,0x44,0x38},
        {0xFC,0x18,0x24,0x24,0x18},{0x18,0x24,0x24,0x18,0xFC},{0x7C,0x08,0x04,0x04,0x08},{0x48,0x54,0x54,0x54,0x24},{0x04,0x04,0x3F,0x44,0x24},
        {0x3C,0x40,0x40,0x20,0x7C},{0x1C,0x20,0x40,0x20,0x1C},{0x3C,0x40,0x30,0x40,0x3C},{0x44,0x28,0x10,0x28,0x44},{0x4C,0x90,0x90,0x90,0x7C},
        {0x44,0x64,0x54,0x4C,0x44},{0x00,0x08,0x36,0x41,0x00},{0x00,0x00,0x77,0x00,0x00},{0x00,0x41,0x36,0x08,0x00},{0x02,0x01,0x02,0x04,0x02},
    };
    // clang-format on

    struct Glyph
    {
        int32_t first, last; ///< columns that hold ink
    };

    static Glyph measure(char c)
    {
        if (c < 33 || c > 126)
            return {0, 2};
        const uint8_t* g = font[c - 32];
        int32_t first = 0, last = 4;
        while (first < 4 && !g[first])
            first++;
        while (last > first && !g[last])
            last--;
        return {first, last};
    }

    int32_t textWidth(const std::string& text, int32_t size)
    {
        int32_t width = 0;
        for (char c : text)
        {
            Glyph g = measure(c);
            width += (g.last - g.first + 2) * size;
        }
        return std::max(0, width - size);
    }

    void drawText(Bitmap& on, int32_t x, int32_t y, const std::string& text, Colour c, int32_t size, bool shadow)
    {
        if (shadow)
            drawText(on, x + size, y + size, text, rgb(0x0C0A18, (c >> 24) * 3 / 4), size, false);
        for (char ch : text)
        {
            Glyph g = measure(ch);
            if (ch > 32 && ch < 127)
                for (int32_t col = g.first; col <= g.last; col++)
                    for (int32_t row = 0; row < 8; row++)
                        if (font[ch - 32][col] >> row & 1)
                            on.rect(x + (col - g.first) * size, y + row * size, size, size, c);
            x += (g.last - g.first + 2) * size;
        }
    }

    void drawTextCentred(Bitmap& on, int32_t cx, int32_t y, const std::string& text, Colour c, int32_t size, bool shadow)
    {
        drawText(on, cx - textWidth(text, size) / 2, y, text, c, size, shadow);
    }

    std::vector<std::string> wrap(const std::string& text, int32_t width)
    {
        std::vector<std::string> lines;
        std::string line;
        size_t at = 0;
        while (at < text.size())
        {
            size_t end = std::min(text.find(' ', at), text.size());
            std::string word = text.substr(at, end - at);
            std::string longer = line.empty() ? word : line + " " + word;
            if (!line.empty() && textWidth(longer) > width)
            {
                lines.push_back(line);
                line = word;
            }
            else
                line = longer;
            at = end + 1;
        }
        if (!line.empty())
            lines.push_back(line);
        return lines;
    }

    int32_t drawWrapped(Bitmap& on, int32_t x, int32_t y, int32_t width, const std::string& text, Colour c, bool centred)
    {
        int32_t top = y;
        for (const auto& line : wrap(text, width))
        {
            drawText(on, centred ? x + (width - textWidth(line)) / 2 : x, y, line, c);
            y += 10;
        }
        return y - top;
    }
}
