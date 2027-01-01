#include "art.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <random>

namespace Camp
{
    namespace
    {
        const Colour INK = rgb(0x1B1428);

        struct Look
        {
            Colour skin, hair, shirt, trousers, hat;
        };

        const Look& look(HeroId id)
        {
            static const Look looks[] = {
                {rgb(0xF6C9A0), rgb(0xC8452A), rgb(0xE8772E), rgb(0x4A3A5C), rgb(0xD63A3A)}, // Fire Starter
                {rgb(0xE8B48A), rgb(0x5A3B28), rgb(0x3A78C2), rgb(0x3C4450), rgb(0x27518C)}, // Navigator
                {rgb(0xF2BE96), rgb(0x3A2A24), rgb(0x4F9A56), rgb(0x54402E), rgb(0xF7F3E8)}, // Cook
                {rgb(0xF0C4A0), rgb(0x9A7440), rgb(0xE9C438), rgb(0x5B6B4A), rgb(0x9A8A58)}, // Tent Poles
                {rgb(0xD9A074), rgb(0xE9CC78), rgb(0x2C9C98), rgb(0x3A4A6A), rgb(0x55703A)}, // Angler
                {rgb(0xEAB58E), rgb(0x2C2438), rgb(0x8A4AA8), rgb(0x38405A), rgb(0xD64A8A)}, // Guitarist
            };
            return looks[size_t(id)];
        }

        void drawHeld(Bitmap& b, HeroId id, float hx, float hy, bool attack)
        {
            const Colour wood = rgb(0x8A5A34), metal = rgb(0xB9C2CC);
            switch (id)
            {
                case HeroId::FireStarter:
                    b.line(hx, hy + 2, hx + 2, hy - 7, 2, wood);
                    b.ball(hx + 2.5f, hy - 9, 3, 3.6f, rgb(0xFF8A1E));
                    b.ellipse(hx + 2.5f, hy - 8.5f, 1.6f, 2, rgb(0xFFE66A));
                    break;
                case HeroId::Navigator:
                    b.line(hx, hy + 3, hx + 1, hy - 3, 2, wood);
                    b.line(hx + 1, hy - 3, hx - 2, hy - 7, 1.6f, wood);
                    b.line(hx + 1, hy - 3, hx + 4, hy - 7, 1.6f, wood);
                    b.line(hx - 2, hy - 7, hx + 4, hy - 7, 1, rgb(0xE8E0D0));
                    break;
                case HeroId::Cook:
                    if (attack)
                    {
                        b.line(hx, hy, hx + 5, hy, 2, wood);
                        b.ball(hx + 8, hy, 4.5f, 3.5f, rgb(0x4C5058));
                    }
                    else
                    {
                        b.line(hx, hy, hx + 1, hy - 5, 2, wood);
                        b.ball(hx + 1.5f, hy - 9, 4.5f, 4.5f, rgb(0x4C5058));
                        b.ellipse(hx + 1.5f, hy - 9, 2.6f, 2.6f, rgb(0x33363E));
                    }
                    break;
                case HeroId::TentPoles: // a mallet, for the pegs
                    b.line(hx, hy + 3, hx + (attack ? 6 : 1), hy - (attack ? 1 : 7), 2, wood);
                    b.rect(int32_t(hx) + (attack ? 5 : -2), int32_t(hy) - (attack ? 4 : 11), attack ? 5 : 7, attack ? 7 : 5, metal);
                    break;
                case HeroId::Angler:
                    b.line(hx - 1, hy + 4, hx + 8, hy - 17, 1.4f, wood);
                    b.line(hx + 8, hy - 17, hx + 9, hy - (attack ? 14 : 6), 1, rgb(0xE8F0FF));
                    break;
                case HeroId::Guitarist:
                    break; // drawn in front of the body
                case HeroId::Count:
                    break;
            }
        }

        void drawGuitar(Bitmap& b, float x, float y)
        {
            b.line(x, y, x + 11, y - 6, 2, rgb(0x5A3420));
            b.rect(int32_t(x) + 10, int32_t(y) - 8, 3, 3, rgb(0x2C1A14));
            b.ball(x - 1, y + 1, 4.6f, 4, rgb(0xD98A3A));
            b.ball(x + 3, y - 1.5f, 3.2f, 2.8f, rgb(0xD98A3A));
            b.ellipse(x + 0.5f, y, 1.5f, 1.5f, rgb(0x3A2018));
        }

        /// The big one: mat on top, mug on the side
        void drawPack(Bitmap& b, float x, float y, Colour pack, bool back)
        {
            const float w = back ? 8.0f : 6.0f;
            b.poly({{x - w, y - 9}, {x + w, y - 9}, {x + w + 1, y + 7}, {x - w - 1, y + 7}}, pack);
            b.rect(int32_t(x - w) + 1, int32_t(y) - 1, int32_t(w * 2) - 2, 1, scale(pack, 0.6f));
            b.rect(int32_t(x - w) + 2, int32_t(y) + 1, int32_t(w * 2) - 4, 4, scale(pack, 1.25f));
            b.line(x - w, y - 11, x + w, y - 11, 5, rgb(0x5A9A7A));
            b.rect(int32_t(x) - 1, int32_t(y) - 14, 2, 6, rgb(0x2E5A48));
            b.ball(x - w - 1, y + 4, 2, 2.4f, rgb(0xC0C8D4));
        }

