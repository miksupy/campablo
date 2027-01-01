#include "client.h"
#include <algorithm>
#include <cmath>

/// Drawing the world: ground, things sorted by depth, then light and weather on top.
namespace Camp
{
    namespace
    {
        constexpr int32_t LW = Client::WIDTH / 4 + 1, LH = Client::HEIGHT / 4 + 1;

        struct Thing
        {
            enum Kind
            {
                Tree,
                HeroThing,
                EnemyThing,
                FireThing,
                StructureThing,
                FortThing,
                SpotThing,
                PickupThing,
                TentThing,
                LatrineThing,
                PotThing,
                PacksThing
            } kind;
            float depth;
            size_t index;
            Misc::Point tile;
        };

        uint32_t scatter(Misc::Point p) { return (uint32_t(p.x) * 73856093u) ^ (uint32_t(p.y) * 19349663u); }
    }

    void Client::drawWorld()
    {
        if (mShake > 0)
        {
            float s = mShake * 0.5f;
            mCamX += (float(mRng() % 100) / 50 - 1) * s;
            mCamY += (float(mRng() % 100) / 50 - 1) * s;
        }
        drawGroundLayer();
        drawThings();
        light();
        drawAmbience();
        drawRain();
    }

    void Client::drawGroundLayer()
    {
        const int32_t left = int32_t(std::floor(mCamX)) - WIDTH / 2 + GroundPicture::WIDTH / 2, top = int32_t(std::floor(mCamY)) - HEIGHT / 2;
        const bool cursed = mGame->phase == Phase::Night && mGame->day >= 4;
        const uint32_t tick = uint32_t(mClock * 26);
        const Colour foam = rgb(0xE0F4F0), shine = cursed ? rgb(0x8AFFD0) : rgb(0xBFEAF2);
        for (int32_t y = 0; y < HEIGHT; y++)
        {
            int32_t gy = top + y;
            Colour* out = &mScreen.px[size_t(y * WIDTH)];
            for (int32_t x = 0; x < WIDTH; x++)
            {
                int32_t gx = left + x;
                if (gx < 0 || gy < 0 || gx >= GroundPicture::WIDTH || gy >= GroundPicture::HEIGHT)
                {
                    out[x] = rgb(0x0C1414);
                    continue;
                }
                size_t at = size_t(gx + gy * GroundPicture::WIDTH);
                Colour c = mGround->image.px[at];
                uint8_t w = mGround->water[at];
                if (w == 3)
                    c = mix(c, foam, 0.45f + 0.3f * float(((tick / 8 + uint32_t(gx / 7 + gy / 3)) & 3)) / 3);
                else if (w)
                {
                    uint32_t v = (mGround->glint[at] + tick) & 255;
                    if (v < 9)
                        c = mix(c, shine, w == 2 ? 0.35f : 0.5f);
                }
                out[x] = c;
            }
        }
    }

