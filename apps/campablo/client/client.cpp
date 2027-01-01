#include "client.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace Camp
{
    namespace
    {
        const Colour CREAM = rgb(0xFFF1D6), SOFT = rgb(0xB9AFC4), GOLD = rgb(0xFFD166), RED = rgb(0xFF6B5E), GREEN = rgb(0x8CE07A), BLUE = rgb(0x6CC4F5),
                     DARK = rgb(0x17132A), PLUM = rgb(0x2B2344), EDGE = rgb(0x5B4C80);
    }

    bool Client::hover(int32_t x, int32_t y, int32_t w, int32_t h) const
    {
        return mInput.mouseX >= x && mInput.mouseY >= y && mInput.mouseX < x + w && mInput.mouseY < y + h;
    }

    void Client::panel(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t alpha)
    {
        mScreen.rect(x + 1, y + 1, w - 2, h - 2, withAlpha(PLUM, alpha));
        mScreen.frame(x, y, w, h, withAlpha(DARK, 255));
        mScreen.frame(x + 1, y + 1, w - 2, h - 2, withAlpha(EDGE, alpha));
    }

    void Client::dim(uint32_t alpha) { mScreen.rect(0, 0, WIDTH, HEIGHT, withAlpha(rgb(0x0C0A18), alpha)); }

    bool Client::button(int32_t x, int32_t y, int32_t w, int32_t h, const std::string& text, char k, bool enabled, bool strong)
    {
        const bool over = enabled && hover(x, y, w, h);
        Colour face = !enabled ? rgb(0x2A2638) : strong ? rgb(over ? 0xF28A3C : 0xD96C2C) : rgb(over ? 0x5A4A86 : 0x3E3462);
        mScreen.rect(x + 1, y + 1, w - 2, h - 2, face);
        mScreen.rect(x + 1, y + 1, w - 2, 1, scale(face, 1.35f));
        mScreen.rect(x + 1, y + h - 3, w - 2, 2, scale(face, 0.7f));
        mScreen.frame(x, y, w, h, DARK);
        drawTextCentred(mScreen, x + w / 2, y + (h - 8) / 2, text, enabled ? CREAM : rgb(0x7A7290));

        const bool clicked = mInput.pressed && hover(x, y, w, h);
        if (clicked)
            mTaken = true;
        if (enabled && (clicked || (k && key(k))))
        {
            click();
            return true;
        }
        return false;
    }

    // ---------------------------------------------------------------- life cycle

    Client::Client(Platform& platform, uint32_t seed) : mPlatform(platform), mScreen(WIDTH, HEIGHT, DARK), mRng(seed)
    {
        std::istringstream in(mPlatform.load());
        std::string version;
        Save s;
        if (in >> version >> s.badges >> s.runs >> s.wins >> s.best >> s.muted >> s.seenHelp && version == "1")
            mSave = s;
        mParty = {HeroId::FireStarter, HeroId::Navigator, HeroId::Cook};
        mLight.resize(size_t((WIDTH / 4 + 1) * (HEIGHT / 4 + 1) * 3));
    }

    void Client::store()
    {
        std::ostringstream out;
        out << "1 " << mSave.badges << ' ' << mSave.runs << ' ' << mSave.wins << ' ' << mSave.best << ' ' << mSave.muted << ' ' << mSave.seenHelp;
        mPlatform.save(out.str());
    }

    void Client::startRun(const std::vector<HeroId>& party, uint32_t seed)
    {
        mGame = std::make_unique<Game>(seed, party);
        mAt = Screen::Play;
        mPaused = false;
        mCounted = false;
        mUnlocked.clear();
        mSelected = -1;
        mPlacing = mAiming = -1;
        mCamping = false;
        mParticles.clear();
        mFloaters.clear();
        mStepTime = 0;
        mTip = 0;
        mCamReady = false;
        mGroundOf = nullptr;
        banner("Day 1", "Find a good place to camp.", GOLD);
    }

    void Client::finishRun()
    {
        if (mCounted)
            return;
        mCounted = true;
        const int32_t nights = mGame->nightsSurvived();
        const bool won = mGame->phase == Phase::Won;
        mEarned = nights + (won ? 3 : 0);
        for (int32_t i = 0; i < int32_t(HeroId::Count); i++)
        {
            int32_t need = def(HeroId(i)).badgesNeeded;
            if (need > mSave.badges && need <= mSave.badges + mEarned)
                mUnlocked.push_back(HeroId(i));
        }
        mSave.badges += mEarned;
        mSave.runs++;
        mSave.wins += won;
        mSave.best = std::max(mSave.best, nights);
        store();
    }

    void Client::frame(float dt, const Input& input)
    {
        mInput = input;
        mTaken = false;
        dt = std::min(dt, 0.1f);
        mClock += dt;

        if (key('m'))
        {
            mSave.muted = !mSave.muted;
            store();
        }

        switch (mAt)
        {
            case Screen::Title:
                title();
                break;
            case Screen::Party:
                party();
                break;
            case Screen::Help:
                help();
                break;
            case Screen::Play:
                play(dt);
                break;
        }
        updateLoops();
    }

    // ---------------------------------------------------------------- title

    void Client::title()
    {
        if (!mTitlePicture.w)
        {
            // Dusk over the lake
            Bitmap& b = mTitlePicture = Bitmap(WIDTH, HEIGHT);
            const int32_t horizon = 214;
            const Colour sky[] = {rgb(0x1C1440), rgb(0x3E2160), rgb(0x8A3468), rgb(0xE8664A), rgb(0xFFB45A)};
            for (int32_t y = 0; y < horizon; y++)
                for (int32_t x = 0; x < WIDTH; x++)
                {
                    float t = std::min(3.99f, float(y + ((x + y) % 2) * 4) / float(horizon) * 4);
                    b.put(x, y, mix(sky[int32_t(t)], sky[int32_t(t) + 1], std::floor((t - std::floor(t)) * 6) / 6));
                }
            std::mt19937 rng(4);
            for (int32_t i = 0; i < 90; i++)
                b.put(int32_t(rng() % WIDTH), int32_t(rng() % 100), rgb(0xFFF1D6, 100 + rng() % 150));
            b.ellipse(452, 150, 40, 40, rgb(0xFFD88A, 60));
            b.ellipse(452, 150, 32, 32, rgb(0xFFE8B0));
            b.ellipse(442, 142, 6, 5, rgb(0xF6D08A));
            b.ellipse(462, 158, 8, 6, rgb(0xF6D08A));
            // far shore
            for (int32_t x = 0; x < WIDTH; x++)
            {
                int32_t top = horizon - 14 - int32_t(9 * std::sin(float(x) * 0.013f) + 6 * std::sin(float(x) * 0.041f)) - int32_t((x * 7919) % 7);
                b.rect(x, top, 1, horizon - top, rgb(0x3A1C4E));
            }
            for (int32_t y = horizon; y < HEIGHT; y++)
                for (int32_t x = 0; x < WIDTH; x++)
                {
                    float t = float(y - horizon) / float(HEIGHT - horizon);
                    Colour c = mix(rgb(0xB24A62), rgb(0x1E1A48), std::min(1.0f, t * 2.2f));
                    float glow = 1 - std::abs(float(x - 452)) / (26 + t * 60);
                    if (glow > 0 && (y * 3 + x / 9) % 5 < 3)
                        c = mix(c, rgb(0xFFD08A), glow * 0.7f);
                    b.put(x, y, c);
                }
            // the ship, with the moon behind it
            Bitmap dark = mArt.ship.image;
            for (auto& p : dark.px)
                if (p >> 24)
                    p = mix(p, rgb(0x1A1238), 0.72f);
            b.blit(dark, 398, horizon - 68);
            // near shore
            for (int32_t x = 0; x < WIDTH; x++)
            {
                int32_t top = 300 + int32_t(10 * std::sin(float(x) * 0.012f + 1.5f) + 4 * std::sin(float(x) * 0.05f)) - (x < 270 ? (270 - x) / 9 : 0);
                b.rect(x, top, 1, 3, rgb(0x4E6A3A));
                b.rect(x, top + 3, 1, HEIGHT - top, rgb(0x1F3A2C));
            }
            auto darkTree = [&](const Sprite& s, int32_t x, int32_t y, int32_t size) {
                Bitmap tree = s.image;
                for (auto& p : tree.px)
                    if (p >> 24)
                        p = mix(p, rgb(0x14102C), 0.62f);
                b.blitScaled(tree, x, y, size);
            };
            darkTree(mArt.pines[1], -26, 90, 3);
            darkTree(mArt.pines[3], 560, 96, 3);
            darkTree(mArt.pines[0], 88, 158, 2);
            darkTree(mArt.pines[2], 506, 168, 2);
            b.blitScaled(mArt.tent.image, 150, 218, 1);
        }
        mScreen = mTitlePicture;

        // the ship's lanterns and the camp fire
        for (int32_t i = 0; i < 5; i++)
        {
            float a = 0.5f + 0.5f * std::sin(mClock * 3 + float(i) * 1.7f);
            mScreen.ellipse(424.5f + float(i) * 14, 215, 3, 3, rgb(0x9AFFD8, uint32_t(90 + a * 160)));
        }
        const float fx = 291, fy = 290;
        mScreen.ellipse(fx, fy - 8, 46, 34, rgb(0xFF8A3C, 28));
        mScreen.ellipse(fx, fy - 6, 26, 20, rgb(0xFFB04A, 40));
        mScreen.blit(mArt.fireLogs.image, int32_t(fx) - 16, int32_t(fy) - 10);
        for (int32_t i = 0; i < 9; i++)
        {
            float t = std::fmod(mClock * 1.6f + float(i) * 0.37f, 1.0f);
            float x = fx + std::sin(float(i) * 2.4f) * 6 * (1 - t);
            mScreen.ellipse(x, fy - 2 - t * 22, 5 * (1 - t) + 1, 6 * (1 - t) + 1, mix(rgb(0xFFE27A), rgb(0xE8442A), t));
        }
        for (int32_t i = 0; i < 3; i++)
        {
            const Sprite& s = mArt.heroes[size_t(mParty[size_t(i) % mParty.size()])][0][Art::Idle];
            int32_t bob = std::sin(mClock * 2 + float(i)) > 0 ? 1 : 0;
            mScreen.blit(s.image, 216 + i * 29 + (i == 2 ? 40 : 0), 258 + bob + (i == 1 ? -4 : 0) + (i == 2 ? 6 : 0), i == 2);
        }

        drawTextCentred(mScreen, WIDTH / 2, 28, "CURSED LAKE", rgb(0xFFE9B8), 7);
        drawTextCentred(mScreen, WIDTH / 2, 92, "It was supposed to be an ordinary camping trip.", CREAM);

        if (button(WIDTH / 2 - 70, 116, 140, 24, "Go camping", 13, true, true))
            mAt = Screen::Party;
        if (button(WIDTH / 2 - 70, 144, 68, 18, "How to play", 'h'))
            mAt = Screen::Help;
        if (button(WIDTH / 2 + 2, 144, 68, 18, mSave.muted ? "Sound: off" : "Sound: on"))
        {
            mSave.muted = !mSave.muted;
            store();
        }
        if (mSave.runs)
        {
            std::string text = std::to_string(mSave.badges) + " badges, " + std::to_string(mSave.runs) + (mSave.runs == 1 ? " trip, " : " trips, ") +
                               std::to_string(mSave.wins) + " won";
            drawTextCentred(mScreen, WIDTH / 2, 346, text, GOLD);
        }
    }

    void Client::help()
    {
        mScreen.clear(rgb(0x1D1833));
        drawTextCentred(mScreen, WIDTH / 2, 14, "How to survive a camping trip", CREAM, 2);
        const std::pair<const Bitmap*, std::pair<const char*, const char*>> rules[] = {
            {&mArt.fireLogs.image, {"Fires heal and dry you", "Rain puts them out. Stand still next to a dead fire to light it again."}},
            {&mArt.rainIcon, {"Wet gear slows you down", "Rain and shallow water soak you. The tent and fires keep you dry."}},
            {&mArt.foodDrop.image, {"Food is money", "Gather it by day. It buys defences, and everyone eats one at dusk."}},
            {&mArt.packs.image, {"Choose where to camp", "Lake, woods or open ground. Then tap faces to give friends the camp jobs. They take time."}},
            {&mArt.moonIcon, {"Night makes enemies stronger", "Defend the tent until dawn. If it falls, or all of you do, the trip is over."}},
            {&mArt.enemies[size_t(EnemyId::GhostPirate)][0].image, {"Ghosts are solid in firelight", "In the dark they only take half damage."}},
            {&mArt.cooler.image, {"Open lost coolers", "Each one holds food and a camp trick that lasts all trip."}},
        };
        int32_t y = 36;
        for (const auto& r : rules)
        {
            mScreen.blit(*r.first, 62 - r.first->w / 2, y + 12 - r.first->h / 2);
            drawText(mScreen, 92, y + 2, r.second.first, GOLD);
            drawText(mScreen, 92, y + 14, r.second.second, CREAM);
            y += 29;
        }
        panel(20, 243, 600, 80);
        const char* controls[][2] = {{"Click", "walk, attack, gather"},
                                     {"1 2 3, Tab", "pick a friend, pick everyone"},
                                     {"T F G B", "tent, dinner, latrine, fence"},
                                     {"Q E R", "abilities"},
                                     {"V, Z X C", "make camp, build defences"},
                                     {"W A S D or arrows", "walk"},
                                     {"Esc, M", "pause, sound"}};
        for (int32_t i = 0; i < 7; i++)
        {
            int32_t x = 34 + (i / 4) * 300, cy = 251 + (i % 4) * 17;
            drawText(mScreen, x, cy, controls[i][0], GOLD);
            drawText(mScreen, x + 100, cy, controls[i][1], CREAM);
        }
        mSave.seenHelp = true;
        if (button(WIDTH / 2 - 60, 328, 120, 22, "Got it", 13, true, true) || key(27))
        {
            store();
            mAt = mGame && mPaused ? Screen::Play : Screen::Title;
            if (mFirstHelp)
                mPaused = mFirstHelp = false;
        }
    }

    void Client::party()
    {
        mScreen.clear(rgb(0x1D1833));
        drawTextCentred(mScreen, WIDTH / 2, 10, "Who is coming along?", CREAM, 2);
        drawTextCentred(mScreen, WIDTH / 2, 30, "Pick three friends. You have " + std::to_string(mSave.badges) + " badges.", SOFT);

        for (int32_t i = 0; i < int32_t(HeroId::Count); i++)
        {
            const HeroId id = HeroId(i);
            const HeroDef& d = def(id);
            const int32_t w = 200, h = 132, x = 14 + (i % 3) * 206, y = 44 + (i / 3) * 138;
            const bool locked = d.badgesNeeded > mSave.badges;
            const auto in = std::find(mParty.begin(), mParty.end(), id);
            const bool picked = in != mParty.end();
            const bool over = hover(x, y, w, h);

            mScreen.rect(x, y, w, h, rgb(picked ? 0x4A3A74 : over && !locked ? 0x3A3058 : 0x2A2342));
            mScreen.frame(x, y, w, h, picked ? GOLD : EDGE);
            if (picked)
                mScreen.frame(x + 1, y + 1, w - 2, h - 2, GOLD);

            mScreen.blit(mArt.portraits[i], x + 8, y + 8, false, locked ? 0.25f : 1.0f);
            if (locked)
            {
                drawTextCentred(mScreen, x + 30, y + 26, "?", CREAM, 2);
                drawText(mScreen, x + 60, y + 14, "Not coming yet", SOFT);
                drawWrapped(mScreen, x + 60, y + 28, w - 68, "Earn " + std::to_string(d.badgesNeeded) + " badges. Every night you survive is one.", SOFT);
                continue;
            }
            drawText(mScreen, x + 60, y + 8, d.name, CREAM, 2);
            drawWrapped(mScreen, x + 60, y + 28, w - 66, d.title, GOLD);
            drawText(mScreen, x + 8, y + 58, d.ability, BLUE);
            static const char* talents[] = {"Pitches fast", "Cooks fast", "Digs fast", "Fences fast"};
            const char* talent = talents[std::max_element(std::begin(d.skill), std::end(d.skill)) - std::begin(d.skill)];
            drawText(mScreen, x + w - 8 - textWidth(talent), y + 58, talent, GREEN);
            drawWrapped(mScreen, x + 8, y + 69, w - 14, d.abilityText, CREAM);
            drawText(mScreen, x + 8, y + 105, "\"" + std::string(d.quote) + "\"", SOFT);

            auto bar = [&](int32_t bx, const char* label, float amount, Colour c) {
                drawText(mScreen, bx, y + 119, label, SOFT, 1, false);
                int32_t start = bx + textWidth(label) + 4;
                mScreen.rect(start, y + 120, 20, 5, DARK);
                mScreen.rect(start, y + 120, int32_t(20 * std::min(1.0f, amount)), 5, c);
            };
            bar(x + 8, "Health", d.maxHp / 150, GREEN);
            bar(x + 74, "Damage", d.damage / d.attackTime / 22, RED);
            bar(x + 142, "Reach", d.range / 5.6f, BLUE);

            if (mInput.pressed && over)
            {
                click();
                if (picked)
                    mParty.erase(in);
                else
                {
                    if (mParty.size() == 3)
                        mParty.erase(mParty.begin());
                    mParty.push_back(id);
                }
            }
        }

        if (button(14, 326, 80, 24, "Back", 27))
            mAt = Screen::Title;
        if (button(WIDTH / 2 - 90, 324, 180, 28, mParty.size() == 3 ? "Set off" : "Pick three friends", 13, mParty.size() == 3, true))
        {
            startRun(mParty, mRng());
            if (!mSave.seenHelp)
            {
                mPaused = mFirstHelp = true;
                mAt = Screen::Help;
            }
        }
    }

    // ---------------------------------------------------------------- playing

    void Client::play(float dt)
    {
        const bool overlay = mPaused || mGame->isPaused();
        if (key(27))
        {
            if (mPlacing >= 0 || mAiming >= 0 || mCamping)
            {
                mPlacing = mAiming = -1;
                mCamping = false;
            }
            else if (!mGame->isPaused())
                mPaused = !mPaused;
        }

        if (!overlay)
        {
            mStepTime += dt;
            // Never try to catch up more than a few steps, a slow machine should slow down instead
            for (int32_t n = 0; mStepTime >= Game::DT && n < 6; n++)
            {
                mStepTime -= Game::DT;
                mGame->step();
            }
            mStepTime = std::min(mStepTime, Game::DT);
        }
        handleEvents();
        updateParticles(dt);
        mBannerTime = std::max(0.0f, mBannerTime - dt);
        mMarkerTime = std::max(0.0f, mMarkerTime - dt);
        mTentFlash = std::max(0.0f, mTentFlash - dt);
        mShake = std::max(0.0f, mShake - dt * 18);

        if (mGame->map.get() != mGroundOf)
        {
            mGround = std::make_unique<GroundPicture>(*mGame->map);
            mGroundOf = mGame->map.get();
            mCamReady = false;
        }

        // The camera follows whoever is selected
        Vec middle;
        std::vector<int32_t> who = selected();
        for (int32_t i : who)
            middle = middle + mGame->heroes[size_t(i)].pos * (1.0f / float(who.size()));
        float cx = (middle.x - middle.y) * 16, cy = (middle.x + middle.y) * 8 - 10;
        if (mGame->phase == Phase::Night && mGame->day == DAYS)
        {
            Vec k = Vec::centreOf(mGame->map->krakenPos);
            // Keep the kraken in view, unless the camp is far from the lake
            const float pull = 0.35f * std::clamp((20 - distance(middle, k)) / 6, 0.0f, 1.0f);
            cx += ((k.x - k.y) * 16 - cx) * pull;
            cy += ((k.x + k.y) * 8 - 60 - cy) * pull;
        }
        float k = mCamReady ? std::min(1.0f, dt * 5) : 1.0f;
        mCamX += (cx - mCamX) * k;
        mCamY += (cy - mCamY) * k;
        mCamReady = true;

        drawWorld();

        // The buttons under a menu must not react
        const Input all = mInput;
        if (overlay)
        {
            mInput = Input();
            mInput.mouseX = mInput.mouseY = -1;
        }
        hud();
        mInput = all;
        if (mPaused)
            pauseScreen();
        else if (!mGame->offer.empty())
            offerScreen();
        else if (mGame->phase == Phase::Dawn)
            dawnScreen();
        else if (mGame->phase == Phase::Won || mGame->phase == Phase::Lost)
            endScreen();
        else if (!overlay && mAt == Screen::Play)
            control(); // last, so that a click on a button is not a click on the ground
    }

    std::vector<int32_t> Client::selected() const
    {
        std::vector<int32_t> all;
        for (int32_t i = 0; i < int32_t(mGame->heroes.size()); i++)
            if (mSelected < 0 ? mGame->heroes[size_t(i)].job == JobId::Count : mSelected == i)
                all.push_back(i);
        if (all.empty())
            for (int32_t i = 0; i < int32_t(mGame->heroes.size()); i++)
                all.push_back(i);
        return all;
    }

    Vec Client::inView(Vec pos) const
    {
        auto p = toScreen(pos);
        const bool visible = p.first > 160 && p.first < WIDTH - 60 && p.second > 60 && p.second < HEIGHT - 50;
        return visible ? pos : toWorld(WIDTH / 2, HEIGHT / 2);
    }

    std::pair<int32_t, int32_t> Client::toScreen(Vec v) const
    {
        return {int32_t(std::floor((v.x - v.y) * 16 - mCamX)) + WIDTH / 2, int32_t(std::floor((v.x + v.y) * 8 - mCamY)) + HEIGHT / 2};
    }

    Vec Client::toWorld(int32_t x, int32_t y) const
    {
        float sx = (float(x - WIDTH / 2) + mCamX) / 16, sy = (float(y - HEIGHT / 2) + mCamY) / 8;
        return {(sx + sy) / 2, (sy - sx) / 2};
    }

    Misc::Point Client::campTile() const
    {
        const Vec mouse = toWorld(mInput.mouseX, mInput.mouseY);
        Misc::Point best = mouse.tile();
        if (mGame->canMakeCamp(best))
            return best;
        float nearest = 2.5f;
        for (int32_t y = -3; y <= 3; y++)
            for (int32_t x = -3; x <= 3; x++)
            {
                Misc::Point p = mouse.tile() + Misc::Point(x, y);
                float d = distance(Vec::centreOf(p), mouse);
                if (d < nearest && mGame->canMakeCamp(p))
                {
                    nearest = d;
                    best = p;
                }
            }
        return best;
    }

    const Enemy* Client::enemyUnderMouse() const
    {
        const Enemy* best = nullptr;
        float bestDistance = 1e9f;
        for (const auto& e : mGame->enemies)
        {
            const Sprite& s = mArt.enemies[size_t(e.type)][0];
            auto p = toScreen(e.pos);
            int32_t left = p.first - s.footX - 3, top = p.second - s.footY - 3;
            if (mInput.mouseX < left || mInput.mouseY < top || mInput.mouseX > left + s.image.w + 6 || mInput.mouseY > top + s.image.h + 6)
                continue;
            float d = std::hypot(float(mInput.mouseX - left - s.image.w / 2), float(mInput.mouseY - top - s.image.h / 2));
            if (d < bestDistance)
            {
                bestDistance = d;
                best = &e;
            }
        }
        return best;
    }

    void Client::control()
    {
        Game& g = *mGame;
        const Vec mouse = toWorld(mInput.mouseX, mInput.mouseY);
        const std::vector<int32_t> who = selected();

        for (int32_t i = 0; i < int32_t(g.heroes.size()); i++)
            if (key(char('1' + i)))
                mSelected = mSelected == i ? -1 : i;
        if (key('\t') || key('0'))
            mSelected = -1;
        const char buildKeys[] = {'z', 'x', 'c'};
        for (int32_t i = 0; i < 3; i++)
            if (key(buildKeys[i]))
                mPlacing = mPlacing == i ? -1 : i;

        if (g.campMade || g.phase != Phase::Day)
            mCamping = false;
        else
            mPlacing = -1;

        // Abilities: a key casts at the mouse, a button first asks where
        const char abilityKeys[] = {'q', 'e', 'r'};
        for (int32_t i = 0; i < int32_t(g.heroes.size()) && i < 3; i++)
            if (key(abilityKeys[i]))
                g.useAbility(i, mouse);

        Vec steer;
        if (mInput.up)
            steer = steer + Vec{-1, -1};
        if (mInput.downKey)
            steer = steer + Vec{1, 1};
        if (mInput.left)
            steer = steer + Vec{-1, 1};
        if (mInput.rightKey)
            steer = steer + Vec{1, -1};
        std::vector<int32_t> everyone;
        for (int32_t i = 0; i < int32_t(g.heroes.size()); i++)
            everyone.push_back(i);
        g.steer(everyone, {});
        // A stray click must not pull everyone off their work
        const bool busy = mSelected < 0 && std::all_of(g.heroes.begin(), g.heroes.end(), [](const Hero& h) { return h.down || h.job != JobId::Count; });
        if (steer.length() > 0 && !busy)
            g.steer(who, steer);

        if (mInput.right && (mPlacing >= 0 || mAiming >= 0 || mCamping))
        {
            mPlacing = mAiming = -1;
            mCamping = false;
            return;
        }

        const bool pressed = (mInput.pressed || mInput.right) && !mTaken;
        if (!mInput.down)
            mWalking = false;
        if (pressed && mAiming >= 0)
        {
            g.useAbility(mAiming, mouse);
            mAiming = -1;
            return;
        }
        if (pressed && mCamping)
        {
            if (g.makeCamp(campTile()))
                mCamping = false;
            else
            {
                mFloaters.push_back({mouse, 0, g.map->canCamp(mouse.tile()) ? "Walk closer first" : "No room for a tent here", RED});
                click();
            }
            return;
        }
        if (pressed && mPlacing >= 0)
        {
            if (g.build(BuildId(mPlacing), mouse.tile()))
            {
                if (g.food < def(BuildId(mPlacing)).cost)
                    mPlacing = -1;
            }
            else
            {
                const bool far = distance(Vec::centreOf(mouse.tile()), g.campPos()) > Game::BUILD_RADIUS;
                mFloaters.push_back({mouse, 0, far ? "Too far from the tent" : "Can't build here", RED});
                click();
            }
            return;
        }
        if (pressed)
        {
            auto refuse = [&] {
                mFloaters.push_back({mouse, 0, "Everyone is working. Pick someone first.", GOLD});
                click();
            };
            if (const Enemy* e = busy ? nullptr : enemyUnderMouse())
            {
                g.orderAttack(who, e->id);
                return;
            }
            // Clicking on someone in the party picks them
            for (int32_t i = 0; i < int32_t(g.heroes.size()); i++)
            {
                auto p = toScreen(g.heroes[size_t(i)].pos);
                if (std::abs(mInput.mouseX - p.first) < 9 && mInput.mouseY < p.second + 3 && mInput.mouseY > p.second - 32 && !g.heroes[size_t(i)].down &&
                    mSelected != i)
                {
                    mSelected = i;
                    click();
                    return;
                }
            }
            if (busy)
                return refuse();
            g.orderMove(who, mouse);
            mMarker = mouse;
            mMarkerTime = 0.5f;
            mWalking = true;
            mWalkRepeat = 0.25f;
        }
        else if (mWalking)
        {
            // Hold the button to keep walking
            mWalkRepeat -= 1.0f / 60;
            if (mWalkRepeat <= 0 && !busy)
            {
                mWalkRepeat = 0.2f;
                g.orderMove(who, mouse);
            }
        }
    }

    void Client::banner(const std::string& text, const std::string& below, Colour colour)
    {
        mBanner = text;
        mBannerBelow = below;
        mBannerColour = colour;
        mBannerTime = 4;
    }

    void Client::handleEvents()
    {
        Game& g = *mGame;
        auto number = [](float v) { return std::to_string(std::max(1, int32_t(std::lround(v)))); };
        for (const Event& e : g.events)
        {
            float pan = std::max(0.25f, 1 - distance(e.pos, toWorld(WIDTH / 2, HEIGHT / 2)) / 22);
            auto sound = [&](Sfx s, float volume = 1, float vary = 0.1f) {
                if (!mSave.muted)
                    mPlatform.play(s, volume * pan, 1 + (float(mRng() % 200) / 100 - 1) * vary);
            };
            switch (e.type)
            {
                case EventType::HitEnemy:
                    if (e.value >= 1)
                        mFloaters.push_back({e.pos, 0, number(e.value), CREAM});
                    burst(e.pos, 10, 4, rgb(0xFFF0C0), rgb(0xFF9A4A), 1.5f, 0.3f, 1);
                    sound(Sfx::Hit, 0.5f);
                    break;
                case EventType::HitHero:
                    mFloaters.push_back({e.pos, 0, number(e.value), RED});
                    burst(e.pos, 14, 5, rgb(0xFF6B5E), rgb(0xB82A3A), 1.6f, 0.35f, 1);
                    sound(Sfx::Hurt, 0.6f);
                    break;
                case EventType::EnemyDied: {
                    const EnemyDef& d = def(EnemyId(e.id));
                    burst(e.pos,
                          8,
                          d.boss ? 90 : 12,
                          d.ghost ? rgb(0xB8FFF0) : rgb(0xF0E6D8),
                          d.ghost ? rgb(0x4AB8A8) : rgb(0x8A7A8A),
                          d.boss ? 5.0f : 2.0f,
                          0.7f,
                          2,
                          4);
                    sound(d.boss ? Sfx::Slam : Sfx::Break, 0.4f, 0.25f);
                    if (d.boss)
                        mShake = 10;
                    break;
                }
                case EventType::HeroDown:
                    banner(std::string(def(HeroId(e.id)).name) + " is down!", "Stand close to help them up.", RED);
                    sound(Sfx::Down);
                    break;
                case EventType::HeroUp:
                    mFloaters.push_back({e.pos, 0, "Back on their feet", GREEN});
                    sound(Sfx::Heal);
                    break;
                case EventType::Heal:
                    burst(e.pos, 6, 12, rgb(0xC8FFB0), rgb(0x5ACB6A), 0.8f, 0.9f, 2, -10);
                    break;
                case EventType::Food:
                    mFloaters.push_back({e.pos, 0, "+" + number(e.value) + " food", GOLD});
                    sound(Sfx::Food, 0.8f, 0.03f);
                    break;
                case EventType::Stolen:
                    mFloaters.push_back({e.pos, 0, "-" + number(e.value) + " food!", RED});
                    sound(Sfx::Stolen);
                    break;
                case EventType::FireOut:
                    burst(e.pos, 6, 26, rgb(0xD8D8E0), rgb(0x6A6A78), 0.7f, 1.6f, 2, -9);
                    mFloaters.push_back({e.pos, 0, "The fire went out", BLUE});
                    sound(Sfx::FireOut);
                    break;
                case EventType::FireLit:
                    burst(e.pos, 4, 24, rgb(0xFFE27A), rgb(0xE8442A), 1.6f, 0.8f, 2, -6);
                    sound(Sfx::FireLit);
                    break;
                case EventType::RainStart:
                    banner("Rain!", "Fires go out and gear gets wet.", BLUE);
                    break;
                case EventType::RainStop:
                    mFloaters.push_back({g.heroes[0].pos, 0, "The rain has stopped", BLUE});
                    break;
                case EventType::NightStart:
                    banner("Night " + std::to_string(g.day) + ": " + nightName(g.day), nightHint(g.day), rgb(0xC9B6FF));
                    sound(Sfx::Night, 1, 0);
                    break;
                case EventType::Hungry:
                    mFloaters.push_back({g.heroes[0].pos, 0, "Not enough food! Everyone is weaker.", RED});
                    break;
                case EventType::DawnStart:
                    sound(Sfx::Dawn, 1, 0);
                    break;
                case EventType::Ability: {
                    HeroId id = HeroId(e.id);
                    sound(id == HeroId::Guitarist ? Sfx::Song : id == HeroId::Cook ? Sfx::Heal : id == HeroId::Angler ? Sfx::Splash : Sfx::Ability);
                    if (id == HeroId::Guitarist)
                        for (int32_t i = 0; i < 28; i++)
                        {
                            float a = float(i) * 0.224f;
                            mParticles.push_back({e.pos, Vec{std::cos(a), std::sin(a)} * 6, 14, 0, 0, 0.9f, 0.9f, i % 2 ? rgb(0xFF8ACB) : rgb(0xC9A6FF), 3});
                        }
                    if (id == HeroId::Navigator)
                        for (const auto& h : g.heroes)
                            burst(h.pos, 2, 10, rgb(0xFFF0A0), rgb(0x6CC4F5), 2, 0.5f, 2, 2);
                    if (id == HeroId::Angler)
                        for (int32_t i = 0; i < 32; i++)
                            mParticles.push_back({e.pos + g.heroes[0].facing * 0, Vec{}, 12, 0, 0, 0.35f, 0.35f, rgb(0xE8F8FF), 1});
                    break;
                }
                case EventType::Build:
                    burst(e.pos, 2, 10, rgb(0xD8B07A), rgb(0x7A5034), 1.4f, 0.4f, 2);
                    sound(Sfx::Build);
                    break;
                case EventType::CampMade:
                    if (e.value > 0)
                        mFloaters.push_back({inView(e.pos), 0, "Too dark to go on. We camp here!", RED});
                    else
                        banner("This is the place", "Backpacks off! Give everyone a job.", GOLD);
                    burst(e.pos, 4, 30, rgb(0xE8D8B8), rgb(0x8A7A58), 2.4f, 0.7f, 2);
                    sound(Sfx::Build);
                    break;
                case EventType::JobDone: {
                    static const char* said[] = {"The tent is up!", "Dinner is ready!", "The latrine is dug!", "The fence is up!"};
                    mFloaters.push_back({inView(e.pos), 0, said[e.id], GREEN});
                    burst(e.pos, 8, 20, rgb(0xFFF0A0), rgb(0x8CE07A), 1.8f, 0.8f, 2, 4);
                    if (!mSave.muted)
                        mPlatform.play(Sfx::Heal, 0.8f, 1.2f);
                    break;
                }
                case EventType::CaughtShort:
                    mFloaters.push_back({inView(e.pos), 0, std::string(def(HeroId(e.id)).name) + " has to go! There is no latrine.", GOLD});
                    sound(Sfx::Stolen, 0.6f);
                    break;
                case EventType::BuildBroken:
                    burst(e.pos, 6, 18, rgb(0xD8B07A), rgb(0x5E3E2A), 2.4f, 0.6f, 2);
                    sound(Sfx::Break);
                    break;
                case EventType::TentHit:
                    burst(e.pos, 14, 5, rgb(0xFFB07A), rgb(0xA8422A), 1.8f, 0.4f, 2);
                    if (distance(e.pos, g.campPos()) < 0.1f)
                        mTentFlash = 0.25f;
                    sound(Sfx::Hit, 0.7f, 0.2f);
                    break;
                case EventType::Slam:
                    burst(e.pos, 2, 30, rgb(0xE8D8B8), rgb(0x7A6A58), 3.4f, 0.6f, 2);
                    mShake = std::max(mShake, 4.0f);
                    sound(Sfx::Slam, 0.9f);
                    break;
                case EventType::Splash:
                    burst(e.pos, 2, 34, rgb(0xC8E8F8), rgb(0x3A2A58), 3, 0.7f, 2);
                    sound(Sfx::Splash);
                    break;
                case EventType::Roar:
                    mShake = 6;
                    sound(Sfx::Roar, 1, 0);
                    break;
                case EventType::Boss:
                    banner(def(EnemyId(e.id)).name, EnemyId(e.id) == EnemyId::Kraken ? "It wants the hats back." : "\"Which of ye brought HONEY?\"", RED);
                    mShake = 8;
                    sound(Sfx::Roar, 1, 0);
                    break;
                case EventType::Stun:
                    mFloaters.push_back({e.pos, 0, "Clang!", GOLD});
                    break;
                case EventType::Shoot:
                    sound(Sfx::Shoot, 0.4f);
                    break;
                case EventType::Cooler:
                    burst(e.pos, 12, 26, rgb(0xFFFFFF), rgb(0x8AD8FF), 1.6f, 1, 2, 3);
                    break;
                case EventType::Won:
                    sound(Sfx::Win, 1, 0);
                    break;
                case EventType::Lost:
                    sound(Sfx::Lose, 1, 0);
                    break;
            }
        }
        g.events.clear();
    }

    void Client::burst(Vec pos, float z, int32_t count, Colour a, Colour b, float speed, float life, float size, float gravity)
    {
        auto r = [&] { return float(mRng() % 1000) / 1000; };
        for (int32_t i = 0; i < count && mParticles.size() < 700; i++)
        {
            float angle = r() * 6.2832f, v = speed * (0.3f + r() * 0.7f), l = life * (0.6f + r() * 0.6f);
            mParticles.push_back(
                {pos, Vec{std::cos(angle), std::sin(angle)} * v, z, 10 + r() * 24 * std::min(1.0f, speed), gravity * 6, l, l, mix(a, b, r()), size});
        }
    }

    void Client::updateParticles(float dt)
    {
        for (auto& p : mParticles)
        {
            p.pos = p.pos + p.vel * dt;
            p.vz -= p.gravity * dt;
            p.z += p.vz * dt;
            if (p.z < 0)
            {
                p.z = 0;
                p.vz *= -0.3f;
                p.vel = p.vel * 0.6f;
            }
            p.life -= dt;
        }
        mParticles.erase(std::remove_if(mParticles.begin(), mParticles.end(), [](const Particle& p) { return p.life <= 0; }), mParticles.end());
        for (auto& f : mFloaters)
            f.age += dt;
        mFloaters.erase(std::remove_if(mFloaters.begin(), mFloaters.end(), [](const Floater& f) { return f.age > (f.text.size() > 4 ? 1.6f : 0.8f); }),
                        mFloaters.end());
    }

    void Client::updateLoops()
    {
        const bool on = !mSave.muted;
        const bool playing = mAt == Screen::Play && mGame && !mPaused;
        float fire = mAt == Screen::Title ? 0.5f : 0;
        if (playing)
            for (const auto& f : mGame->fires)
                if (f.lit)
                    fire = std::max(fire, 1 - distance(f.pos, toWorld(WIDTH / 2, HEIGHT / 2)) / 9);
        const bool night = playing && mGame->phase == Phase::Night;
        mPlatform.setLoop(Sfx::LoopFire, on ? fire * 0.7f : 0);
        mPlatform.setLoop(Sfx::LoopRain, on && playing && mGame->raining ? 0.8f : 0);
        mPlatform.setLoop(Sfx::LoopNight, on && (night || mAt == Screen::Title) ? 0.6f : 0);
        mPlatform.setLoop(Sfx::LoopWaves, on ? 0.35f : 0);
    }

    // ---------------------------------------------------------------- hud

    void Client::heroCard(int32_t index, int32_t y)
    {
        Game& g = *mGame;
        const Hero& h = g.heroes[size_t(index)];
        const HeroDef& d = def(h.id);
        const int32_t x = 6, w = 146;
        const bool chosen = mSelected == index;
        panel(x, y, w, 50, 215);
        if (chosen || mSelected < 0)
            mScreen.frame(x, y, w, 50, chosen ? GOLD : withAlpha(GOLD, 90));

        mScreen.blit(mArt.portraits[size_t(h.id)], x + 3, y + 3, false, h.down ? 0.35f : 1.0f, h.hurtAnim > 0 ? RED : 0);
        if (h.down)
            drawTextCentred(mScreen, x + 25, y + 21, "DOWN", RED);
        drawText(mScreen, x + 5, y + 5, std::to_string(index + 1), CREAM);
        if (mInput.pressed && hover(x, y, 48, 50))
        {
            mTaken = true;
            mSelected = chosen ? -1 : index;
            click();
        }

        const int32_t bx = x + 51, bw = w - 56;
        drawText(mScreen, bx, y + 4, d.name, CREAM);
        if (h.bushTime > 0)
            drawText(mScreen, bx + textWidth(d.name) + 5, y + 4, "Bushes", RED);
        else if (h.job != JobId::Count)
            drawText(mScreen, bx + textWidth(d.name) + 5, y + 4, def(h.job).name, GOLD);
        std::string hp = std::to_string(int32_t(std::ceil(h.hp)));
        drawText(mScreen, x + w - 5 - textWidth(hp), y + 4, hp, SOFT);
        float part = h.hp / h.maxHp;
        mScreen.rect(bx, y + 14, bw, 6, DARK);
        mScreen.rect(bx + 1, y + 15, int32_t(float(bw - 2) * part), 4, part > 0.5f ? rgb(0x6CCB5F) : part > 0.25f ? rgb(0xF2B63C) : rgb(0xE8503E));
        mScreen.rect(bx, y + 21, bw, 4, DARK);
        mScreen.rect(bx + 1, y + 22, int32_t(float(bw - 2) * h.wet), 2, BLUE);

        // the ability
        const int32_t ay = y + 28, ah = 18;
        const bool ready = g.canUseAbility(index);
        const bool over = hover(bx, ay, bw, ah);
        Colour face = mAiming == index ? rgb(0xF28A3C) : ready ? rgb(over ? 0x7A5AB8 : 0x5A4490) : rgb(0x2E2844);
        mScreen.rect(bx, ay, bw, ah, face);
        if (h.cooldown > 0)
            mScreen.rect(bx, ay, int32_t(float(bw) * (1 - h.cooldown / d.cooldown)), ah, rgb(0x453A66));
        mScreen.frame(bx, ay, bw, ah, DARK);
        const char keys[] = {'Q', 'E', 'R'};
        drawText(mScreen, bx + 4, ay + 5, std::string(1, keys[index % 3]), GOLD);
        std::string label = h.cooldown > 0 ? std::to_string(int32_t(std::ceil(h.cooldown))) + "s" : d.ability;
        if (textWidth(label) > bw - 18)
            label = label.substr(label.find(' ') + 1);
        drawText(mScreen, bx + 14, ay + 5, label, ready ? CREAM : SOFT);
        if (mInput.pressed && over)
        {
            mTaken = true;
            if (ready)
            {
                const bool aims = h.id == HeroId::FireStarter || h.id == HeroId::TentPoles || h.id == HeroId::Angler;
                if (aims)
                    mAiming = mAiming == index ? -1 : index;
                else
                    g.useAbility(index, h.pos);
            }
            click();
        }
        if (over)
        {
            auto lines = wrap(d.abilityText, 180);
            int32_t th = int32_t(lines.size()) * 10 + 20;
            panel(x + w + 4, y, 192, th);
            drawText(mScreen, x + w + 10, y + 5, d.ability, GOLD);
            drawWrapped(mScreen, x + w + 10, y + 16, 180, d.abilityText, CREAM);
        }
    }

    void Client::giveJob(int32_t hero, JobId job)
    {
        Game& g = *mGame;
        const bool leave = g.heroes[size_t(hero)].job == job;
        g.assign(hero, leave ? JobId::Count : job);
        // Hand the controls back, or the next click would call them away again
        if (!leave && mSelected == hero)
            mSelected = -1;
        click();
    }

    void Client::campPanel()
    {
        const int32_t x = 6, y = 168, w = 146;
        panel(x, y, w, 84, 215);
        drawText(mScreen, x + 6, y + 6, "Backpacks on", GOLD);
        drawWrapped(mScreen, x + 6, y + 18, w - 12, "Walk to a place you like and put up the camp.", CREAM);
        const Site site = mGame->siteAt(mGame->heroes[size_t(selected().front())].pos.tile());
        drawText(mScreen,
                 x + 6,
                 y + 41,
                 site == Site::Lakeside ? "Here: by the lake" : site == Site::Woods ? "Here: in the woods" : "Here: open ground",
                 site == Site::Lakeside ? BLUE : site == Site::Woods ? GREEN : SOFT);
        if (button(x + 6, y + 54, w - 12, 24, mCamping ? "Cancel" : "Camp here... (V)", 'v', true, !mCamping))
            mCamping = !mCamping;
    }

    void Client::jobPanel()
    {
        Game& g = *mGame;
        if (!g.campMade)
            return campPanel();
        const int32_t x = 6, y = 168, w = 146, row = 26;
        panel(x, y, w, 14 + row * int32_t(JobId::Count), 215);
        drawText(mScreen, x + 5, y + 4, "Camp jobs", SOFT);
        const char keys[] = {'t', 'f', 'g', 'b'};
        for (int32_t i = 0; i < int32_t(JobId::Count); i++)
        {
            const JobId id = JobId(i);
            const JobDef& d = def(id);
            const int32_t ry = y + 13 + i * row;
            const bool done = g.job(id).done;
            drawText(mScreen, x + 5, ry + 3, std::string(1, char(keys[i] - 32)), done ? SOFT : GOLD);
            drawText(mScreen, x + 14, ry + 3, d.name, done ? SOFT : CREAM);

            // How long the people at it still need
            float rate = 0;
            bool staffed = false;
            for (const auto& h : g.heroes)
                if (h.job == id)
                {
                    staffed = true;
                    rate += g.jobRate(h, id);
                }
            std::string note;
            if (done)
                note = "";
            else if (staffed && rate <= 0)
                note = "Fire!";
            else if (staffed)
            {
                float left = (1 - g.job(id).progress) * d.seconds;
                if (id == JobId::Fence)
                    left += float(std::max(0, g.fenceSections() - g.fenceStanding() - 1)) * d.seconds;
                note = std::to_string(int32_t(std::ceil(left / rate))) + "s";
            }
            const int32_t bw = done ? 60 : 36;
            mScreen.rect(x + 5, ry + 14, bw, 6, DARK);
            mScreen.rect(x + 6, ry + 15, int32_t(float(bw - 2) * std::min(1.0f, g.jobProgress(id))), 4, done ? GREEN : GOLD);
            if (hover(x, ry, 68, row))
            {
                auto lines = wrap(d.text, 180);
                panel(x + w + 4, ry, 192, 20 + int32_t(lines.size()) * 10);
                drawText(mScreen, x + w + 10, ry + 5, d.name, GOLD);
                drawWrapped(mScreen, x + w + 10, ry + 16, 180, d.text, CREAM);
                if (mInput.pressed)
                    mTaken = true;
            }
            if (done)
            {
                drawText(mScreen, x + 74, ry + 8, "Done", GREEN);
                continue;
            }
            if (!note.empty())
                drawText(mScreen, x + 45, ry + 13, note, rate > 0 ? SOFT : RED);

            for (int32_t n = 0; n < int32_t(g.heroes.size()) && n < 3; n++)
            {
                const Hero& h = g.heroes[size_t(n)];
                const int32_t fx = x + 69 + n * 25, fy = ry + 1;
                const bool on = h.job == id, can = g.canAssign(n, id), over = hover(fx, fy, 24, 24);
                mScreen.blit(mArt.faces[size_t(h.id)], fx + 1, fy + 1, false, on || (over && can) ? 1.0f : can ? 0.7f : 0.25f);
                mScreen.frame(fx, fy, 24, 24, on ? GOLD : over && can ? CREAM : DARK);
                if (!over)
                    continue;
                const float skill = def(h.id).skill[size_t(i)];
                std::string how = std::string(def(h.id).name) + (skill >= 2      ? ": twice as fast"
                                                                 : skill > 1     ? ": good at this"
                                                                 : skill <= 0.5f ? ": twice as slow"
                                                                 : skill < 1     ? ": not a natural"
                                                                                 : ": average");
                panel(x + w + 4, fy, textWidth(how) + 12, 18);
                drawText(mScreen, x + w + 10, fy + 5, how, skill > 1 ? GREEN : skill < 1 ? RED : CREAM);
                if (mInput.pressed)
                {
                    mTaken = true;
                    if (can)
                        giveJob(n, id);
                }
            }

            if (key(keys[i]))
            {
                // Whoever is picked, or else the best one without a job
                int32_t who = mSelected;
                if (who < 0)
                    for (int32_t n = 0; n < int32_t(g.heroes.size()); n++)
                    {
                        const Hero& h = g.heroes[size_t(n)];
                        if (h.job == JobId::Count && g.canAssign(n, id) &&
                            (who < 0 || def(h.id).skill[size_t(i)] > def(g.heroes[size_t(who)].id).skill[size_t(i)]))
                            who = n;
                    }
                if (who >= 0 && g.canAssign(who, id))
                    giveJob(who, id);
            }
        }
    }

    void Client::minimap()
    {
        const Game& g = *mGame;
        const int32_t half = Map::SIZE, x0 = WIDTH - half * 2 - 8, y0 = HEIGHT - half - 8;
        panel(x0 - 3, y0 - 3, half * 2 + 6, half + 6, 215);
        const Colour tones[] = {rgb(0x6C9444), rgb(0x3E6234), rgb(0xA9855A), rgb(0xD6BC82), rgb(0x55A8B4), rgb(0x276F8E)};
        for (int32_t py = 0; py < half; py++)
            for (int32_t px = 0; px < half * 2; px++)
            {
                float sx = float(px - half) + 0.5f, sy = float(py) * 2 + 1;
                Misc::Point p(int32_t(std::floor((sx + sy) / 2)), int32_t(std::floor((sy - sx) / 2)));
                if (g.map->inside(p))
                    mScreen.put(x0 + px, y0 + py, tones[size_t(g.map->ground(p))]);
            }
        auto dot = [&](Vec v, Colour c, int32_t size) {
            mScreen.rect(x0 + half + int32_t(v.x - v.y) - size / 2, y0 + int32_t(v.x + v.y) / 2 - size / 2, size, size, c);
        };
        for (const auto& s : g.map->spots)
            if (!s.used && s.type != SpotType::OldFire)
                dot(s.pos,
                    s.type == SpotType::Cooler    ? rgb(0xFFFFFF)
                    : s.type == SpotType::Fishing ? rgb(0xBFF3FF)
                                                  : rgb(0xE05AC8),
                    s.type == SpotType::Cooler ? 3 : 2);
        for (const auto& f : g.fires)
            dot(f.pos, f.lit ? rgb(0xFF9A2E) : rgb(0x4A4A58), 2);
        for (const auto& e : g.enemies)
            if (e.awake || def(e.type).boss)
                dot(e.pos, rgb(0xE8382E), def(e.type).boss ? 4 : 2);
        if (g.campMade)
            dot(g.campPos(), rgb(0xFF7A2A), 4);
        for (const auto& h : g.heroes)
            dot(h.pos, h.down ? RED : CREAM, 2);
    }

    void Client::hud()
    {
        Game& g = *mGame;
        for (int32_t i = 0; i < int32_t(g.heroes.size()); i++)
            heroCard(i, 6 + i * 54);

        jobPanel();

        // the clock
        const int32_t cw = 190, cx = WIDTH / 2 - cw / 2;
        const bool night = g.phase == Phase::Night;
        panel(cx, 5, cw, 30, 215);
        std::string when = (night ? "Night " : "Day ") + std::to_string(g.day) + " of " + std::to_string(DAYS);
        drawText(mScreen, cx + 24, 9, when, CREAM);
        std::string where = def(g.map->biome).name;
        drawText(mScreen, cx + cw - 8 - textWidth(where), 9, where, SOFT);
        float passed = std::clamp(1 - g.phaseTime / g.phaseTotal, 0.0f, 1.0f);
        mScreen.rect(cx + 24, 21, cw - 32, 7, DARK);
        const bool dusk = !night && g.phaseTime < Game::DUSK_WARNING;
        Colour fill = night ? rgb(0x7A6AD0) : dusk ? (std::fmod(mClock, 0.6f) < 0.3f ? rgb(0xFF7A3C) : rgb(0xD85A3C)) : rgb(0xFFC94A);
        mScreen.rect(cx + 25, 22, int32_t(float(cw - 34) * passed), 5, fill);
        mScreen.blit(night ? mArt.moonIcon : mArt.sunIcon, cx + 4, 12);

        if (const Enemy* b = g.boss())
        {
            panel(cx - 40, 38, cw + 80, 18, 215);
            mScreen.rect(cx - 36, 42, cw + 72, 10, DARK);
            mScreen.rect(cx - 35, 43, int32_t(float(cw + 70) * std::max(0.0f, b->hp / b->maxHp)), 8, rgb(0xC83248));
            drawTextCentred(mScreen, WIDTH / 2, 43, def(b->type).name, CREAM);
        }
        else if (night && g.isBossNight())
            drawTextCentred(mScreen, WIDTH / 2, 40, "Something big is coming", RED);

        // food, tent, weather
        const int32_t rx = WIDTH - 118;
        panel(rx, 5, 112, 44, 215);
        mScreen.blit(mArt.foodIcon, rx + 5, 9);
        drawText(mScreen, rx + 24, 9, std::to_string(g.food), GOLD, 2);
        if (g.phase == Phase::Day)
        {
            std::string need = std::to_string(g.heroes.size()) + " at dusk";
            drawText(mScreen, rx + 106 - textWidth(need), 14, need, g.food < int32_t(g.heroes.size()) ? RED : SOFT);
        }
        else if (g.hungry)
            drawText(mScreen, rx + 106 - textWidth("Hungry!"), 14, "Hungry!", RED);
        drawText(mScreen, rx + 6, 33, "Tent", mTentFlash > 0 ? RED : CREAM);
        mScreen.rect(rx + 32, 33, 74, 8, DARK);
        float tent = std::clamp(g.tentHp / g.tentMaxHp, 0.0f, 1.0f);
        mScreen.rect(rx + 33, 34, int32_t(72 * tent), 6, tent > 0.5f ? rgb(0xE0803A) : rgb(0xE8503E));
        if (g.raining)
        {
            panel(rx - 26, 5, 24, 24, 215);
            mScreen.blit(mArt.rainIcon, rx - 22, 9);
        }

        // tricks collected so far
        int32_t bx = WIDTH - 34, by = 54;
        for (int32_t i = 0; i < int32_t(BoonId::Count); i++)
        {
            int32_t n = g.stacks(BoonId(i));
            if (!n)
                continue;
            mScreen.blit(mArt.boonIcons[i], bx, by);
            if (n > 1)
                drawText(mScreen, bx + 20, by + 19, std::to_string(n), CREAM);
            if (hover(bx, by, 28, 28))
            {
                auto lines = wrap(def(BoonId(i)).text, 160);
                panel(bx - 178, by, 174, 20 + int32_t(lines.size()) * 10);
                drawText(mScreen, bx - 172, by + 5, def(BoonId(i)).name, GOLD);
                drawWrapped(mScreen, bx - 172, by + 16, 160, def(BoonId(i)).text, CREAM);
            }
            bx -= 30;
            if (bx < WIDTH - 126)
            {
                bx = WIDTH - 34;
                by += 30;
            }
        }

        minimap();

        // defences
        const Bitmap* pictures[] = {&mArt.fence.image, &mArt.citronella.image, &mArt.cans.image};
        const char keys[] = {'Z', 'X', 'C'};
        for (int32_t i = 0; i < int32_t(BuildId::Count); i++)
        {
            const BuildDef& d = def(BuildId(i));
            const int32_t w = 74, h = 36, x = WIDTH / 2 - 115 + i * 78, y = HEIGHT - h - 6;
            const bool afford = g.food >= d.cost && g.campMade;
            const bool over = hover(x, y, w, h);
            panel(x, y, w, h, 215);
            if (mPlacing == i)
                mScreen.frame(x, y, w, h, GOLD);
            else if (over && afford)
                mScreen.frame(x, y, w, h, CREAM);
            // the picture is taller than the box, show its upper part
            Bitmap icon(28, 30);
            icon.blit(*pictures[i], 14 - pictures[i]->w / 2, pictures[i]->h > 30 ? 0 : 15 - pictures[i]->h / 2);
            mScreen.blit(icon, x + 3, y + 3, false, afford ? 1.0f : 0.35f);
            drawText(mScreen, x + 34, y + 6, std::string(1, keys[i]), GOLD);
            mScreen.blit(mArt.foodIcon, x + 32, y + 17, false, afford ? 1.0f : 0.35f);
            drawText(mScreen, x + 50, y + 21, std::to_string(d.cost), afford ? CREAM : g.campMade ? RED : SOFT);
            if (over)
            {
                int32_t tw = std::max(textWidth(d.name), textWidth(d.text)) + 12;
                int32_t tx = x + w / 2 - tw / 2;
                panel(tx, y - 32, tw, 29);
                drawText(mScreen, tx + 6, y - 28, d.name, GOLD);
                drawText(mScreen, tx + 6, y - 17, d.text, CREAM);
                if (mInput.pressed)
                {
                    mTaken = true;
                    if (afford)
                        mPlacing = mPlacing == i ? -1 : i;
                    click();
                }
            }
        }

        if (button(6, HEIGHT - 24, 48, 18, "Pause"))
            mPaused = true;
        if (g.phase == Phase::Day && button(58, HEIGHT - 24, 94, 18, "Skip to night", 'n', !g.isPaused()))
            g.skipToNight();
        if (mSelected >= 0 && button(6, HEIGHT - 46, 146, 18, "Select everyone (Tab)"))
            mSelected = -1;

        if (mBannerTime > 0 && !g.isPaused())
        {
            float a = std::min({1.0f, mBannerTime, (4 - mBannerTime) * 4});
            uint32_t alpha = uint32_t(std::clamp(a, 0.0f, 1.0f) * 255);
            const int32_t size = textWidth(mBanner, 3) > 330 ? 2 : 3;
            drawTextCentred(mScreen, WIDTH / 2, size == 3 ? 68 : 74, mBanner, withAlpha(mBannerColour, alpha), size);
            drawTextCentred(mScreen, WIDTH / 2, 95, mBannerBelow, withAlpha(CREAM, alpha));
        }
        else if (!g.isPaused())
            tips();
    }

    void Client::tips()
    {
        const Game& g = *mGame;
        std::string text;
        if (mPlacing >= 0)
            text = "Click a tile near the tent. Right click or Esc to stop.";
        else if (mAiming >= 0)
            text = "Click where to use " + std::string(def(g.heroes[size_t(mAiming)].id).ability) + ".";
        else if (mCamping)
        {
            const Misc::Point tile = campTile();
            const Site site = g.siteAt(tile);
            text = !g.map->canCamp(tile)     ? "The tent needs open, dry ground."
                   : !g.canMakeCamp(tile)    ? "Too far away. Walk there first."
                   : site == Site::Lakeside ? "By the lake: easy digging, more mosquitoes."
                   : site == Site::Woods    ? "In the woods: roots in the ground, more raccoons, fewer mosquitoes."
                                            : "Open ground: no surprises.";
        }
        else if (!g.campMade && g.phase == Phase::Day)
            text = g.phaseTime < 40                                ? "It's getting late. Put up the camp!"
                   : g.time < 8 || g.day > 1 || g.heroes[0].moving ? "Click to walk. Backpacks are heavy, so you are a bit slower."
                                                                   : "Found a good place? Press \"Camp here\" on the left.";
        else if (g.phase == Phase::Day && g.phaseTime < Game::DUSK_WARNING && distance(g.heroes[0].pos, g.campPos()) > 8)
            text = "It's getting dark. Go back to the tent!";
        else if (g.phase == Phase::Day && g.phaseTime < 40 && !g.tentUp() &&
                 std::none_of(g.heroes.begin(), g.heroes.end(), [](const Hero& h) { return h.job == JobId::Tent; }))
            text = "The tent is still in its bag! Give someone the job.";
        else if (g.day == 1 && g.phase == Phase::Day && mTip == 0 && !g.tentUp() &&
                 std::all_of(g.heroes.begin(), g.heroes.end(), [](const Hero& h) { return h.job == JobId::Count; }))
            text = "Camp jobs, on the left: tap a face to give that friend the job.";
        else if (g.day == 1 && g.phase == Phase::Day)
        {
            // One hint after another, each stays until it has been followed
            const bool away = std::any_of(g.heroes.begin(), g.heroes.end(), [&](const Hero& h) { return distance(h.pos, g.campPos()) > 6; });
            if (mTip == 0 && away)
                mTip = 1;
            if (mTip == 1 && g.foodFound > 0)
                mTip = 2;
            if (mTip == 0)
                text = "Click to walk. Everyone without a job comes along.";
            else if (mTip == 1)
                text = "Stop next to berries, mushrooms or bubbles in the water to gather food.";
            else
                text = "White dots on the map are lost coolers. They hold camp tricks.";
        }
        else if (g.day == 1 && g.phase == Phase::Night && g.structures.empty() && g.food >= 3)
            text = "Spend food on defences: Z, X or C, then click near the tent.";
        if (text.empty())
            return;
        int32_t w = textWidth(text) + 16;
        mScreen.rect(WIDTH / 2 - w / 2, HEIGHT - 66, w, 16, withAlpha(DARK, 190));
        drawTextCentred(mScreen, WIDTH / 2, HEIGHT - 62, text, CREAM);
    }

    // ---------------------------------------------------------------- choices

    void Client::offerScreen()
    {
        Game& g = *mGame;
        dim(150);
        drawTextCentred(mScreen, WIDTH / 2, 62, g.phase == Phase::Dawn ? "You made it to morning!" : "You found a lost cooler!", GOLD, 3);
        drawTextCentred(mScreen, WIDTH / 2, 92, "Pick a camp trick. It lasts for the rest of the trip.", CREAM);
        const int32_t w = 176, h = 128, n = int32_t(g.offer.size());
        for (int32_t i = 0; i < n; i++)
        {
            const BoonDef& d = def(g.offer[size_t(i)]);
            int32_t x = WIDTH / 2 - (n * (w + 12) - 12) / 2 + i * (w + 12), y = 116;
            bool over = hover(x, y, w, h);
            panel(x, y - (over ? 3 : 0), w, h);
            if (over)
                mScreen.frame(x, y - 3, w, h, GOLD);
            int32_t cy = y - (over ? 3 : 0);
            mScreen.blitScaled(mArt.boonIcons[size_t(g.offer[size_t(i)])], x + w / 2 - 28, cy + 8, 2);
            drawTextCentred(mScreen, x + w / 2, cy + 72, d.name, GOLD);
            drawWrapped(mScreen, x + 10, cy + 88, w - 20, d.text, CREAM, true);
            if ((mInput.pressed && over) || key(char('1' + i)))
            {
                mTaken = true;
                mPlatform.play(Sfx::Food, mSave.muted ? 0.0f : 1.0f, 1);
                g.pickBoon(size_t(i));
                return;
            }
        }
    }

    void Client::dawnScreen()
    {
        Game& g = *mGame;
        dim(150);
        panel(70, 40, 500, 282, 250);
        drawTextCentred(mScreen, WIDTH / 2, 52, "Morning of day " + std::to_string(g.day + 1), GOLD, 2);
        std::string left = std::to_string(DAYS - g.day);
        drawTextCentred(mScreen, WIDTH / 2, 72, left + (left == "1" ? " night to go. " : " nights to go. ") + "Tonight: " + nightName(g.day + 1) + ".", CREAM);

        mScreen.blit(mArt.foodIcon, WIDTH / 2 - 40, 88);
        drawText(mScreen, WIDTH / 2 - 20, 88, std::to_string(g.food) + " food", GOLD, 1);
        drawText(mScreen, WIDTH / 2 - 20, 98, "to spend", SOFT, 1);

        const bool hurt = std::any_of(g.heroes.begin(), g.heroes.end(), [](const Hero& h) { return h.hp < h.maxHp; });
        auto cost = [](const char* text, int32_t food) { return std::string(text) + " (" + std::to_string(food) + ")"; };
        if (button(86, 116, 150, 24, cost("Mend the tent", Game::REPAIR_COST), 'z', g.food >= Game::REPAIR_COST && g.tentHp < g.tentMaxHp))
            g.repairTent();
        if (button(245, 116, 150, 24, cost("Big breakfast", Game::PATCH_COST), 'x', g.food >= Game::PATCH_COST && hurt))
            g.patchUp();
        if (button(404, 116, 150, 24, cost("Another trick", g.trickCost()), 'c', g.food >= g.trickCost()))
        {
            g.buyTrick();
            return;
        }
        drawTextCentred(mScreen, 161, 144, "Tent " + std::to_string(int32_t(g.tentHp / g.tentMaxHp * 100)) + "%, mends 40%", SOFT);
        drawTextCentred(mScreen, 320, 144, hurt ? "Everyone back to full health" : "Everyone is in good shape", SOFT);
        drawTextCentred(mScreen, 479, 144, "Pick one more of three", SOFT);

        drawTextCentred(mScreen, WIDTH / 2, 166, "Where do we camp next?", CREAM, 2);
        for (size_t i = 0; i < g.routes.size(); i++)
        {
            const BiomeDef& d = def(g.routes[i]);
            int32_t x = 86 + int32_t(i) * 238, y = 190, w = 230, h = 118;
            bool over = hover(x, y, w, h);
            // a little view of the place
            static const uint32_t skies[] = {0xF2B880, 0xB8C8A0, 0xA8D0E8, 0x8A8AC0};
            Bitmap view(w - 8, 66, rgb(skies[size_t(g.routes[i])]));
            view.rect(0, 40, w - 8, 26, rgb(0x5C8A40));
            switch (g.routes[i])
            {
                case BiomeId::BerryWoods:
                    for (int32_t t = 0; t < 8; t++)
                        view.blit(mArt.pines[size_t(t % 4)].image, t * 30 - 14, -22 + (t % 3) * 5);
                    view.blit(mArt.berries.image, 66, 38);
                    view.blit(mArt.berries.image, 130, 36);
                    view.blit(mArt.enemies[size_t(EnemyId::Bear)][0].image, 160, 16);
                    break;
                case BiomeId::ReedyMarsh:
                    view.rect(0, 36, w, 30, rgb(0x55A8B4));
                    for (int32_t t = 0; t < 14; t++)
                        view.blit(mArt.reeds.image, t * 17 - 4, 20 + (t * 7) % 14);
                    for (int32_t t = 0; t < 5; t++)
                        view.blit(mArt.enemies[size_t(EnemyId::Mosquito)][size_t(t % 2)].image, 30 + t * 38, 4 + (t * 11) % 17);
                    break;
                case BiomeId::GullRocks:
                    view.rect(0, 42, w, 24, rgb(0xCFC0A0));
                    for (int32_t t = 0; t < 6; t++)
                        view.blit(mArt.rocks[size_t(t % 2)].image, t * 40 - 6, 22 + (t * 5) % 12);
                    for (int32_t t = 0; t < 3; t++)
                        view.blit(mArt.enemies[size_t(EnemyId::Gull)][size_t(t % 2)].image, 20 + t * 70, 2 + (t * 9) % 14);
                    view.blit(mArt.cooler.image, 100, 34);
                    break;
                default:
                    view.rect(0, 40, w, 26, rgb(0x2A6070));
                    view.blit(mArt.ship.image, 58, -20);
                    view.blit(mArt.cooler.image, 26, 36);
                    view.blit(mArt.cooler.image, 176, 34);
                    break;
            }
            mScreen.rect(x, y, w, h, over ? rgb(0x4A3E74) : rgb(0x362C58));
            mScreen.blit(view, x + 4, y + 4);
            mScreen.frame(x, y, w, h, over ? GOLD : EDGE);
            drawTextCentred(mScreen, x + w / 2, y + 76, d.name, GOLD, 2);
            drawTextCentred(mScreen, x + w / 2, y + 98, d.text, CREAM);
            if ((mInput.pressed && over) || key(char('1' + int32_t(i))))
            {
                mTaken = true;
                click();
                g.nextDay(i);
                banner("Day " + std::to_string(g.day), std::string(def(g.map->biome).name) + ". Where do we camp?", GOLD);
                return;
            }
        }
    }

    void Client::endScreen()
    {
        finishRun();
        const Game& g = *mGame;
        const bool won = g.phase == Phase::Won;
        dim(170);
        panel(150, 56, 340, 246, 250);
        drawTextCentred(mScreen, WIDTH / 2, 70, won ? "You survived the lake!" : "The trip is over", won ? GOLD : RED, 2);
        std::string how = won             ? "The kraken sinks. Nobody back home will believe a word of it."
                          : g.tentHp <= 0 ? "Without a tent, everyone went home. The lake keeps the pegs."
                                          : "The lake got you. The raccoons are eating your sandwiches.";
        drawTextCentred(mScreen, WIDTH / 2, 92, how, CREAM);

        for (size_t i = 0; i < g.heroes.size(); i++)
            mScreen.blit(mArt.portraits[size_t(g.heroes[i].id)], WIDTH / 2 - 74 + int32_t(i) * 52, 108, false, g.heroes[i].down ? 0.5f : 1.0f);

        const std::pair<const char*, int32_t> rows[] = {
            {"Nights survived", g.nightsSurvived()}, {"Enemies seen off", g.kills}, {"Food found", g.foodFound}, {"Badges earned", mEarned}};
        int32_t y = 162;
        for (const auto& r : rows)
        {
            std::string v = std::to_string(r.second);
            drawText(mScreen, 220, y, r.first, SOFT);
            drawText(mScreen, 420 - textWidth(v), y, v, CREAM);
            y += 13;
        }
        if (!mUnlocked.empty())
            drawTextCentred(mScreen,
                            WIDTH / 2,
                            222,
                            std::string(def(mUnlocked[0]).name) + (mUnlocked.size() > 1 ? " and " + std::string(def(mUnlocked[1]).name) + " want" : " wants") +
                                " to come along next time!",
                            GREEN);
        else
        {
            for (int32_t i = 0; i < int32_t(HeroId::Count); i++)
            {
                int32_t missing = def(HeroId(i)).badgesNeeded - mSave.badges;
                if (missing > 0)
                {
                    drawTextCentred(mScreen, WIDTH / 2, 222, std::to_string(missing) + " more badges and another friend joins you.", SOFT);
                    break;
                }
            }
        }
        if (button(170, 248, 190, 30, "Another trip", 13, true, true))
        {
            mGame.reset();
            mAt = Screen::Party;
            return;
        }
        if (button(368, 248, 102, 30, "Title", 27))
        {
            mGame.reset();
            mAt = Screen::Title;
        }
    }

    void Client::pauseScreen()
    {
        dim(150);
        panel(230, 96, 180, 160, 250);
        drawTextCentred(mScreen, WIDTH / 2, 108, "Paused", CREAM, 2);
        if (button(250, 134, 140, 24, "Keep going", 13, true, true))
            mPaused = false;
        if (button(250, 162, 140, 20, "How to play", 'h'))
            mAt = Screen::Help;
        if (button(250, 186, 140, 20, mSave.muted ? "Sound: off" : "Sound: on"))
        {
            mSave.muted = !mSave.muted;
            store();
        }
        if (button(250, 210, 140, 20, "Give up and go home"))
        {
            mPaused = false;
            mGame->tentHp = 0;
            mGame->step();
        }
    }
}