        Sprite drawHero(HeroId id, int32_t frame, bool back, bool loaded = false)
        {
            const Look& l = look(id);
            Sprite s{loaded ? Bitmap(46, 42) : Bitmap(38, 42), loaded ? 23 : 17, 38};
            Bitmap& b = s.image;
            const bool walking = frame < Art::Idle;
            const float swing = !walking ? 0.0f : frame == 0 ? -3.0f : frame == 2 ? 3.0f : 0.0f;
            const float bob = walking && frame % 2 == 1 ? -1.0f : 0.0f;
            const bool attack = frame == Art::Attack;
            const float cx = loaded ? 23.0f : 17.0f, lean = attack ? 1.5f : 0.0f;

            // legs and boots
            b.line(cx - 2.5f, 29, cx - 2.5f + swing, 35, 3.6f, scale(l.trousers, 0.85f));
            b.line(cx + 2.5f, 29, cx + 2.5f - swing, 35, 3.6f, l.trousers);
            b.ellipse(cx - 2 + swing, 36.5f, 3, 2, rgb(0x4A2E22));
            b.ellipse(cx + 3 - swing, 36.5f, 3, 2, rgb(0x5C3A2A));

            const float ty = 25 + bob, hy = 13.5f + bob, hx = cx + lean;
            const float handX = cx + (attack ? 11.0f : 8.0f), handY = ty + (attack ? -2.0f : 2.0f + swing * 0.3f);

            // backpack
            const Colour pack = id == HeroId::TentPoles ? rgb(0xC0503A) : rgb(0x7A5A3C);
            if (!back && loaded)
                drawPack(b, cx - 8, ty - 2, pack, false);
            else if (!back)
                b.ball(cx - 5.5f, ty - 1, 4, id == HeroId::TentPoles ? 7.5f : 5.5f, pack);
            if (back)
                drawHeld(b, id, handX, handY, attack);

            // far arm, body, near arm
            b.line(cx - 4, ty - 2, cx - 6.5f, ty + 3 - swing * 0.4f, 3.2f, scale(l.shirt, 0.75f));
            b.ball(cx + lean * 0.5f, ty, 6.2f, 6.8f, l.shirt);
            if (id == HeroId::Cook && !back)
            {
                b.poly({{cx - 2, ty - 5}, {cx + 5, ty - 5}, {cx + 6, ty + 6}, {cx - 3, ty + 6}}, rgb(0xF2EDE0));
                b.rect(int32_t(cx), int32_t(ty) + 1, 4, 3, rgb(0xD8D0BE));
            }
            if (id == HeroId::Angler && !back)
            {
                b.rect(int32_t(cx) - 3, int32_t(ty) - 3, 3, 3, rgb(0xC9B070));
                b.rect(int32_t(cx) + 2, int32_t(ty) - 3, 3, 3, rgb(0xC9B070));
            }
            if (id == HeroId::FireStarter && !back)
                b.rect(int32_t(cx) + 1, int32_t(ty) - 6, 1, 12, rgb(0xFFD07A)); // zip
            if (id == HeroId::Navigator && !back)
            {
                b.line(cx - 3, ty - 6, cx + 1, ty + 1, 1, rgb(0x2A2030));
                b.ball(cx + 1.5f, ty + 1.5f, 2, 2, rgb(0xE9C860)); // compass
            }
            if (back && loaded)
                drawPack(b, cx, ty, pack, true);
            else if (back)
            {
                b.ball(cx, ty, 5.5f, id == HeroId::TentPoles ? 8.0f : 6.0f, pack);
                b.rect(int32_t(cx) - 5, int32_t(ty) - 5, 10, 3, scale(pack, 1.35f)); // sleeping mat
            }

            if (id == HeroId::Guitarist && !back)
                drawGuitar(b, cx + 1, ty + 3);
            b.line(cx + 4, ty - 2, handX, handY, 3.2f, l.shirt);
            b.ellipse(handX, handY, 1.9f, 1.9f, l.skin);
            if (!back)
                drawHeld(b, id, handX, handY, attack);

            // head
            if (id == HeroId::Guitarist || id == HeroId::Angler)
                b.ball(hx - 2, hy + 3, 6.5f, 7, l.hair); // long hair behind
            b.ball(hx, hy, 7, 6.8f, back ? l.hair : l.skin);
            if (!back)
            {
                b.poly({{hx - 7, hy + 2}, {hx - 7, hy - 5}, {hx, hy - 7.5f}, {hx + 6.5f, hy - 4}, {hx + 5, hy - 2}, {hx - 2, hy - 3}, {hx - 4, hy + 2}},
                       l.hair);
                b.rect(int32_t(hx) + 0, int32_t(hy), 2, 3, INK);
                b.rect(int32_t(hx) + 4, int32_t(hy), 2, 3, INK);
                b.put(int32_t(hx), int32_t(hy), rgb(0xFFFFFF));
                b.put(int32_t(hx) + 4, int32_t(hy), rgb(0xFFFFFF));
                b.put(int32_t(hx) - 1, int32_t(hy) + 3, rgb(0xE88A78));
                b.put(int32_t(hx) + 6, int32_t(hy) + 3, rgb(0xE88A78));
            }

            switch (id)
            {
                case HeroId::FireStarter: // bobble hat
                    b.poly({{hx - 7.5f, hy - 2}, {hx - 6, hy - 7}, {hx, hy - 9.5f}, {hx + 6, hy - 7}, {hx + 7.5f, hy - 2}}, l.hat);
                    b.rect(int32_t(hx) - 7, int32_t(hy) - 4, 15, 3, rgb(0xF4E6D0));
                    b.ball(hx, hy - 10.5f, 2.6f, 2.6f, rgb(0xF4E6D0));
                    break;
                case HeroId::Navigator: // cap and glasses
                    b.poly({{hx - 7, hy - 2}, {hx - 6, hy - 7}, {hx, hy - 8.5f}, {hx + 6, hy - 7}, {hx + 7, hy - 3}}, l.hat);
                    if (!back)
                    {
                        b.rect(int32_t(hx) + 1, int32_t(hy) - 4, 10, 2, scale(l.hat, 0.7f));
                        b.frame(int32_t(hx) - 1, int32_t(hy) - 1, 4, 5, rgb(0xE8E8F0));
                        b.frame(int32_t(hx) + 3, int32_t(hy) - 1, 4, 5, rgb(0xE8E8F0));
                    }
                    break;
                case HeroId::Cook: // chef's hat and moustache
                    b.rect(int32_t(hx) - 6, int32_t(hy) - 7, 12, 4, scale(l.hat, 0.9f));
                    b.ball(hx - 3.5f, hy - 9, 4, 3.6f, l.hat);
                    b.ball(hx + 3.5f, hy - 9, 4, 3.6f, l.hat);
                    b.ball(hx, hy - 10.5f, 4, 3.4f, l.hat);
                    if (!back)
                        b.line(hx, hy + 4, hx + 6, hy + 4, 2, l.hair);
                    break;
                case HeroId::TentPoles: // bucket hat, worried
                    b.poly({{hx - 6, hy - 3}, {hx - 5, hy - 8.5f}, {hx + 5, hy - 8.5f}, {hx + 6, hy - 3}}, l.hat);
                    b.poly({{hx - 9, hy - 1}, {hx - 6, hy - 4}, {hx + 6, hy - 4}, {hx + 9, hy - 1}}, scale(l.hat, 0.8f));
                    if (!back)
                        b.put(int32_t(hx) + 8, int32_t(hy) + 1, rgb(0x9AD8FF)); // sweat
                    break;
                case HeroId::Angler: // wide hat with a fly in it
                    b.poly({{hx - 5, hy - 3}, {hx - 4, hy - 9}, {hx + 4, hy - 9}, {hx + 5, hy - 3}}, l.hat);
                    b.ellipse(hx, hy - 3, 9, 2, scale(l.hat, 0.8f));
                    b.rect(int32_t(hx) + 2, int32_t(hy) - 7, 2, 2, rgb(0xFF5A4A));
                    break;
                case HeroId::Guitarist: // headband
                    b.rect(int32_t(hx) - 7, int32_t(hy) - 4, 14, 2, l.hat);
                    break;
                case HeroId::Count:
                    break;
            }
            b.outline(INK);
            return s;
        }

        /// Head and shoulders, 44 pixels wide, seen from the front
        Bitmap drawPortrait(HeroId id)
        {
            static const uint32_t backdrops[] = {0x7A2E2A, 0x24507A, 0x2F6A44, 0x7A6424, 0x1F6A70, 0x552C70};
            const Look& l = look(id);
            const int32_t size = Art::PORTRAIT;
            Bitmap b(size, size);
            const float cx = 22, cy = 23;

            if (id == HeroId::Guitarist || id == HeroId::Angler)
                b.ball(cx, cy + 5, 14, 16, l.hair);
            b.ball(cx, 48, 18, 13, l.shirt);
            b.rect(18, 32, 8, 7, scale(l.skin, 0.8f));
            b.ball(cx, cy, 11, 12, l.skin);
            b.ball(cx - 11, cy + 1, 2, 3, l.skin);
            b.ball(cx + 11, cy + 1, 2, 3, scale(l.skin, 0.8f));

            // hair line
            b.poly({{cx - 12, cy + 1},
                    {cx - 12, cy - 8},
                    {cx, cy - 14},
                    {cx + 12, cy - 8},
                    {cx + 12, cy + 1},
                    {cx + 9, cy - 5},
                    {cx + 2, cy - 7},
                    {cx - 8, cy - 4}},
                   l.hair);

            // face
            const bool worried = id == HeroId::TentPoles;
            for (int32_t side : {-1, 1})
            {
                float ex = cx + float(side) * 4.5f;
                b.ellipse(ex, cy + 1, 2.4f, 2.6f, rgb(0xFFFFFF));
                b.rect(int32_t(ex) - (side < 0 ? 0 : 1), int32_t(cy), 2, 3, id == HeroId::Angler ? rgb(0x2A6A7A) : rgb(0x3A2418));
                float tilt = worried ? 1.5f * float(side) : id == HeroId::FireStarter ? -1.4f * float(side) : 0;
                b.line(ex - 2.5f, cy - 3 - tilt, ex + 2.5f, cy - 3 + tilt, 1.5f, scale(l.hair, 0.8f));
            }
            b.line(cx, cy + 2, cx + 1, cy + 5, 1.2f, scale(l.skin, 0.72f));
            b.ellipse(cx - 7, cy + 5, 2, 1.4f, mix(l.skin, rgb(0xE86050), 0.45f));
            b.ellipse(cx + 7, cy + 5, 2, 1.4f, mix(l.skin, rgb(0xE86050), 0.45f));
            const Colour mouth = rgb(0x8A3030);
            if (worried)
            {
                b.line(cx - 3, cy + 9, cx, cy + 8, 1.2f, mouth);
                b.line(cx, cy + 8, cx + 3, cy + 9, 1.2f, mouth);
            }
            else if (id == HeroId::FireStarter || id == HeroId::Guitarist)
            {
                b.poly({{cx - 4, cy + 7}, {cx + 4, cy + 7}, {cx + 1, cy + 10}, {cx - 1, cy + 10}}, mouth);
                b.rect(int32_t(cx) - 3, int32_t(cy) + 7, 6, 1, rgb(0xFFFFFF));
            }
            else
                b.line(cx - 3, cy + 8, cx + 3, cy + 7.6f, 1.3f, mouth);

            switch (id)
            {
                case HeroId::FireStarter:
                    b.poly({{cx - 13, cy - 5}, {cx - 10, cy - 15}, {cx, cy - 19}, {cx + 10, cy - 15}, {cx + 13, cy - 5}}, l.hat);
                    for (int32_t i = -10; i <= 10; i += 5)
                        b.line(cx + float(i), cy - 9, cx + float(i) * 0.5f, cy - 16, 1.2f, scale(l.hat, 0.75f));
                    b.rect(int32_t(cx) - 13, int32_t(cy) - 9, 26, 5, rgb(0xF4E6D0));
                    b.ball(cx, 4, 4, 3.6f, rgb(0xF4E6D0));
                    b.ellipse(cx - 6, cy + 7, 1.6f, 1, rgb(0x5A4A48)); // soot
                    b.ball(39, 35, 3.5f, 5, rgb(0xFF8A1E));
                    b.ellipse(39, 36, 1.8f, 3, rgb(0xFFE66A));
                    b.line(39, 40, 39, 44, 1.5f, rgb(0xD8B078));
                    break;
                case HeroId::Navigator:
                    b.poly({{cx - 12, cy - 6}, {cx - 10, cy - 15}, {cx, cy - 18}, {cx + 10, cy - 15}, {cx + 12, cy - 6}}, l.hat);
                    b.poly({{cx - 13, cy - 6}, {cx + 13, cy - 6}, {cx + 10, cy - 3}, {cx - 10, cy - 3}}, scale(l.hat, 0.65f));
                    b.ball(cx, cy - 11, 2.6f, 2.6f, rgb(0xE9C860));
                    b.frame(int32_t(cx) - 9, int32_t(cy) - 2, 8, 7, rgb(0xE8E8F0));
                    b.frame(int32_t(cx) + 1, int32_t(cy) - 2, 8, 7, rgb(0xE8E8F0));
                    b.rect(int32_t(cx) - 1, int32_t(cy), 2, 1, rgb(0xE8E8F0));
                    b.poly({{cx - 7, cy + 10}, {cx + 7, cy + 10}, {cx + 4, cy + 14}, {cx - 4, cy + 14}}, l.hair);
                    break;
                case HeroId::Cook:
                    b.rect(int32_t(cx) - 11, int32_t(cy) - 13, 22, 7, scale(l.hat, 0.88f));
                    b.ball(cx - 8, cy - 16, 7, 5.5f, l.hat);
                    b.ball(cx + 8, cy - 16, 7, 5.5f, l.hat);
                    b.ball(cx, cy - 18, 8, 5, l.hat);
                    b.line(cx - 6, cy + 7, cx, cy + 5.5f, 2.6f, l.hair);
                    b.line(cx, cy + 5.5f, cx + 6, cy + 7, 2.6f, l.hair);
                    b.poly({{cx - 9, 37}, {cx + 9, 37}, {cx + 10, 44}, {cx - 10, 44}}, rgb(0xF2EDE0));
                    break;
                case HeroId::TentPoles:
                    b.poly({{cx - 10, cy - 7}, {cx - 8, cy - 18}, {cx + 8, cy - 18}, {cx + 10, cy - 7}}, l.hat);
                    b.poly({{cx - 16, cy - 3}, {cx - 10, cy - 9}, {cx + 10, cy - 9}, {cx + 16, cy - 3}}, scale(l.hat, 0.8f));
                    b.ellipse(cx + 13, cy + 2, 1.4f, 2.4f, rgb(0x9AD8FF));
                    for (int32_t i = 0; i < 9; i++)
                        b.put(int32_t(cx) - 6 + i * 3 / 2, int32_t(cy) + 11 - i % 2, scale(l.skin, 0.65f)); // stubble
                    b.ball(6, 38, 6, 9, rgb(0xC0503A));                                                     // an optimistic backpack
                    break;
                case HeroId::Angler:
                    b.poly({{cx - 9, cy - 8}, {cx - 7, cy - 19}, {cx + 7, cy - 19}, {cx + 9, cy - 8}}, l.hat);
                    b.ellipse(cx, cy - 8, 18, 3.4f, scale(l.hat, 0.8f));
                    b.rect(int32_t(cx) - 9, int32_t(cy) - 12, 18, 2, rgb(0x2C3A22));
                    b.ball(cx + 5, cy - 13, 2, 2, rgb(0xFF5A4A));
                    b.line(cx + 5, cy - 13, cx + 9, cy - 17, 1.2f, rgb(0xFFE08A));
                    b.line(38, 44, 42, 8, 1.6f, rgb(0x8A5A34));
                    break;
                case HeroId::Guitarist:
                    b.rect(int32_t(cx) - 12, int32_t(cy) - 8, 24, 3, l.hat);
                    b.line(cx - 12, cy - 6, cx - 17, cy, 2, l.hat);
                    b.line(28, 44, 43, 27, 3.4f, rgb(0x5A3420));
                    b.rect(39, 23, 5, 6, rgb(0x2C1A14));
                    break;
                case HeroId::Count:
                    break;
            }
            b.outline(INK);

            Bitmap framed(size, size);
            const Colour back = rgb(backdrops[size_t(id)]);
            for (int32_t y = 0; y < size; y++)
                for (int32_t x = 0; x < size; x++)
                    framed.put(x, y, mix(scale(back, 1.45f), scale(back, 0.6f), float(y + ((x + y) % 2) * 5) / float(size)));
            framed.blit(b, 0, 0);
            framed.frame(0, 0, size, size, INK);
            return framed;
        }