    void Client::drawThings()
    {
        Game& g = *mGame;
        const Map& map = *g.map;
        const bool night = g.phase == Phase::Night;

        // On the ground: build area, warnings, rings
        auto diamond = [&](Misc::Point t, Colour c) {
            auto p = toScreen({float(t.x), float(t.y)});
            for (int32_t y = 0; y < 16; y++)
            {
                int32_t half = (y < 8 ? y + 1 : 16 - y) * 2;
                mScreen.rect(p.first - half, p.second + y, half * 2, 1, c);
            }
        };
        if (mCamping)
        {
            // Only around the party, the rest is out of reach anyway
            Misc::Point around = g.heroes[0].pos.tile();
            for (int32_t y = -12; y <= 12; y++)
                for (int32_t x = -12; x <= 12; x++)
                {
                    Misc::Point t = around + Misc::Point(x, y);
                    if (g.canMakeCamp(t))
                        diamond(t, rgb(0xFFF1A0, (x + y) & 1 ? 70 : 95));
                }
            Misc::Point t = campTile();
            const bool ok = g.canMakeCamp(t);
            for (int32_t y = -1; y <= 1; y++)
                for (int32_t x = -1; x <= 1; x++)
                    diamond(t + Misc::Point(x, y), ok ? rgb(0x8CE07A, 130) : rgb(0xFF5A4A, 90));
        }
        if (mPlacing >= 0)
        {
            for (int32_t y = -8; y <= 8; y++)
                for (int32_t x = -8; x <= 8; x++)
                {
                    Misc::Point t = map.camp + Misc::Point(x, y);
                    if (g.canBuild(BuildId(mPlacing), t))
                        diamond(t, rgb((x + y) & 1 ? 0xFFF1A0 : 0xFFE27A, 34));
                }
            Misc::Point t = toWorld(mInput.mouseX, mInput.mouseY).tile();
            diamond(t, g.canBuild(BuildId(mPlacing), t) ? rgb(0x8CE07A, 170) : rgb(0xFF5A4A, 130));
        }

        auto groundRing = [&](Vec pos, float radius, Colour c) {
            auto p = toScreen(pos);
            mScreen.ring(float(p.first), float(p.second), radius * 22.6f, radius * 11.3f, c);
        };
        if (std::any_of(g.heroes.begin(), g.heroes.end(), [](const Hero& h) { return h.job == JobId::Fence; }))
            for (const auto& t : g.fencePlan)
                if (std::none_of(g.structures.begin(), g.structures.end(), [&](const Structure& s) { return s.tile == t; }))
                    diamond(t, rgb(0xD8B07A, 60));
        for (const auto& z : g.hazards)
        {
            auto p = toScreen(z.pos);
            float t = 1 - z.delay / z.total;
            Colour c = z.ink ? rgb(0x7A3AB8, 120) : rgb(0xFF4A3A, 105);
            mScreen.ellipse(float(p.first), float(p.second), z.radius * 22.6f * t + 1, z.radius * 11.3f * t + 1, c);
            groundRing(z.pos, z.radius, withAlpha(c, 255));
        }
        for (const auto& e : g.enemies)
        {
            if (e.type != EnemyId::BearCaptain || e.charge <= 0.9f)
                continue;
            // Where he is about to run
            auto a = toScreen(e.pos), b = toScreen(e.pos + e.chargeDir * 8.5f);
            bool blink = std::fmod(mClock, 0.2f) < 0.1f;
            mScreen.line(float(a.first), float(a.second), float(b.first), float(b.second), 26, rgb(0xFF4A3A, blink ? 110 : 70));
        }
        if (g.bearings > 0)
            for (const auto& h : g.heroes)
                groundRing(h.pos, 0.55f, rgb(0x6CC4F5, 200));
        for (int32_t i : selected())
        {
            const Hero& h = g.heroes[size_t(i)];
            if (!h.down)
                groundRing(h.pos, 0.45f, rgb(0xFFE27A, 170));
        }
        if (mMarkerTime > 0)
            groundRing(mMarker, 0.25f + mMarkerTime * 0.5f, rgb(0xFFF1D6, uint32_t(mMarkerTime * 2 * 255)));

        const Enemy* hovered = mTaken ? nullptr : enemyUnderMouse();
        if (hovered)
            groundRing(hovered->pos, def(hovered->type).radius + 0.3f, rgb(0xFF6B5E, 230));

        // Everything that stands, from the back to the front
        std::vector<Thing> things;
        Vec corner = toWorld(WIDTH / 2, HEIGHT / 2);
        for (int32_t y = int32_t(corner.y) - 24; y <= int32_t(corner.y) + 26; y++)
        {
            for (int32_t x = int32_t(corner.x) - 24; x <= int32_t(corner.x) + 26; x++)
            {
                Misc::Point p(x, y);
                if (map.prop(p) == Prop::None)
                    continue;
                auto s = toScreen(Vec::centreOf(p));
                if (s.first > -30 && s.first < WIDTH + 30 && s.second > -8 && s.second < HEIGHT + 80)
                    things.push_back({Thing::Tree, float(x + y) + 1, 0, p});
            }
        }
        auto add = [&](Thing::Kind kind, size_t index, Vec pos, float bias = 0) { things.push_back({kind, pos.x + pos.y + bias, index, pos.tile()}); };
        for (size_t i = 0; i < g.heroes.size(); i++)
            add(Thing::HeroThing, i, g.heroes[i].pos);
        for (size_t i = 0; i < g.enemies.size(); i++)
            add(Thing::EnemyThing, i, g.enemies[i].pos);
        for (size_t i = 0; i < g.fires.size(); i++)
            add(Thing::FireThing, i, g.fires[i].pos, -0.2f);
        for (size_t i = 0; i < g.structures.size(); i++)
            add(Thing::StructureThing, i, Vec::centreOf(g.structures[i].tile));
        for (size_t i = 0; i < g.forts.size(); i++)
            add(Thing::FortThing, i, g.forts[i].pos);
        for (size_t i = 0; i < map.spots.size(); i++)
            if (map.spots[i].type != SpotType::OldFire)
                add(Thing::SpotThing, i, map.spots[i].pos, -0.1f);
        for (size_t i = 0; i < g.pickups.size(); i++)
            add(Thing::PickupThing, i, g.pickups[i].pos);
        if (g.campMade)
        {
            add(Thing::TentThing, 0, g.campPos(), g.tentUp() ? 0.4f : -0.6f);
            add(Thing::PacksThing, 0, g.campPos() + Vec{1.9f, -0.9f});
            add(Thing::LatrineThing, 0, g.job(JobId::Latrine).pos, g.job(JobId::Latrine).done ? 0.0f : -0.5f);
        }
        const bool cooking = g.job(JobId::Dinner).done || g.job(JobId::Dinner).progress > 0;
        if (cooking && !g.fires.empty() && !(g.phase == Phase::Night && g.job(JobId::Dinner).done))
            add(Thing::PotThing, 0, g.fires.front().pos, 0.3f);
        std::sort(things.begin(), things.end(), [](const Thing& a, const Thing& b) {
            return a.depth != b.depth ? a.depth < b.depth : a.kind != b.kind ? a.kind < b.kind : a.index < b.index;
        });

        // Anything that covers a hero is drawn see-through
        auto covers = [&](const Sprite& s, int32_t x, int32_t y, float depth) {
            for (const auto& h : g.heroes)
            {
                auto p = toScreen(h.pos);
                if (depth > h.pos.x + h.pos.y && p.first > x - 4 && p.first < x + s.image.w + 4 && p.second - 14 > y && p.second - 20 < y + s.image.h - 8)
                    return true;
            }
            return false;
        };
        auto shadow = [&](int32_t x, int32_t y, float r) { mScreen.ellipse(float(x), float(y), r, r * 0.45f, rgb(0x0C1020, 90)); };
        auto bar = [&](int32_t x, int32_t y, int32_t w, float part, Colour c) {
            mScreen.rect(x - w / 2 - 1, y - 1, w + 2, 4, rgb(0x17132A));
            mScreen.rect(x - w / 2, y, int32_t(float(w) * std::clamp(part, 0.0f, 1.0f)), 2, c);
        };

        for (const Thing& t : things)
        {
            switch (t.kind)
            {
                case Thing::Tree: {
                    uint32_t r = scatter(t.tile);
                    const Sprite* s = nullptr;
                    float size = 0;
                    switch (map.prop(t.tile))
                    {
                        case Prop::Pine:
                            s = &mArt.pines[(r >> 4) % mArt.pines.size()];
                            size = 14;
                            break;
                        case Prop::Birch:
                            s = &mArt.birches[(r >> 4) % mArt.birches.size()];
                            size = 12;
                            break;
                        case Prop::Rock:
                            s = &mArt.rocks[(r >> 4) % mArt.rocks.size()];
                            size = 15;
                            break;
                        case Prop::Stump:
                            s = &mArt.stump;
                            size = 9;
                            break;
                        case Prop::Reeds:
                            s = &mArt.reeds;
                            break;
                        case Prop::Flowers:
                            s = &mArt.flowers[(r >> 4) % 2];
                            break;
                        case Prop::None:
                            break;
                    }
                    if (!s)
                        break;
                    auto p = toScreen(Vec::centreOf(t.tile) + Vec{float(r % 5) * 0.06f - 0.12f, float((r >> 8) % 5) * 0.06f - 0.12f});
                    if (size > 0)
                        shadow(p.first, p.second, size);
                    int32_t x = p.first - s->footX, y = p.second - s->footY;
                    mScreen.blit(s->image, x, y, (r >> 12) & 1, s->image.h > 40 && covers(*s, x, y, t.depth) ? 0.4f : 1.0f);
                    break;
                }
                case Thing::TentThing: {
                    const float pitched = g.job(JobId::Tent).progress;
                    const Sprite& s = !g.tentUp()                       ? mArt.tentStages[pitched < 0.3f ? 0 : pitched < 0.7f ? 1 : 2]
                                      : g.tentHp < g.tentMaxHp * 0.4f ? mArt.tentBroken
                                                                      : mArt.tent;
                    auto p = toScreen(g.campPos());
                    int32_t x = p.first - s.footX, y = p.second - s.footY + 8;
                    mScreen.ellipse(float(p.first), float(p.second) + 6, 42, 17, rgb(0x0C1020, 80));
                    mScreen.blit(s.image, x, y, false, covers(s, x, y, t.depth) ? 0.55f : 1.0f, mTentFlash > 0.12f ? rgb(0xFFFFFF) : 0);
                    if (night || g.tentHp < g.tentMaxHp)
                        bar(p.first, y - 6, 44, g.tentHp / g.tentMaxHp, rgb(0xE0803A));
                    if (!g.tentUp() && pitched > 0)
                        bar(p.first, y - 1, 44, pitched, rgb(0xFFD166));
                    break;
                }
                case Thing::LatrineThing: {
                    const Job& j = g.job(JobId::Latrine);
                    const Sprite& s = j.done ? mArt.latrine : j.progress > 0.12f ? mArt.latrineHole : mArt.latrineSpot;
                    auto p = toScreen(j.pos);
                    int32_t x = p.first - s.footX, y = p.second - s.footY;
                    if (j.done)
                        shadow(p.first, p.second, 16);
                    mScreen.blit(s.image, x, y, false, j.done && covers(s, x, y, t.depth) ? 0.55f : 1.0f);
                    if (!j.done && j.progress > 0)
                        bar(p.first, y - 5, 36, j.progress, rgb(0xFFD166));
                    break;
                }
                case Thing::PacksThing: {
                    auto p = toScreen(g.campPos() + Vec{1.9f, -0.9f});
                    shadow(p.first, p.second, 20);
                    mScreen.blit(mArt.packs.image, p.first - mArt.packs.footX, p.second - mArt.packs.footY);
                    break;
                }
                case Thing::PotThing: {
                    const Job& j = g.job(JobId::Dinner);
                    auto p = toScreen(g.fires.front().pos);
                    mScreen.blit(mArt.pot.image, p.first - mArt.pot.footX, p.second - mArt.pot.footY);
                    if (g.fires.front().lit)
                        for (int32_t i = 0; i < 3; i++)
                        {
                            float a = std::fmod(mClock * 0.5f + float(i) * 0.33f, 1.0f);
                            mScreen.ellipse(float(p.first) + std::sin(a * 6 + float(i) * 2) * 4, float(p.second) - 20 - a * 20, 1.5f + a * 3, 1.5f + a * 2.5f, rgb(0xF4F0E8, uint32_t(130 * (1 - a))));
                        }
                    if (!j.done)
                        bar(p.first, p.second - 40, 28, j.progress, rgb(0xFFD166));
                    break;
                }
                case Thing::FireThing: {
                    const Fire& f = g.fires[t.index];
                    auto p = toScreen(f.pos);
                    if (f.lit)
                        groundRing(f.pos, Game::FIRE_HEAL_RADIUS, rgb(0xFFB04A, 60));
                    mScreen.blit(mArt.fireLogs.image, p.first - 16, p.second - 12);
                    if (f.lit)
                    {
                        float size = 0.45f + 0.55f * f.heat;
                        for (int32_t i = 0; i < 10; i++)
                        {
                            float a = std::fmod(mClock * 1.7f + float(i) * 0.31f, 1.0f);
                            float x = float(p.first) + std::sin(float(i) * 2.4f + mClock) * 6 * (1 - a) * size;
                            float r = (5.5f * (1 - a) + 1) * size;
                            mScreen.ellipse(x, float(p.second) - 3 - a * 24 * size, r, r * 1.25f, mix(rgb(0xFFEE9A), rgb(0xE8402A), a * 1.2f));
                        }
                        if (f.heat < 0.98f)
                            bar(p.first, p.second + 10, 26, f.heat, rgb(0xFF9A2E));
                    }
                    else
                    {
                        if (f.relight > 0)
                            bar(p.first, p.second - 20, 26, f.relight, rgb(0xFFD166));
                        for (int32_t i = 0; i < 3; i++)
                        {
                            float a = std::fmod(mClock * 0.4f + float(i) * 0.33f, 1.0f);
                            mScreen.ellipse(float(p.first) + std::sin(a * 5 + float(i)) * 4,
                                            float(p.second) - 6 - a * 26,
                                            2 + a * 3,
                                            2 + a * 3,
                                            rgb(0xB0B0BC, uint32_t(90 * (1 - a))));
                        }
                    }
                    break;
                }
                case Thing::StructureThing: {
                    const Structure& s = g.structures[t.index];
                    const Sprite& pic = s.type == BuildId::Fence ? mArt.fence : s.type == BuildId::Citronella ? mArt.citronella : mArt.cans;
                    auto p = toScreen(Vec::centreOf(s.tile));
                    if (s.type == BuildId::Citronella)
                        groundRing(Vec::centreOf(s.tile), Game::CITRONELLA_RADIUS, rgb(0x7AF0B8, 45));
                    if (s.type == BuildId::TinCans && s.cooldown <= 0)
                        groundRing(Vec::centreOf(s.tile), Game::CANS_TRIP_RADIUS, rgb(0xE8E0D0, 45));
                    shadow(p.first, p.second, 12);
                    mScreen.blit(pic.image, p.first - pic.footX, p.second - pic.footY, false, s.type == BuildId::TinCans && s.cooldown > 0 ? 0.5f : 1.0f);
                    if (s.hp < s.maxHp)
                        bar(p.first, p.second - pic.footY - 4, 22, s.hp / s.maxHp, rgb(0xD8B07A));
                    break;
                }
                case Thing::FortThing: {
                    const Fort& f = g.forts[t.index];
                    auto p = toScreen(f.pos);
                    int32_t x = p.first - mArt.fort.footX, y = p.second - mArt.fort.footY;
                    mScreen.blit(mArt.fort.image, x, y, false, covers(mArt.fort, x, y, t.depth) ? 0.6f : 1.0f);
                    bar(p.first, y - 5, 34, f.hp / f.maxHp, rgb(0x6CC4F5));
                    break;
                }
                case Thing::SpotThing: {
                    const Spot& s = map.spots[t.index];
                    auto p = toScreen(s.pos);
                    const Sprite* pic = nullptr;
                    if (s.type == SpotType::Berries)
                        pic = s.used ? &mArt.berriesPicked : &mArt.berries;
                    else if (s.type == SpotType::Mushrooms)
                        pic = s.used ? nullptr : &mArt.mushrooms;
                    else if (s.type == SpotType::Cooler)
                        pic = s.used ? &mArt.coolerOpen : &mArt.cooler;
                    else if (!s.used)
                    {
                        for (int32_t i = 0; i < 3; i++)
                        {
                            float a = std::fmod(mClock * 0.6f + float(i) / 3, 1.0f);
                            mScreen.ring(float(p.first), float(p.second), 4 + a * 14, 2 + a * 7, rgb(0xE8FBFF, uint32_t(210 * (1 - a))));
                        }
                        if (std::fmod(mClock + float(t.index), 3.0f) < 0.5f)
                            mScreen.blit(mArt.boonIcons[size_t(BoonId::FishingLicence)],
                                         p.first - 14,
                                         p.second - 20 + int32_t(20 * std::abs(std::fmod(mClock + float(t.index), 3.0f) - 0.25f)));
                    }
                    if (pic)
                    {
                        shadow(p.first, p.second, 12);
                        mScreen.blit(pic->image, p.first - pic->footX, p.second - pic->footY);
                        if (s.type == SpotType::Cooler && !s.used)
                        {
                            float a = std::fmod(mClock * 1.3f + float(t.index), 2.0f);
                            if (a < 0.4f)
                            {
                                int32_t gx = p.first - 8 + int32_t(a * 40), gy = p.second - 16;
                                mScreen.rect(gx - 3, gy, 7, 1, rgb(0xFFFFFF));
                                mScreen.rect(gx, gy - 3, 1, 7, rgb(0xFFFFFF));
                            }
                        }
                    }
                    if (s.progress > 0 && !s.used)
                        bar(p.first, p.second - 28, 28, s.progress, rgb(0xFFD166));
                    break;
                }
                case Thing::PickupThing: {
                    const Pickup& f = g.pickups[t.index];
                    auto p = toScreen(f.pos);
                    shadow(p.first, p.second, 6);
                    int32_t hop = int32_t(std::abs(std::sin(mClock * 4 + float(t.index))) * 4) + int32_t(std::max(0.0f, 0.4f - f.age) * 40);
                    mScreen.blit(mArt.foodDrop.image, p.first - 10, p.second - 14 - hop);
                    break;
                }
                case Thing::HeroThing: {
                    const Hero& h = g.heroes[t.index];
                    auto p = toScreen(h.pos);
                    shadow(p.first, p.second, 9);
                    if (h.down)
                    {
                        const Sprite& s = mArt.fallen[size_t(h.id)];
                        mScreen.blit(s.image, p.first - s.footX, p.second - s.footY);
                        bar(p.first, p.second - 26, 28, h.revive, rgb(0x8CE07A));
                        if (std::fmod(mClock, 0.8f) < 0.5f)
                            drawTextCentred(mScreen, p.first, p.second - 38, "Help!", rgb(0xFF6B5E));
                        break;
                    }
                    const bool swing = h.working && std::fmod(mClock * 1.8f + float(t.index) * 0.37f, 1.0f) < 0.45f;
                    int32_t frame = h.attackAnim > 0 || swing ? int32_t(Art::Attack) : h.moving ? int32_t(h.walked * 3.2f) % 4 : int32_t(Art::Idle);
                    const bool back = h.facing.x + h.facing.y < -0.35f, flip = h.facing.x - h.facing.y < 0;
                    const Sprite& s = (g.campMade ? mArt.heroes : mArt.loaded)[size_t(h.id)][back][frame];
                    int32_t x = flip ? p.first - (s.image.w - 1 - s.footX) : p.first - s.footX;
                    int32_t breathe = !h.moving && std::sin(mClock * 2.4f + float(t.index)) > 0.3f ? 1 : 0;
                    int32_t sink = map.ground(h.pos.tile()) == Ground::Shallow ? 5 : 0;
                    mScreen.blit(s.image, x, p.second - s.footY + breathe + sink, flip, 1, h.hurtAnim > 0.08f ? rgb(0xFF5A4A) : 0);
                    if (sink)
                        mScreen.ellipse(float(p.first), float(p.second) + 3, 11, 4, rgb(0x9AD8E8, 150));
                    if (h.wet > 0.35f && std::fmod(mClock * 2 + float(t.index) * 0.4f, 1.0f) < 0.5f)
                        mScreen.rect(p.first - 7 + int32_t(t.index) * 4, p.second - 18 + int32_t(std::fmod(mClock * 2, 1.0f) * 20), 1, 3, rgb(0x8AD4FF));
                    if (h.bushTime > 0 && !h.moving)
                        drawTextCentred(mScreen, p.first, p.second - s.footY - 14, "Don't look!", rgb(0xFFD166));
                    if (h.hp < h.maxHp)
                        bar(p.first, p.second - s.footY - 4, 20, h.hp / h.maxHp, rgb(0x6CCB5F));
                    break;
                }
                case Thing::EnemyThing: {
                    const Enemy& e = g.enemies[t.index];
                    const EnemyDef& d = def(e.type);
                    const auto& frames = mArt.enemies[size_t(e.type)];
                    auto p = toScreen(e.pos);
                    size_t last = frames.size() - 1, frame = 0;
                    int32_t lift = 0;
                    float alpha = 1;
                    if (e.type == EnemyId::Tentacle)
                    {
                        frame = size_t(mClock * 7 + float(e.id)) % last;
                        lift = -int32_t(std::max(0.0f, 1 - e.age) * 50);
                    }
                    else if (d.flies || e.type == EnemyId::Kraken || e.type == EnemyId::Pike)
                    {
                        float rate = e.type == EnemyId::Mosquito ? 24.0f : e.type == EnemyId::Gull ? 7.0f : 2.5f;
                        frame = size_t(mClock * rate + float(e.id)) % last;
                        lift = d.flies ? int32_t(std::sin(mClock * 4 + float(e.id)) * 2.5f) : 0;
                    }
                    else if (e.moving)
                        frame = size_t(e.walked * 2.6f) % last;
                    if ((e.windup > 0 || e.charge > 0) && e.type != EnemyId::Tentacle)
                        frame = last;
                    const Sprite& s = frames[frame];
                    if (e.type == EnemyId::Kraken && e.age < 2)
                        lift = -int32_t((2 - e.age) * 50);
                    if (d.ghost && !g.isLit(e.pos) && !g.stacks(BoonId::GhostStories))
                        alpha = 0.5f;

                    const bool flip = e.facing.x - e.facing.y < 0 && e.type != EnemyId::Tentacle && e.type != EnemyId::Kraken;
                    int32_t x = flip ? p.first - (s.image.w - 1 - s.footX) : p.first - s.footX, y = p.second - s.footY - lift;
                    if (e.type != EnemyId::Kraken && e.type != EnemyId::Pike && !d.ghost)
                        shadow(p.first, p.second, d.radius * 24);
                    if (lift < -4)
                    {
                        // Rising out of the ground or the water: cut off what is still below
                        Bitmap part(s.image.w, std::max(1, s.image.h + lift));
                        part.blit(s.image, 0, 0);
                        mScreen.blit(part, x, y, flip, alpha);
                    }
                    else
                        mScreen.blit(s.image, x, y, flip, alpha, e.hurtAnim > 0.06f ? rgb(0xFFFFFF) : e.windup > 0 && !d.flies ? rgb(0xFF9A7A) : 0);

                    if (e.stolen > 0)
                        mScreen.blit(mArt.foodDrop.image, p.first - 10, y - 12);
                    if (e.stun > 0)
                        for (int32_t i = 0; i < 3; i++)
                        {
                            float a = mClock * 5 + float(i) * 2.1f;
                            mScreen.rect(p.first + int32_t(std::cos(a) * 9), y - 3 + int32_t(std::sin(a) * 3), 2, 2, rgb(0xFFE27A));
                        }
                    if (e.marked > 0)
                        drawTextCentred(mScreen, p.first, y - 12, "v", rgb(0x6CC4F5));
                    if ((e.hp < e.maxHp || hovered == &e) && !d.boss)
                        bar(p.first, y - 4, d.maxHp > 100 ? 30 : 16, e.hp / e.maxHp, rgb(0xE8503E));
                    break;
                }
            }
        }

        // Shots and sparks fly above everything
        for (const auto& s : g.shots)
        {
            auto p = toScreen(s.pos);
            float x = float(p.first), y = float(p.second) - 14;
            Vec back = s.vel.normalised() * -0.5f;
            float bx = (back.x - back.y) * 16, by = (back.x + back.y) * 8;
            switch (s.kind)
            {
                case ShotKind::Ember:
                    mScreen.line(x, y, x + bx, y + by, 3, rgb(0xE8502A, 190));
                    mScreen.ellipse(x, y, 3, 3, rgb(0xFFE27A));
                    break;
                case ShotKind::Stone:
                    mScreen.ball(x, y, 2.6f, 2.6f, rgb(0xC8CCD4));
                    break;
                case ShotKind::Hook: {
                    for (const auto& h : g.heroes)
                    {
                        if (h.id != HeroId::Angler)
                            continue;
                        auto from = toScreen(h.pos);
                        mScreen.line(float(from.first), float(from.second) - 24, x, y, 1, rgb(0xE8F0FF, 170));
                    }
                    mScreen.ring(x, y, 3, 3, rgb(0xE8F0FF));
                    break;
                }
                case ShotKind::Note:
                    mScreen.ellipse(x - 1, y + 2, 2.4f, 2, rgb(0xFF9AD8));
                    mScreen.rect(int32_t(x), int32_t(y) - 5, 1, 7, rgb(0xFF9AD8));
                    mScreen.rect(int32_t(x), int32_t(y) - 5, 4, 2, rgb(0xFF9AD8));
                    break;
                case ShotKind::Water:
                    mScreen.line(x, y, x + bx, y + by, 2, rgb(0x6CC4F5, 160));
                    mScreen.ball(x, y, 3.2f, 3.2f, rgb(0x8AD8FF));
                    break;
                case ShotKind::Bullet:
                    mScreen.line(x, y, x + bx, y + by, 2, rgb(0x8AF0D8, 140));
                    mScreen.ellipse(x, y, 2.4f, 2.4f, rgb(0xE8FFF8));
                    break;
                case ShotKind::Ink:
                    mScreen.line(x, y, x + bx, y + by, 4, rgb(0x3A1A58, 160));
                    mScreen.ball(x, y, 4.4f, 4.4f, rgb(0x6A2A98));
                    break;
            }
        }
        for (const auto& q : mParticles)
        {
            auto p = toScreen(q.pos);
            float t = q.life / q.total;
            int32_t size = std::max(1, int32_t(std::lround(q.size * (0.4f + 0.6f * t))));
            mScreen.rect(p.first, p.second - int32_t(q.z), size, size, withAlpha(q.colour, uint32_t(255 * std::min(1.0f, t * 2))));
        }
    }

