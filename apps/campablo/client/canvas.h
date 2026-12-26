#pragma once
#include <cstdint>
#include <string>
#include <vector>

/// A software pixel canvas. Pixels are 0xAABBGGRR, which is RGBA in memory.
namespace Camp
{
    using Colour = uint32_t;

    /// From the usual 0xRRGGBB notation
    constexpr Colour rgb(uint32_t hex, uint32_t alpha = 255) { return (alpha << 24) | ((hex & 0xFF) << 16) | (hex & 0xFF00) | ((hex >> 16) & 0xFF); }
    Colour mix(Colour a, Colour b, float t);
    Colour scale(Colour c, float f); ///< brighter or darker, keeps alpha
    inline Colour withAlpha(Colour c, uint32_t alpha) { return (c & 0xFFFFFF) | (alpha << 24); }

    class Bitmap
    {
    public:
        Bitmap() = default;
        Bitmap(int32_t width, int32_t height, Colour fill = 0) : w(width), h(height), px(size_t(width * height), fill) {}

        void clear(Colour c) { std::fill(px.begin(), px.end(), c); }
        Colour get(int32_t x, int32_t y) const { return x >= 0 && y >= 0 && x < w && y < h ? px[size_t(x + y * w)] : 0; }
        void put(int32_t x, int32_t y, Colour c); ///< blends if c is see-through
        void rect(int32_t x, int32_t y, int32_t width, int32_t height, Colour c);
        void frame(int32_t x, int32_t y, int32_t width, int32_t height, Colour c);
        void line(float x0, float y0, float x1, float y1, float thickness, Colour c);
        void ellipse(float cx, float cy, float rx, float ry, Colour c);
        void ring(float cx, float cy, float rx, float ry, Colour c);
        void ball(float cx, float cy, float rx, float ry, Colour c); ///< lit from the top left
        void poly(const std::vector<std::pair<float, float>>& points, Colour c);
        void outline(Colour c); ///< around everything that has been drawn
        void blit(const Bitmap& src, int32_t x, int32_t y, bool flip = false, float alpha = 1, Colour flash = 0);
        void blitScaled(const Bitmap& src, int32_t x, int32_t y, int32_t factor);
        Bitmap rotated() const; ///< a quarter turn

        int32_t w = 0, h = 0;
        std::vector<Colour> px;
    };

    int32_t textWidth(const std::string& text, int32_t size = 1);
    void drawText(Bitmap& on, int32_t x, int32_t y, const std::string& text, Colour c, int32_t size = 1, bool shadow = true);
    void drawTextCentred(Bitmap& on, int32_t cx, int32_t y, const std::string& text, Colour c, int32_t size = 1, bool shadow = true);
    std::vector<std::string> wrap(const std::string& text, int32_t width);
    /// @return the height used
    int32_t drawWrapped(Bitmap& on, int32_t x, int32_t y, int32_t width, const std::string& text, Colour c, bool centred = false);
}