        // ------------------------------------------------------------ enemies

        Sprite drawMosquito(int32_t f)
        {
            Sprite s{Bitmap(18, 18), 9, 24};
            Bitmap& b = s.image;
            float wing = f % 2 ? -4.0f : 2.0f;
            b.line(9, 11, 7, 16, 1, rgb(0x2A2030));
            b.line(10, 11, 12, 16, 1, rgb(0x2A2030));
            b.ball(7.5f, 10.5f, 4, 2.2f, rgb(0x6A4A5A));
            b.rect(5, 9, 1, 3, rgb(0xC8B0B8));
            b.rect(7, 9, 1, 3, rgb(0xC8B0B8));
            b.ball(12, 9, 2.4f, 2.4f, rgb(0x4A3444));
            b.put(13, 8, rgb(0xFF4040));
            b.line(14, 10, 17, 13, 1, rgb(0x2A2030));
            b.outline(INK);
            b.poly({{9, 9}, {4, 5 + wing}, {8, 3 + wing}}, rgb(0xDDE8FF, 170));
            b.poly({{10, 9}, {11, 2 + wing}, {15, 4 + wing}}, rgb(0xDDE8FF, 170));
            return s;
        }

        Sprite drawRaccoon(int32_t f, bool attack)
        {
            Sprite s{Bitmap(36, 28), 17, 25};
            Bitmap& b = s.image;
            const Colour fur = rgb(0x7E7A88), dark = rgb(0x36323E), pale = rgb(0xD8D4DC);
            float swing = f % 2 ? 2.0f : -2.0f;
            for (int32_t i = 0; i < 5; i++) // striped tail
                b.ball(9.0f - float(i) * 1.5f, 17.0f - float(i) * 2.4f, 3, 2.8f, i % 2 ? dark : fur);
            b.line(12, 20, 12 + swing, 24, 3, dark);
            b.line(20, 20, 20 - swing, 24, 3, dark);
            b.ball(16, 17, 7.5f, 5.5f, fur);
            b.ball(17, 19, 5, 3, pale);
            b.line(21, 17, attack ? 30.0f : 24.0f, attack ? 15.0f : 21.0f, 2.6f, dark);
            b.ball(20, 6.5f, 2, 2.4f, dark);
            b.ball(28, 6.5f, 2, 2.4f, dark);
            b.ball(24, 11, 6.5f, 5.5f, fur);
            b.ellipse(25, 13.5f, 4.5f, 2.6f, pale);
            b.rect(19, 9, 11, 3, dark); // the mask
            b.rect(22, 10, 2, 2, rgb(0xFFF0A0));
            b.rect(27, 10, 2, 2, rgb(0xFFF0A0));
            b.rect(28, 13, 2, 2, INK);
            b.poly({{18, 8}, {19, 4.5f}, {29, 4.5f}, {30.5f, 8}}, rgb(0xC23A3A)); // pirate bandana
            b.line(18, 7, 15, 9, 2, rgb(0xC23A3A));
            b.put(22, 6, rgb(0xFFE0E0));
            b.put(26, 6, rgb(0xFFE0E0));
            b.outline(INK);
            return s;
        }

        Sprite drawGull(int32_t f, bool attack)
        {
            Sprite s{Bitmap(36, 28), 17, 38};
            Bitmap& b = s.image;
            const Colour white = rgb(0xF4F2EC), grey = rgb(0x9AA4B4);
            float up = attack ? -9.0f : f % 2 ? 7.0f : -7.0f;
            b.poly({{14, 13}, {20, 13}, {12, 13 + up}, {3, 15 + up * 1.2f}}, grey);
            b.poly({{4, 14}, {10, 12}, {10, 17}}, white);
            b.ball(16, 15, 7.5f, 4, white);
            b.ball(24, 11.5f, 3.8f, 3.6f, white);
            b.poly({{27, 11}, {33, 13}, {27, 14}}, rgb(0xF2A62C));
            b.rect(25, 10, 2, 2, INK);
            b.line(23, 9, 27, 9.6f, 1, rgb(0x5A5060)); // permanently annoyed
            b.poly({{15, 13}, {21, 14}, {20, 14 + up * 1.1f}, {12, 16 + up * 1.5f}}, scale(grey, 1.15f));
            b.poly({{12, 16 + up * 1.5f}, {17, 14 + up * 1.2f}, {15, 14 + up}}, rgb(0x3A3A48));
            b.outline(INK);
            return s;
        }