    void Client::addLight(float sx, float sy, float radius, float r, float g, float b)
    {
        // Twice as wide as high, like everything on the ground
        const float rx = radius / 4, ry = radius / 8, cx = sx / 4, cy = sy / 4;
        for (int32_t y = std::max(0, int32_t(cy - ry)); y <= std::min(LH - 1, int32_t(cy + ry)); y++)
            for (int32_t x = std::max(0, int32_t(cx - rx)); x <= std::min(LW - 1, int32_t(cx + rx)); x++)
            {
                float dx = (float(x) - cx) / rx, dy = (float(y) - cy) / ry;
                float d = 1 - std::sqrt(dx * dx + dy * dy);
                if (d <= 0)
                    continue;
                d = std::min(1.0f, d * 1.6f);
                float* l = &mLight[size_t((x + y * LW) * 3)];
                l[0] += r * d;
                l[1] += g * d;
                l[2] += b * d;
            }
    }

    void Client::light()
    {
        const Game& g = *mGame;
        // The colour of the hour
        float r = 1, gr = 1, b = 1;
        auto towards = [&](float r2, float g2, float b2, float t) {
            t = std::clamp(t, 0.0f, 1.0f);
            r += (r2 - r) * t;
            gr += (g2 - gr) * t;
            b += (b2 - b) * t;
        };
        if (g.phase == Phase::Night || g.phase == Phase::Lost)
        {
            float in = (g.phaseTotal - g.phaseTime) / 3;
            r = 0.66f, gr = 0.46f, b = 0.56f;
            towards(0.30f, 0.34f, 0.60f, in);
            if (g.day >= 4)
                towards(0.24f, 0.38f, 0.52f, in * 0.6f);
            if (!g.isBossNight())
                towards(0.85f, 0.62f, 0.62f, 1 - g.phaseTime / 6);
        }
        else if (g.phase == Phase::Dawn || g.phase == Phase::Won)
            r = 1.05f, gr = 0.86f, b = 0.78f;
        else
        {
            float passed = g.phaseTotal - g.phaseTime;
            r = 1.04f, gr = 0.94f, b = 0.84f;
            towards(1, 1, 1, passed / 12);
            towards(1.0f, 0.70f, 0.56f, 1 - g.phaseTime / Game::DUSK_WARNING);
            towards(0.66f, 0.46f, 0.56f, 1 - g.phaseTime / 6);
        }
        if (g.raining)
            r *= 0.72f, gr *= 0.80f, b *= 0.90f;

        for (size_t i = 0; i < mLight.size(); i += 3)
        {
            mLight[i] = r;
            mLight[i + 1] = gr;
            mLight[i + 2] = b;
        }

        const float dark = std::clamp(1.1f - (r + gr + b) / 3, 0.0f, 0.75f) / 0.7f;
        if (dark > 0.05f)
        {
            for (const auto& f : g.fires)
            {
                if (!f.lit)
                    continue;
                auto p = toScreen(f.pos);
                float flicker = 1 + 0.05f * std::sin(mClock * 11 + f.pos.x) + 0.04f * std::sin(mClock * 17);
                float k = dark * (0.5f + 0.5f * f.heat);
                addLight(float(p.first), float(p.second) - 4, Game::FIRE_LIGHT_RADIUS * 30 * flicker, 0.95f * k, 0.58f * k, 0.20f * k);
            }
            const float torch = g.stacks(BoonId::HeadTorches) ? 170.0f : 92.0f;
            for (const auto& h : g.heroes)
            {
                auto p = toScreen(h.pos);
                if (!h.down)
                    addLight(float(p.first), float(p.second) - 8, torch, 0.42f * dark, 0.38f * dark, 0.26f * dark);
            }
            for (const auto& s : g.structures)
            {
                auto p = toScreen(Vec::centreOf(s.tile));
                if (s.type == BuildId::Citronella)
                    addLight(float(p.first), float(p.second) - 10, Game::CITRONELLA_RADIUS * 28, 0.34f * dark, 0.42f * dark, 0.18f * dark);
            }
            auto tent = toScreen(g.campPos());
            if (g.campMade)
                addLight(float(tent.first), float(tent.second), 120, 0.4f * dark, 0.26f * dark, 0.12f * dark);
            for (const auto& s : g.shots)
            {
                auto p = toScreen(s.pos);
                if (s.kind == ShotKind::Ember)
                    addLight(float(p.first), float(p.second) - 10, 50, 0.5f * dark, 0.28f * dark, 0.08f * dark);
            }
            for (const auto& e : g.enemies)
            {
                auto p = toScreen(e.pos);
                if (def(e.type).ghost)
                    addLight(float(p.first), float(p.second) - 10, 60, 0.06f * dark, 0.30f * dark, 0.28f * dark);
                if (e.type == EnemyId::Kraken)
                    addLight(float(p.first), float(p.second) - 30, 260, 0.5f * dark, 0.2f * dark, 0.5f * dark);
            }
        }
        else if (!g.raining && r > 0.99f && gr > 0.99f)
            return;

        // Blend between blocks along x, that hides most of the grid
        for (int32_t y = 0; y < HEIGHT; y++)
        {
            float fy = float(y) / 4;
            int32_t y0 = int32_t(fy), y1 = std::min(LH - 1, y0 + 1);
            int32_t ty = int32_t((fy - float(y0)) * 256);
            Colour* row = &mScreen.px[size_t(y * WIDTH)];
            for (int32_t bx = 0; bx < WIDTH / 4; bx++)
            {
                int32_t from[3], step[3];
                for (int32_t c = 0; c < 3; c++)
                {
                    auto at = [&](int32_t lx, int32_t ly) { return int32_t(std::min(1.3f, mLight[size_t((lx + ly * LW) * 3 + c)]) * 256); };
                    int32_t a = (at(bx, y0) * (256 - ty) + at(bx, y1) * ty) >> 8, e = (at(bx + 1, y0) * (256 - ty) + at(bx + 1, y1) * ty) >> 8;
                    from[c] = a;
                    step[c] = (e - a) / 4;
                }
                for (int32_t i = 0; i < 4; i++)
                {
                    Colour& c = row[bx * 4 + i];
                    uint32_t cr = std::min(255u, ((c & 255) * uint32_t(from[0])) >> 8);
                    uint32_t cg = std::min(255u, (((c >> 8) & 255) * uint32_t(from[1])) >> 8);
                    uint32_t cb = std::min(255u, (((c >> 16) & 255) * uint32_t(from[2])) >> 8);
                    c = 0xFF000000 | (cb << 16) | (cg << 8) | cr;
                    from[0] += step[0];
                    from[1] += step[1];
                    from[2] += step[2];
                }
            }
        }
    }