        Sprite drawPike(int32_t f, bool attack)
        {
            Sprite s{Bitmap(36, 26), 18, 21};
            Bitmap& b = s.image;
            const Colour green = rgb(0x5E8A4E), belly = rgb(0xD8D8A0);
            const float lift = attack ? -3.0f : f % 2 ? 0.0f : 1.0f;
            b.poly({{4, 9 + lift}, {10, 14 + lift}, {3, 19 + lift}}, scale(green, 0.8f));
            b.ball(16, 14 + lift, 10, 5, green);
            b.ellipse(17, 16.5f + lift, 8, 2.2f, belly);
            b.poly({{12, 10 + lift}, {17, 5 + lift}, {18, 10 + lift}}, scale(green, 0.75f));
            for (int32_t i = 0; i < 5; i++)
                b.rect(9 + i * 3, int32_t(11 + lift) + i % 2, 2, 1, rgb(0xC0D88A));
            if (attack)
            {
                b.poly({{23, 10 + lift}, {34, 6 + lift}, {24, 14 + lift}}, green);
                b.poly({{23, 14 + lift}, {33, 19 + lift}, {22, 18 + lift}}, belly);
                for (int32_t i = 0; i < 3; i++)
                    b.rect(26 + i * 3, int32_t(9 + lift) + 1 - i, 1, 2, rgb(0xFFFFFF));
            }
            else
                b.poly({{23, 10 + lift}, {34, 13.5f + lift}, {23, 18 + lift}}, green);
            b.rect(23, int32_t(10 + lift), 3, 3, rgb(0x9AFFC0));
            b.rect(24, int32_t(11 + lift), 1, 2, INK);
            b.outline(INK);
            b.ellipse(16, 21, 13, 3, rgb(0x9AD0E8, 120)); // half in the water
            return s;
        }

        Sprite drawBear(int32_t f, bool attack, bool captain)
        {
            Sprite s{Bitmap(captain ? 72 : 52, captain ? 78 : 46), captain ? 32 : 24, captain ? 73 : 42};
            Bitmap& b = s.image;
            const Colour fur = captain ? rgb(0x6A4430) : rgb(0x7A5236), dark = scale(fur, 0.72f), snout = rgb(0xC09A72);
            const float swing = f % 2 ? 3.0f : -3.0f;

            if (!captain)
            {
                b.line(13, 32, 13 + swing, 40, 7, dark);
                b.line(30, 32, 30 - swing, 40, 7, dark);
                b.ball(22, 25, 17, 12, fur);
                b.line(17, 33, 17 - swing, 40.5f, 7, fur);
                b.line(33, 31, attack ? 44.0f : 34 + swing, attack ? 24.0f : 40.5f, 7, fur);
                if (attack)
                    for (int32_t i = 0; i < 3; i++)
                        b.line(46, 21.0f + float(i) * 3, 49, 22.0f + float(i) * 3, 1, rgb(0xFFFFFF));
                b.ball(31, 9, 3.5f, 3.5f, dark);
                b.ball(42, 10, 3, 3.5f, dark);
                b.ball(37, 17, 9, 8.5f, fur);
                b.ball(42, 20.5f, 5, 4, snout);
                b.ellipse(45.5f, 18.5f, 2, 1.6f, INK);
                b.line(41, 23, 45, 22.5f, 1.2f, INK);
                b.rect(36, 14, 2, 3, INK);
                b.rect(41, 14, 2, 3, INK);
                b.outline(INK);
                return s;
            }

            // The Captain walks upright, in a coat
            const Colour coat = rgb(0x8E2434), gold = rgb(0xEBC04A);
            b.line(24, 60, 23 + swing, 70, 9, dark);
            b.line(40, 60, 41 - swing, 70, 9, rgb(0x8A5A34)); // peg leg
            b.ball(23 + swing, 71, 6, 3, dark);
            b.poly({{14, 36}, {50, 36}, {55, 66}, {9, 66}}, scale(coat, 0.8f));
            b.ball(32, 46, 17, 17, coat);
            b.poly({{26, 32}, {40, 32}, {36, 60}, {28, 60}}, rgb(0xE8E0CC));
            b.rect(15, 53, 35, 4, rgb(0x3A2418));
            b.rect(29, 52, 8, 6, gold);
            for (int32_t i = 0; i < 3; i++)
            {
                b.ellipse(24, 37.0f + float(i) * 6, 1.5f, 1.5f, gold);
                b.ellipse(42, 37.0f + float(i) * 6, 1.5f, 1.5f, gold);
            }
            b.line(17, 38, 10, 50 - swing, 9, coat);
            b.ball(10, 52 - swing, 5, 5, fur);
            const float ax = attack ? 62.0f : 55.0f, ay = attack ? 34.0f : 48.0f + swing;
            b.line(47, 38, ax - 3, ay, 9, coat);
            // cutlass
            b.line(ax, ay, ax + (attack ? 7 : 5), ay - (attack ? 6 : 22), 3.4f, rgb(0xD0D8E0));
            b.line(ax - 3, ay - 2, ax + 5, ay, 2.4f, gold);
            b.ball(ax, ay + 1, 5, 5, fur);
            // head
            b.ball(21, 13, 4.5f, 4.5f, dark);
            b.ball(43, 13, 4.5f, 4.5f, dark);
            b.ball(32, 23, 13, 11.5f, fur);
            b.ball(37, 28, 7.5f, 5.5f, snout);
            b.ellipse(41, 25, 2.6f, 2, INK);
            b.line(34, 32, 42, 31, 1.6f, INK);
            b.rect(36, 32, 2, 2, rgb(0xFFFFFF));
            b.rect(37, 19, 3, 4, rgb(0xFFD23A));
            b.rect(38, 20, 2, 3, INK);
            b.ellipse(27.5f, 21, 3.8f, 3.6f, INK); // eye patch
            b.line(20, 15, 44, 17, 1.4f, INK);
            // hat
            b.poly({{12, 17}, {17, 6}, {32, 1.5f}, {47, 6}, {52, 17}, {42, 12.5f}, {32, 11}, {22, 12.5f}}, rgb(0x2A2438));
            b.line(12.5f, 16, 22, 11.5f, 1.4f, gold);
            b.line(22, 11.5f, 42, 11.5f, 1.4f, gold);
            b.line(42, 11.5f, 51.5f, 16, 1.4f, gold);
            b.ellipse(32, 6.5f, 2.6f, 2.4f, rgb(0xF4F0E4));
            b.rect(31, 6, 1, 1, INK);
            b.rect(33, 6, 1, 1, INK);
            b.outline(INK);
            return s;
        }

        Sprite drawGhost(int32_t f, bool attack, bool gunner)
        {
            Sprite s{Bitmap(38, 44), 17, 44};
            Bitmap& b = s.image;
            const Colour glow = rgb(0x8AF0D8), pale = rgb(0xD0FFF2), dark = rgb(0x2C6A78);
            float sway = f % 2 ? 1.5f : -1.5f;
            b.poly({{10, 20}, {25, 20}, {24 + sway, 33}, {19 + sway * 2, 40}, {16 + sway, 34}, {12 + sway * 2, 38}, {9, 30}}, glow);
            b.ball(17, 23, 8, 7, gunner ? rgb(0x6AB8D8) : glow);
            b.poly({{12, 18}, {22, 18}, {20, 28}, {14, 28}}, pale);
            b.rect(9, 27, 17, 2, dark);
            const float hx = attack ? 30.0f : 26.0f, hy = attack ? 19.0f : 25.0f;
            b.line(22, 21, hx, hy, 3.4f, glow);
            if (gunner)
            {
                b.line(hx - 1, hy - 1, hx + 7, hy - 2, 2.6f, rgb(0x4A5A6A));
                b.line(hx, hy, hx - 1, hy + 3, 2.4f, rgb(0x7A5A4A));
            }
            else
                b.line(hx, hy, hx + (attack ? 7 : 5), hy - (attack ? 3 : 13), 2.4f, rgb(0xE8FFFF));
            b.ball(17, 12, 7, 7, pale);
            b.rect(15, 11, 3, 4, dark);
            b.rect(20, 11, 3, 4, dark);
            b.rect(18, 16, 1, 2, dark);
            for (int32_t i = 0; i < 3; i++)
                b.rect(15 + i * 2, 18, 1, 2, dark);
            if (gunner)
                b.poly({{6, 9}, {12, 3}, {22, 3}, {28, 9}, {17, 7}}, rgb(0x2A4A66));
            else
            {
                b.poly({{10, 9}, {12, 4}, {22, 4}, {24, 9}}, rgb(0x3A8A90));
                b.line(10, 8, 5 + sway, 13, 2.4f, rgb(0x3A8A90));
            }
            b.outline(rgb(0x154050));
            for (auto& p : b.px)
                if (p >> 24)
                    p = withAlpha(p, 205);
            return s;
        }

        Sprite drawTentacle(int32_t f)
        {
            Sprite s{Bitmap(48, 64), 24, 57};
            Bitmap& b = s.image;
            const Colour skin = rgb(0x9A3E78), sucker = rgb(0xF0B0C8);
            const float sway = std::sin(float(f) * 6.2832f / 6);
            for (int32_t i = 0; i <= 44; i++)
            {
                float t = float(i) / 44;
                float x = 24 + std::sin(t * 4.2f + sway * 0.9f) * 11 * t + t * t * 6 * sway;
                float y = 56 - t * 46 + (t > 0.8f ? (t - 0.8f) * 30 : 0);
                float r = 7.5f * (1 - t) + 2.2f;
                b.ball(x, y, r, r * 0.85f, skin);
                if (i % 5 == 2 && t < 0.9f)
                    b.ellipse(x + r * 0.45f, y, r * 0.3f + 0.4f, r * 0.3f + 0.4f, sucker);
            }
            b.outline(INK);
            b.ellipse(24, 58, 14, 4, rgb(0x4A7A90, 190));
            b.ring(24, 58, 16, 5, rgb(0xC8F0FF, 150));
            return s;
        }

        Sprite drawKraken(int32_t f)
        {
            Sprite s{Bitmap(150, 118), 75, 96};
            Bitmap& b = s.image;
            const Colour skin = rgb(0x8E3672), dark = rgb(0x5A2258), spot = rgb(0xB85A92);
            const float sway = f % 2 ? 1.0f : -1.0f;
            for (int32_t side : {-1, 1})
            {
                for (int32_t arm = 0; arm < 2; arm++)
                {
                    for (int32_t i = 0; i <= 30; i++)
                    {
                        float t = float(i) / 30;
                        float x = 75 + float(side) * (28 + float(arm) * 12 + std::sin(t * 3 + float(arm)) * 14 + t * 8);
                        float y = 98 - t * (62 - float(arm) * 26) + sway * t * 3 * float(side);
                        float r = 7 * (1 - t) + 2;
                        b.ball(x, y, r, r, arm ? dark : skin);
                        if (i % 5 == 3)
                            b.ellipse(x - float(side) * r * 0.4f, y, r * 0.3f + 0.4f, r * 0.3f + 0.4f, rgb(0xF0B0C8));
                    }
                }
            }
            b.ball(75, 48 + sway, 34, 42, skin);
            b.ball(75, 80 + sway, 36, 22, skin);
            for (auto p : {std::pair<float, float>{58, 24}, {92, 20}, {72, 14}, {98, 38}, {52, 44}, {84, 32}})
                b.ellipse(p.first, p.second + sway, 4.5f, 3.6f, spot);
            for (int32_t side : {-1, 1})
            {
                float ex = 75 + float(side) * 16;
                b.ball(ex, 66 + sway, 10, 9, rgb(0xFFE25A));
                b.ellipse(ex + 1, 67 + sway, 7, 2.6f, INK); // goat-like pupils
                b.poly({{ex - 12, 58 + sway - float(side) * 4},
                        {ex + 12, 58 + sway + float(side) * 4 * -1 + float(side) * 8},
                        {ex + 11, 53 + sway},
                        {ex - 11, 53 + sway}},
                       dark);
            }
            b.poly({{66, 82 + sway}, {84, 82 + sway}, {75, 92 + sway}}, rgb(0x2A1A20));
            // It has been collecting hats
            b.poly({{48, 18}, {54, 5}, {74, 0}, {94, 5}, {102, 18}, {88, 12}, {75, 10}, {62, 12}}, rgb(0x2A2438));
            b.ellipse(75, 6, 3.4f, 3, rgb(0xF4F0E4));
            b.rect(73, 5, 1, 2, INK);
            b.rect(76, 5, 1, 2, INK);
            b.outline(INK);
            // the part below the water line
            for (int32_t y = 92; y < b.h; y++)
                for (int32_t x = 0; x < b.w; x++)
                    if (b.get(x, y) >> 24)
                        b.px[size_t(x + y * b.w)] = withAlpha(mix(b.get(x, y), rgb(0x1A4A66), 0.6f), uint32_t(std::max(0, 220 - (y - 92) * 9)));
            return s;
        }

        // ------------------------------------------------------------ scenery

        Sprite drawPine(int32_t variant)
        {
            Sprite s{Bitmap(48, 78), 24, 73};
            Bitmap& b = s.image;
            const Colour green = mix(rgb(0x2C6A48), rgb(0x3C7A3E), float(variant) / 3);
            const float tall = 60 + float(variant) * 3;
            b.line(24, 74, 24, 56, 5, rgb(0x5A3A28));
            for (int32_t tier = 0; tier < 5; tier++)
            {
                float t = float(tier) / 5;
                float base = 66 - t * tall * 0.75f, half = 20 * (1 - t * 0.78f), top = base - 21 + t * 3;
                std::vector<std::pair<float, float>> shape = {{24, top}};
                for (int32_t i = 0; i <= 6; i++)
                    shape.push_back({24 + half - half * 2 * float(i) / 6, base + (i % 2 ? -2.5f : 2.0f)});
                b.poly(shape, scale(green, 0.72f + t * 0.35f));
                b.poly({{24, top + 1}, {24 - half * 0.85f, base - 1}, {24 - half * 0.2f, base - 5}}, scale(green, 0.95f + t * 0.4f));
            }
            b.outline(rgb(0x14251F));
            return s;
        }

        Sprite drawBirch(int32_t variant)
        {
            Sprite s{Bitmap(48, 72), 24, 67};
            Bitmap& b = s.image;
            const Colour leaf = variant ? rgb(0x8AA83C) : rgb(0x6FA046);
            b.line(24, 68, 23, 22, 4.4f, rgb(0xE8E4DA));
            b.line(25.5f, 68, 24.5f, 22, 1.2f, rgb(0xB8B4B0));
            for (int32_t i = 0; i < 6; i++)
                b.rect(22 + i % 2 * 2, 62 - i * 6, 2 + i % 2, 1, rgb(0x3A3438));
            b.ball(17, 32, 10, 9, scale(leaf, 0.8f));
            b.ball(32, 30, 10, 9, scale(leaf, 0.85f));
            b.ball(24, 18, 13, 12, leaf);
            b.ball(28, 26, 9, 7, scale(leaf, 1.08f));
            std::mt19937 rng(uint32_t(variant) + 5);
            for (int32_t i = 0; i < 46; i++)
            {
                int32_t x = int32_t(rng() % 34) + 7, y = int32_t(rng() % 34) + 7;
                if (b.get(x, y) >> 24)
                    b.rect(x, y, 2, 1, scale(b.get(x, y), i % 2 ? 1.18f : 0.85f));
            }
            b.outline(rgb(0x22301C));
            return s;
        }

        Sprite drawRock(int32_t variant)
        {
            Sprite s{Bitmap(38, 32), 19, 26};
            Bitmap& b = s.image;
            const Colour c = variant ? rgb(0x8A8C94) : rgb(0x7A8088);
            b.poly({{4, 26}, {6, 14}, {14, float(variant ? 5 : 8)}, {25, 7}, {33, 16}, {34, 26}, {19, 30}}, c);
            b.poly({{6, 14}, {14, float(variant ? 5 : 8)}, {25, 7}, {17, 15}}, scale(c, 1.28f));
            b.poly({{17, 15}, {25, 7}, {33, 16}, {34, 26}, {19, 30}}, scale(c, 0.78f));
            b.ellipse(12, 12, 4, 2, rgb(0x6E8A4A)); // moss
            b.outline(rgb(0x26262E));
            return s;
        }

        /// Canvas, bag and poles as they came out of the car
        Sprite drawTentBag()
        {
            Sprite s{Bitmap(92, 70), 46, 50};
            Bitmap& b = s.image;
            const Colour cloth = rgb(0xE0672E);
            b.poly({{12, 48}, {34, 36}, {76, 40}, {80, 48}, {48, 60}}, scale(cloth, 0.75f));
            b.poly({{16, 47}, {36, 38}, {60, 42}, {46, 55}}, cloth);
            b.line(30, 45, 58, 52, 1.2f, scale(cloth, 0.6f));
            b.line(44, 40, 70, 46, 1.2f, scale(cloth, 0.6f));
            b.line(18, 60, 50, 66, 1.6f, rgb(0xC0C8D4));
            b.line(24, 57, 56, 64, 1.6f, rgb(0xC0C8D4));
            b.ball(68, 56, 8, 5, rgb(0x4A6A9A));
            b.line(64, 52, 64, 60, 1.4f, rgb(0xF6E2B0));
            b.outline(INK);
            return s;
        }

        Sprite drawTent(bool broken, float lower = 0)
        {
            Sprite s{Bitmap(92, 70), 46, 50};
            Bitmap& b = s.image;
            const Colour cloth = rgb(0xE0672E), shade = rgb(0xA8422A), inside = rgb(0x3A2030);
            const float top = (broken ? 26.0f : 8.0f) + lower;
            b.line(46, 60, 88, 52, 1, rgb(0xD8D0C0));
            b.line(8, 46, 2, 54, 1, rgb(0xD8D0C0));
            b.poly({{8, 46}, {30, top}, {66, top - 3}, {84, 40}, {46, 62}}, shade);
            b.poly({{8, 46}, {30, top}, {46, 62}}, cloth);
            b.poly({{30, top}, {66, top - 3}, {84, 40}, {46, 62}}, shade);
            for (int32_t i = 1; i < 4; i++) // stripes along the long side
            {
                float t = float(i) / 4;
                b.line(30 + 36 * t, top - 3 * t, 46 + 38 * t, 62 - 22 * t, 1.6f, scale(shade, 1.22f));
            }
            b.poly({{20, 53}, {29, top + 12}, {36, 58}}, inside);
            b.poly({{29, top + 12}, {36, 58}, {40, 59}}, scale(cloth, 1.2f));
            b.line(30, top, 66, top - 3, 2, rgb(0xF6E2B0));
            if (broken)
            {
                b.poly({{52, 34}, {60, 30}, {66, 38}, {57, 44}}, inside);
                b.rect(68, 34, 7, 6, rgb(0x5A7AB0)); // a patch
            }
            else
            {
                b.line(30, top, 30, 1 + lower, 1.4f, rgb(0x8A5A34));
                if (lower <= 0)
                    b.poly({{30, 1}, {40, 3.5f}, {30, 7}}, rgb(0xF6E2B0));
            }
            b.outline(INK);
            return s;
        }