    void Client::drawAmbience()
    {
        const Game& g = *mGame;
        const bool night = g.phase == Phase::Night;

        // The ghost ship lies off the camp when the lake shows its true face
        if (night && g.day == 4)
        {
            float in = std::clamp((g.phaseTotal - g.phaseTime) / 8, 0.0f, 1.0f);
            Vec at = Vec::centreOf(g.map->krakenPos);
            auto p = toScreen(at);
            mScreen.blit(mArt.ship.image,
                         p.first - mArt.ship.footX + int32_t((1 - in) * 120),
                         p.second - mArt.ship.footY + int32_t(std::sin(mClock) * 2),
                         false,
                         in * 0.75f);
        }
        for (const auto& z : g.hazards) // cannon balls and arms on their way down
        {
            if (z.ink || g.day != 4)
                continue;
            auto p = toScreen(z.pos);
            mScreen.ball(float(p.first), float(p.second) - z.delay * 220, 5, 5, rgb(0x3A3A48));
        }

        if (night)
        {
            // Eyes in the dark
            for (const auto& e : g.enemies)
            {
                if (def(e.type).ghost || e.type == EnemyId::Tentacle || e.type == EnemyId::Kraken || e.type == EnemyId::Mosquito || g.isLit(e.pos))
                    continue;
                static const int32_t height[] = {0, 15, 27, 10, 27, 0, 0, 53, 0, 0}, ahead[] = {0, 8, 8, 6, 14, 0, 0, 6, 0, 0};
                auto p = toScreen(e.pos);
                int32_t side = e.facing.x - e.facing.y < 0 ? -1 : 1, x = p.first + ahead[size_t(e.type)] * side, y = p.second - height[size_t(e.type)];
                mScreen.rect(x, y, 2, 2, rgb(0xFFE27A));
                mScreen.rect(x + 4 * side, y, 2, 2, rgb(0xFFE27A));
            }
            // Fireflies
            for (int32_t i = 0; i < 14; i++)
            {
                Vec at = g.campPos() + Vec{std::sin(float(i) * 7.3f + mClock * 0.15f) * 9, std::cos(float(i) * 3.1f + mClock * 0.12f) * 9};
                auto p = toScreen(at);
                float a = std::max(0.0f, std::sin(mClock * 1.5f + float(i) * 1.9f));
                mScreen.rect(p.first, p.second - 12, 1, 1, rgb(0xE8FF9A, uint32_t(a * 255)));
            }
        }

        for (const auto& f : mFloaters)
        {
            auto p = toScreen(f.pos);
            float life = f.text.size() > 4 ? 1.6f : 0.8f;
            uint32_t alpha = uint32_t(std::clamp((life - f.age) * 3, 0.0f, 1.0f) * 255);
            drawTextCentred(mScreen, p.first, p.second - 34 - int32_t(f.age * 22), f.text, withAlpha(f.colour, alpha));
        }

        // The way back when the tent is out of sight
        auto tent = toScreen(g.campPos());
        if (!g.campMade)
            return;
        if (tent.first < 160 || tent.first > WIDTH - 20 || tent.second < 10 || tent.second > HEIGHT - 50)
        {
            float dx = float(tent.first - WIDTH / 2), dy = float(tent.second - HEIGHT / 2);
            float k = std::min(150 / std::max(1.0f, std::abs(dx)), 105 / std::max(1.0f, std::abs(dy)));
            float x = WIDTH / 2 + dx * k, y = HEIGHT / 2 + dy * k, l = std::hypot(dx, dy), ux = dx / l, uy = dy / l;
            mScreen.poly({{x + ux * 9, y + uy * 9}, {x - uy * 5, y + ux * 5}, {x + uy * 5, y - ux * 5}}, rgb(0x17132A, 200));
            mScreen.poly({{x + ux * 7, y + uy * 7}, {x - uy * 3.4f, y + ux * 3.4f}, {x + uy * 3.4f, y - ux * 3.4f}}, rgb(0xFF9A4A));
            drawTextCentred(mScreen, int32_t(x - ux * 14), int32_t(y - uy * 12) - 3, "Tent", rgb(0xFFD8A8));
        }
    }

    void Client::drawRain()
    {
        if (!mGame->raining)
            return;
        for (int32_t i = 0; i < 170; i++)
        {
            float speed = 420 + float((i * 37) % 160);
            float y = std::fmod(float((i * 7919) % 1000) + mClock * speed, float(HEIGHT) + 40) - 20;
            float x = std::fmod(float((i * 104729) % 2000) - mClock * 70 - y * 0.22f - mCamX * 0.9f, float(WIDTH));
            if (x < 0)
                x += float(WIDTH);
            for (int32_t k = 0; k < 9; k++)
                mScreen.put(int32_t(x) - k / 4, int32_t(y) + k, rgb(0xBFE0F8, 120));
        }
        for (int32_t i = 0; i < 26; i++)
            mScreen.rect(int32_t(mRng() % WIDTH), int32_t(mRng() % HEIGHT), 3, 1, rgb(0xD8F0FF, 110));
    }
}