        Sprite drawCooler(bool open)
        {
            Sprite s{Bitmap(32, 30), 16, 24};
            Bitmap& b = s.image;
            const Colour blue = rgb(0x3A8AC8), white = rgb(0xF0F2F4);
            b.poly({{4, 14}, {16, 20}, {16, 28}, {4, 22}}, blue);
            b.poly({{16, 20}, {28, 14}, {28, 22}, {16, 28}}, scale(blue, 0.72f));
            if (open)
            {
                b.poly({{4, 14}, {16, 8}, {28, 14}, {16, 20}}, rgb(0x24344A));
                b.poly({{4, 14}, {16, 8}, {15, 1}, {3, 6}}, white);
            }
            else
            {
                b.poly({{3, 13}, {16, 7}, {29, 13}, {16, 20}}, white);
                b.poly({{3, 13}, {16, 20}, {16, 22}, {3, 15}}, scale(white, 0.86f));
                b.poly({{16, 20}, {29, 13}, {29, 15}, {16, 22}}, scale(white, 0.7f));
                b.line(10, 12, 20, 9, 1.4f, rgb(0xD84A3A));
            }
            b.outline(INK);
            return s;
        }

        Sprite drawBush(bool picked)
        {
            Sprite s{Bitmap(32, 26), 16, 21};
            Bitmap& b = s.image;
            const Colour green = rgb(0x3E7A3A);
            b.ball(10, 15, 7.5f, 6.5f, scale(green, 0.85f));
            b.ball(22, 15, 7.5f, 6.5f, scale(green, 0.8f));
            b.ball(16, 11, 9, 8, green);
            b.outline(rgb(0x142A18));
            if (!picked)
            {
                for (auto p : {std::pair<int32_t, int32_t>{8, 13}, {13, 8}, {18, 12}, {23, 14}, {14, 16}, {20, 6}, {10, 18}, {19, 18}})
                {
                    b.rect(p.first, p.second, 3, 3, rgb(0x3C48C8));
                    b.put(p.first, p.second, rgb(0xB8C8FF));
                }
            }
            return s;
        }

        Sprite drawMushrooms()
        {
            Sprite s{Bitmap(28, 22), 14, 17};
            Bitmap& b = s.image;
            for (auto p : {std::pair<float, float>{8, 12}, {19, 11}, {14, 15}})
            {
                b.line(p.first, p.second, p.first, p.second + 4, 3, rgb(0xF2E2C0));
                b.ball(p.first, p.second - 1, 5, 3.4f, rgb(0xEFA62E)); // chanterelles
            }
            b.outline(INK);
            return s;
        }

        Bitmap icon(const std::function<void(Bitmap&)>& draw)
        {
            Bitmap b(16, 16);
            draw(b);
            b.outline(INK);
            return b;
        }

        Bitmap drawBoonIcon(BoonId id)
        {
            const Colour wood = rgb(0x9A6A3C), cream = rgb(0xF4E6D0), red = rgb(0xD8483A), steel = rgb(0xC0C8D4);
            Bitmap b(28, 28);
            switch (id)
            {
                case BoonId::DrySocks:
                    for (float x : {5.0f, 14.0f})
                    {
                        b.line(x + 2, 5, x + 2, 17, 6, cream);
                        b.line(x + 2, 19, x + 7, 21, 6, cream);
                        b.rect(int32_t(x) - 1, 6, 6, 2, red);
                    }
                    break;
                case BoonId::LongMatches:
                    for (int32_t i = 0; i < 3; i++)
                    {
                        b.line(6.0f + float(i) * 6, 25, 10.0f + float(i) * 5, 8, 2, rgb(0xE8C890));
                        b.ball(10.0f + float(i) * 5, 6, 2.6f, 3, red);
                    }
                    break;
                case BoonId::Marshmallows:
                    b.line(4, 25, 24, 4, 2, wood);
                    b.ball(12, 16, 5, 4.6f, cream);
                    b.ball(19, 9, 5, 4.6f, rgb(0xE8C090));
                    break;
                case BoonId::BugSpray:
                    b.rect(8, 10, 11, 15, rgb(0x4AA85A));
                    b.rect(8, 15, 11, 4, cream);
                    b.rect(11, 5, 5, 5, steel);
                    for (int32_t i = 0; i < 4; i++)
                        b.rect(19 + i * 2, 4 + (i % 3) * 2, 2, 2, rgb(0xD8F8FF));
                    break;
                case BoonId::BearBell:
                    b.ball(14, 13, 8, 8.5f, rgb(0xEBC04A));
                    b.rect(5, 18, 19, 3, rgb(0xC89A34));
                    b.ball(14, 23, 2.4f, 2.4f, rgb(0x8A6A24));
                    b.ring(14, 4, 3, 3, rgb(0xC89A34));
                    break;
                case BoonId::TrailMix:
                    b.poly({{6, 7}, {22, 7}, {24, 25}, {4, 25}}, rgb(0xC87A3A));
                    b.rect(6, 5, 16, 3, cream);
                    for (auto p : {std::pair<float, float>{10, 14}, {17, 13}, {13, 19}, {19, 20}, {8, 21}})
                        b.ball(p.first, p.second, 2.2f, 2, p.first > 12 ? rgb(0x5A3420) : rgb(0xF2CE7A));
                    break;
                case BoonId::SharpSticks:
                    b.line(5, 24, 20, 7, 3, wood);
                    b.line(23, 24, 9, 7, 3, scale(wood, 0.8f));
                    b.poly({{18, 7}, {22, 9}, {25, 2}}, cream);
                    b.poly({{11, 7}, {7, 9}, {4, 2}}, cream);
                    break;
                case BoonId::SleepingBags:
                    b.ball(14, 16, 11, 7.5f, rgb(0x4A6AC0));
                    b.ring(8, 16, 5, 7, rgb(0x2C4080));
                    b.ellipse(8, 16, 2.4f, 3.6f, cream);
                    b.rect(17, 9, 2, 15, red);
                    break;
                case BoonId::BigCooler:
                    b.rect(4, 11, 20, 14, rgb(0x3A8AC8));
                    b.rect(3, 7, 22, 5, cream);
                    b.rect(10, 16, 8, 3, rgb(0x24608C));
                    break;
                case BoonId::DuctTape:
                    b.ball(14, 14, 10, 10, steel);
                    b.ellipse(14, 14, 5, 5, rgb(0xB0884A));
                    b.ellipse(14, 14, 3.6f, 3.6f, 0x01000000);
                    b.rect(20, 18, 6, 6, scale(steel, 0.8f));
                    break;
                case BoonId::HeadTorches:
                    b.poly({{13, 14}, {26, 4}, {26, 24}}, rgb(0xFFF2A0, 160));
                    b.ring(9, 14, 7, 9, rgb(0x3A3A48));
                    b.ball(12, 14, 4, 4, steel);
                    b.ellipse(14, 14, 2, 2.6f, rgb(0xFFF2A0));
                    break;
                case BoonId::GhostStories:
                    b.ball(14, 12, 8, 8, rgb(0xD0FFF2));
                    b.poly({{6, 12}, {22, 12}, {22, 25}, {18, 21}, {14, 25}, {10, 21}, {6, 25}}, rgb(0xD0FFF2));
                    b.rect(10, 10, 3, 4, INK);
                    b.rect(16, 10, 3, 4, INK);
                    break;
                case BoonId::SecondBreakfast:
                    b.ellipse(14, 18, 11, 6, cream);
                    b.ellipse(12, 16.5f, 6, 3.6f, rgb(0xFFFFFF));
                    b.ball(12, 15.5f, 3, 2.6f, rgb(0xF8B830));
                    b.line(17, 19, 22, 15, 3, rgb(0xB84A3A));
                    break;
                case BoonId::FishingLicence:
                    b.poly({{3, 9}, {10, 14}, {3, 20}}, rgb(0x5AA8C8));
                    b.ball(15, 14, 9, 5.5f, rgb(0x6AC0E0));
                    b.rect(19, 12, 2, 2, INK);
                    b.line(12, 11, 14, 17, 1.4f, rgb(0x3A7A9A));
                    break;
                case BoonId::Count:
                    break;
            }
            b.outline(INK);
            return b;
        }
    }

    Art::Art()
    {
        for (int32_t i = 0; i < int32_t(HeroId::Count); i++)
        {
            HeroId id = HeroId(i);
            for (int32_t back = 0; back < 2; back++)
                for (int32_t f = 0; f < HeroFrames; f++)
                {
                    heroes[i][back][f] = drawHero(id, f, back != 0);
                    loaded[i][back][f] = drawHero(id, f, back != 0, true);
                }
            fallen[i] = {heroes[i][0][Idle].image.rotated(), 21, 26};
            portraits[i] = drawPortrait(id);
            faces[i] = Bitmap(PORTRAIT / 2, PORTRAIT / 2);
            for (int32_t y = 0; y < PORTRAIT / 2; y++)
                for (int32_t x = 0; x < PORTRAIT / 2; x++)
                {
                    const Bitmap& p = portraits[i];
                    Colour top = mix(p.get(x * 2, y * 2), p.get(x * 2 + 1, y * 2), 0.5f), low = mix(p.get(x * 2, y * 2 + 1), p.get(x * 2 + 1, y * 2 + 1), 0.5f);
                    faces[i].put(x, y, mix(top, low, 0.5f));
                }
        }

        auto add = [&](EnemyId id, int32_t frames, const std::function<Sprite(int32_t)>& draw) {
            for (int32_t f = 0; f < frames; f++)
                enemies[size_t(id)].push_back(draw(f));
        };
        add(EnemyId::Mosquito, 3, [](int32_t f) { return drawMosquito(f); });
        add(EnemyId::Raccoon, 3, [](int32_t f) { return drawRaccoon(f, f == 2); });
        add(EnemyId::Gull, 3, [](int32_t f) { return drawGull(f, f == 2); });
        add(EnemyId::Pike, 3, [](int32_t f) { return drawPike(f, f == 2); });
        add(EnemyId::Bear, 3, [](int32_t f) { return drawBear(f, f == 2, false); });
        add(EnemyId::BearCaptain, 3, [](int32_t f) { return drawBear(f, f == 2, true); });
        add(EnemyId::GhostPirate, 3, [](int32_t f) { return drawGhost(f, f == 2, false); });
        add(EnemyId::GhostGunner, 3, [](int32_t f) { return drawGhost(f, f == 2, true); });
        add(EnemyId::Tentacle, 7, [](int32_t f) { return drawTentacle(f); });
        add(EnemyId::Kraken, 3, [](int32_t f) { return drawKraken(f); });

        for (int32_t i = 0; i < 4; i++)
            pines.push_back(drawPine(i));
        for (int32_t i = 0; i < 2; i++)
        {
            birches.push_back(drawBirch(i));
            rocks.push_back(drawRock(i));
        }

        auto small = [](int32_t w, int32_t h, int32_t fx, int32_t fy, const std::function<void(Bitmap&)>& draw, bool outlined = true) {
            Sprite s{Bitmap(w, h), fx, fy};
            draw(s.image);
            if (outlined)
                s.image.outline(INK);
            return s;
        };
        stump = small(26, 20, 13, 14, [](Bitmap& b) {
            b.ball(13, 13, 9, 5, rgb(0x6A4630));
            b.rect(4, 8, 18, 5, rgb(0x6A4630));
            b.ellipse(13, 8, 9, 4, rgb(0xC89A68));
            b.ring(13, 8, 5, 2.2f, rgb(0x9A7044));
        });
        reeds = small(
            24,
            30,
            12,
            26,
            [](Bitmap& b) {
                for (int32_t i = 0; i < 6; i++)
                {
                    float x = 4 + float(i) * 3, lean = float(i % 3) - 1;
                    b.line(x, 27, x + lean * 2, 9.0f + float(i % 2) * 5, 1.4f, i % 2 ? rgb(0x6A8A3A) : rgb(0x86A04A));
                    if (i % 2 == 0)
                        b.line(x + lean * 1.8f, 7, x + lean * 1.8f, 13, 2.6f, rgb(0x6A4028));
                }
            },
            false);
        for (int32_t v = 0; v < 2; v++)
        {
            flowers[v] = small(
                18,
                12,
                9,
                8,
                [v](Bitmap& b) {
                    for (int32_t i = 0; i < 4; i++)
                    {
                        int32_t x = 2 + i * 4, y = 3 + (i * 5 + v * 2) % 5;
                        b.rect(x, y + 1, 1, 3, rgb(0x4A7A3A));
                        b.rect(x - 1, y - 1, 3, 2, v ? rgb(0xF0F0F8) : rgb(0xE8A0D0));
                        b.put(x, y - 1, rgb(0xFFE070));
                    }
                },
                false);
        }
        tent = drawTent(false);
        tentBroken = drawTent(true);
        tentStages[0] = drawTentBag();
        tentStages[1] = drawTent(false, 24);
        tentStages[2] = drawTent(false, 11);
        cooler = drawCooler(false);
        coolerOpen = drawCooler(true);
        berries = drawBush(false);
        berriesPicked = drawBush(true);
        mushrooms = drawMushrooms();
        fireLogs = small(32, 20, 16, 12, [](Bitmap& b) {
            for (int32_t i = 0; i < 9; i++)
            {
                float a = float(i) * 0.698f;
                b.ball(16 + std::cos(a) * 12, 12 + std::sin(a) * 5.5f, 2.8f, 2.4f, i % 2 ? rgb(0x8A8C94) : rgb(0x74767E));
            }
            b.line(9, 14, 22, 8, 3.4f, rgb(0x5A3A28));
            b.line(10, 8, 23, 14, 3.4f, rgb(0x7A5034));
        });
        fence = small(34, 34, 17, 26, [](Bitmap& b) {
            for (int32_t i = 0; i < 4; i++)
            {
                float x = 5 + float(i) * 8;
                b.line(x, 30 - float(i % 2) * 2, x, 9 + float(i % 2) * 2, 5, i % 2 ? rgb(0x7A5034) : rgb(0x8E6040));
                b.poly({{x - 2.6f, 10.0f + float(i % 2) * 2}, {x + 2.6f, 10.0f + float(i % 2) * 2}, {x, 4}}, rgb(0xD8B07A));
            }
            b.line(3, 21, 31, 19, 3, rgb(0x5E3E2A));
        });
        packs = small(52, 32, 26, 24, [](Bitmap& b) {
            drawPack(b, 12, 18, rgb(0x7A5A3C), false);
            drawPack(b, 40, 18, rgb(0x4A6A9A), false);
            drawPack(b, 26, 22, rgb(0xC0503A), false);
        });
        // The hole, from "about here" to a proper little house
        auto spade = [](Bitmap& b, float x, float y) {
            b.line(x, y, x + 3, y - 18, 2, rgb(0x9A7A44));
            b.line(x, y - 18, x + 6, y - 18, 2, rgb(0x9A7A44));
            b.poly({{x - 4, y - 3}, {x + 4, y - 2}, {x + 2, y + 6}, {x - 3, y + 5}}, rgb(0xB8C0CC));
        };
        latrineSpot = small(44, 36, 22, 26, [&](Bitmap& b) {
            b.line(12, 22, 30, 31, 2, rgb(0xE8E0D0));
            b.line(30, 22, 12, 31, 2, rgb(0xE8E0D0));
            spade(b, 35, 22);
        });
        latrineHole = small(48, 40, 24, 28, [&](Bitmap& b) {
            b.ball(37, 25, 8, 6, rgb(0x8A6038));
            b.ball(33, 28, 6, 4, rgb(0x9C7044));
            b.ellipse(18, 29, 14, 7, rgb(0x6A4830));
            b.ellipse(18, 30, 11, 5, rgb(0x1C1420));
            spade(b, 38, 18);
        });
        latrine = small(40, 56, 20, 47, [](Bitmap& b) {
            const Colour wood = rgb(0x9A6A40);
            b.poly({{5, 16}, {21, 21}, {21, 53}, {5, 46}}, wood);
            b.poly({{21, 21}, {35, 15}, {35, 46}, {21, 53}}, scale(wood, 0.72f));
            b.poly({{2, 16}, {18, 5}, {38, 13}, {21, 23}}, rgb(0x6A4830));
            b.poly({{8, 23}, {18, 26}, {18, 50}, {8, 46}}, scale(wood, 1.25f));
            b.ellipse(13, 31, 2.6f, 3, INK); // the moon in the door
            b.ellipse(14, 30, 1.8f, 2.2f, scale(wood, 1.25f));
            b.rect(16, 38, 2, 2, rgb(0xFFD166));
        });
        pot = small(34, 36, 17, 32, [](Bitmap& b) {
            b.line(4, 34, 17, 3, 2, rgb(0x7A5034));
            b.line(30, 34, 17, 3, 2, rgb(0x8E6040));
            b.line(17, 3, 17, 14, 1, rgb(0xC0C8D4));
            b.ball(17, 19, 7.5f, 6, rgb(0x5A6070));
            b.ellipse(17, 15, 6.5f, 2.2f, rgb(0xE0904A));
        });
        citronella = small(18, 38, 9, 34, [](Bitmap& b) {
            b.line(9, 35, 9, 14, 2.4f, rgb(0x9A7A44));
            b.poly({{4, 8}, {14, 8}, {12, 15}, {6, 15}}, rgb(0x4AA878));
            b.ball(9, 5, 2.6f, 4, rgb(0xFFD23A));
        });
        cans = small(34, 24, 17, 18, [](Bitmap& b) {
            b.line(3, 20, 3, 6, 2.4f, rgb(0x7A5034));
            b.line(31, 20, 31, 6, 2.4f, rgb(0x7A5034));
            b.line(3, 8, 17, 11, 1, rgb(0xE8E0D0));
            b.line(17, 11, 31, 8, 1, rgb(0xE8E0D0));
            for (int32_t i = 0; i < 3; i++)
            {
                b.rect(8 + i * 7, 11, 5, 7, i == 1 ? rgb(0xC85040) : rgb(0xB8C0CC));
                b.rect(8 + i * 7, 13, 5, 2, rgb(0xF0F0F0));
            }
        });
        fort = small(64, 50, 32, 38, [](Bitmap& b) {
            b.poly({{4, 36}, {28, 6}, {60, 32}, {32, 46}}, rgb(0x3C70B0));
            b.poly({{28, 6}, {60, 32}, {32, 46}}, rgb(0x2C5288));
            b.poly({{18, 40}, {27, 18}, {30, 44}}, rgb(0x1C2030));
            b.line(28, 2, 31, 46, 2.4f, rgb(0x8A5A34)); // a stick. Not a pole.
            b.line(23, 9, 37, 11, 2, rgb(0xC0C8D4));
            b.rect(42, 26, 6, 5, rgb(0xE0B040));
        });
        foodDrop = small(20, 18, 10, 14, [](Bitmap& b) {
            b.ball(8, 8, 5.5f, 4.6f, rgb(0xC0683A));
            b.line(12, 11, 16, 14, 2.4f, rgb(0xF4E6D0));
            b.ball(17, 15, 1.8f, 1.8f, rgb(0xF4E6D0));
        });
        ship = small(110, 92, 55, 78, [](Bitmap& b) {
            const Colour hull = rgb(0x2A5A64), sail = rgb(0x8AD8C8);
            b.poly({{6, 56}, {104, 52}, {92, 80}, {20, 82}}, hull);
            b.poly({{84, 53}, {106, 40}, {104, 56}}, hull);
            b.line(8, 62, 98, 60, 2, rgb(0x5AA8A0));
            for (int32_t i = 0; i < 5; i++)
                b.ellipse(26 + float(i) * 14, 69, 2.6f, 2.6f, rgb(0xFFD27A));
            for (int32_t i = 0; i < 3; i++)
            {
                float x = 28 + float(i) * 25, top = i == 1 ? 4.0f : 12.0f;
                b.line(x, 56, x, top, 2.4f, hull);
                b.poly({{x - 12, top + 6}, {x + 12, top + 6}, {x + 14, 44}, {x + 4, 40}, {x - 6, 46}, {x - 14, 42}}, scale(sail, i == 1 ? 1.0f : 0.8f));
            }
            b.ellipse(53, 22, 5, 4.6f, rgb(0x1C3A44));
            b.rect(50, 21, 2, 2, sail);
            b.rect(54, 21, 2, 2, sail);
        });

        foodIcon = icon([](Bitmap& b) {
            b.ball(6, 6, 4.6f, 4.2f, rgb(0xC0683A));
            b.line(9, 9, 12, 12, 2.4f, rgb(0xF4E6D0));
            b.ball(13, 13, 1.8f, 1.8f, rgb(0xF4E6D0));
        });
        sunIcon = icon([](Bitmap& b) {
            for (int32_t i = 0; i < 8; i++)
            {
                float a = float(i) * 0.785f;
                b.line(8, 8, 8 + std::cos(a) * 6.4f, 8 + std::sin(a) * 6.4f, 1.4f, rgb(0xFFB030));
            }
            b.ball(8, 8, 4, 4, rgb(0xFFD850));
        });
        moonIcon = icon([](Bitmap& b) {
            b.ball(8, 8, 6, 6, rgb(0xE8ECFF));
            for (int32_t y = 0; y < 16; y++)
                for (int32_t x = 0; x < 16; x++)
                    if ((x - 11) * (x - 11) + (y - 6) * (y - 6) < 24)
                        b.px[size_t(x + y * 16)] = 0;
        });
        rainIcon = icon([](Bitmap& b) {
            b.ball(6, 6, 4, 3.4f, rgb(0xB8C4D8));
            b.ball(10, 5.5f, 4, 4, rgb(0xCCD6E6));
            for (int32_t i = 0; i < 3; i++)
                b.line(4.0f + float(i) * 4, 10.5f, 3.0f + float(i) * 4, 14, 1.4f, rgb(0x5AB0F0));
        });
        for (int32_t i = 0; i < int32_t(BoonId::Count); i++)
            boonIcons[i] = drawBoonIcon(BoonId(i));
    }

    // ---------------------------------------------------------------- the ground

    namespace
    {
        uint32_t hash(int32_t x, int32_t y)
        {
            uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u;
            h = (h ^ (h >> 13)) * 1274126177u;
            return h ^ (h >> 16);
        }

        float smoothNoise(float x, float y)
        {
            int32_t ix = int32_t(std::floor(x)), iy = int32_t(std::floor(y));
            float fx = x - float(ix), fy = y - float(iy);
            fx = fx * fx * (3 - 2 * fx);
            fy = fy * fy * (3 - 2 * fy);
            auto at = [&](int32_t ox, int32_t oy) { return float(hash(ix + ox, iy + oy) & 1023) / 1023.0f; };
            float top = at(0, 0) * (1 - fx) + at(1, 0) * fx, bottom = at(0, 1) * (1 - fx) + at(1, 1) * fx;
            return top * (1 - fy) + bottom * fy;
        }
    }

    GroundPicture::GroundPicture(const Map& map) : image(WIDTH, HEIGHT, rgb(0x0C1414)), water(size_t(WIDTH * HEIGHT), 0), glint(size_t(WIDTH * HEIGHT), 0)
    {
        struct Tone
        {
            Colour a, b;
        };
        const bool marsh = map.biome == BiomeId::ReedyMarsh, rocky = map.biome == BiomeId::GullRocks, wreck = map.biome == BiomeId::WreckCove;
        const Tone grass = marsh ? Tone{rgb(0x5E7E3C), rgb(0x4A6E3A)} : rocky ? Tone{rgb(0x84965A), rgb(0x6E844E)} : Tone{rgb(0x74A048), rgb(0x5C8A40)};
        const Tone tones[] = {
            grass,
            {scale(grass.b, 0.82f), scale(grass.b, 0.64f)},
            {rgb(0xB08A5C), rgb(0x967046)},
            rocky ? Tone{rgb(0xC0B8A4), rgb(0xA49C8C)} : Tone{rgb(0xE2C88C), rgb(0xCDAE72)},
            wreck ? Tone{rgb(0x4A9A98), rgb(0x3C8688)} : Tone{rgb(0x58B0B8), rgb(0x469CAC)},
            wreck ? Tone{rgb(0x1E5664), rgb(0x1A4A5A)} : Tone{rgb(0x2A7A98), rgb(0x236A8A)},
        };

        for (int32_t py = 0; py < HEIGHT; py++)
        {
            for (int32_t px = 0; px < WIDTH; px++)
            {
                float sx = (float(px) + 0.5f - float(WIDTH) / 2) / (TILE_W / 2), sy = (float(py) + 0.5f) / (TILE_H / 2);
                float tx = (sx + sy) / 2, ty = (sy - sx) / 2;
                if (tx < 0 || ty < 0 || tx >= float(Map::SIZE) || ty >= float(Map::SIZE))
                    continue;

                // Wobble the lookup so that borders between tiles are not straight
                float wx = tx + (smoothNoise(tx * 2.3f, ty * 2.3f) - 0.5f) * 0.9f + (float(hash(px, py) & 7) / 7 - 0.5f) * 0.12f;
                float wy = ty + (smoothNoise(tx * 2.3f + 40, ty * 2.3f + 17) - 0.5f) * 0.9f;
                Misc::Point p(std::clamp(int32_t(wx), 0, Map::SIZE - 1), std::clamp(int32_t(wy), 0, Map::SIZE - 1));
                Ground g = map.ground(p);
                const Tone& tone = tones[size_t(g)];

                float patch = smoothNoise(tx * 0.9f + 9, ty * 0.9f + 3) * 0.7f + smoothNoise(tx * 3.1f, ty * 3.1f) * 0.3f;
                float dither = float((px + py * 2) % 4) * 0.05f;
                Colour c = patch + dither > 0.55f ? tone.a : tone.b;

                uint32_t speck = hash(px / 2, py);
                size_t at = size_t(px + py * WIDTH);
                if (g == Ground::Grass || g == Ground::Forest)
                {
                    if (speck % 23 == 0)
                        c = scale(c, 1.16f);
                    else if (speck % 29 == 0)
                        c = scale(c, 0.84f);
                }
                else if (g == Ground::Path || g == Ground::Sand)
                {
                    if (hash(px, py) % 37 == 0)
                        c = scale(c, 0.82f);
                }
                else
                {
                    water[at] = g == Ground::Deep ? 2 : 1;
                    glint[at] = uint8_t(hash(px / 5 + py * 3, py / 1) & 255);
                }

                // Darkness closes in at the edge of the map
                float edge = std::min({tx, ty, float(Map::SIZE) - tx, float(Map::SIZE) - ty});
                if (edge < 4)
                    c = mix(rgb(0x0C1414), c, edge / 4);
                image.px[at] = c;
            }
        }

        // Foam where water meets land
        for (int32_t y = 2; y < HEIGHT - 2; y++)
            for (int32_t x = 2; x < WIDTH - 2; x++)
            {
                size_t at = size_t(x + y * WIDTH);
                if (water[at] == 1 && (!water[at - 2] || !water[at + 2] || !water[at - WIDTH] || !water[at + WIDTH]))
                    water[at] = 3;
            }
    }
}
