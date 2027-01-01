#include "map.h"
#include <algorithm>
#include <falevelgen/mst.h>
#include <misc/assert.h>
#include <random/random.h>

namespace Camp
{
    Map::Map(Random::Rng& rng, BiomeId _biome, int32_t day) : biome(_biome), mGround(SIZE, SIZE), mProps(SIZE, SIZE)
    {
        // Trails connect all clearings, so a retry is only needed when the lake swallows one.
        for (int32_t attempt = 0; attempt < 50; attempt++)
        {
            generate(rng, day);
            if (findReachable())
                return;
        }
        message_and_abort("could not generate a map");
    }

    bool Map::walkable(Misc::Point p) const
    {
        if (!inside(p) || ground(p) == Ground::Deep)
            return false;
        Prop here = prop(p);
        return here == Prop::None || here == Prop::Reeds || here == Prop::Flowers;
    }

    bool Map::canCamp(Misc::Point p) const
    {
        for (int32_t y = -1; y <= 1; y++)
            for (int32_t x = -1; x <= 1; x++)
            {
                Misc::Point q(p.x + x, p.y + y);
                if (!reachable(q) || ground(q) == Ground::Shallow)
                    return false;
            }
        return std::none_of(spots.begin(), spots.end(), [&](const Spot& s) { return distance(s.pos, Vec::centreOf(p)) < 2.5f; });
    }

    void Map::pitchAt(Misc::Point p)
    {
        camp = p;
        for (int32_t y = -1; y <= 1; y++)
            for (int32_t x = -1; x <= 1; x++)
                mProps.get(p.x + x, p.y + y) = Prop::None;

        float nearest = 1e9f;
        for (int32_t y = 2; y < SIZE - 2; y++)
            for (int32_t x = 2; x < SIZE - 2; x++)
            {
                bool deep = true;
                for (Misc::Point d : {Misc::Point(0, 0), Misc::Point(2, 0), Misc::Point(-2, 0), Misc::Point(0, 2), Misc::Point(0, -2)})
                    deep = deep && ground(Misc::Point(x, y) + d) == Ground::Deep;
                float away = distance(Vec::centreOf(Misc::Point(x, y)), Vec::centreOf(p));
                if (deep && away < nearest)
                {
                    nearest = away;
                    krakenPos = Misc::Point(x, y);
                }
            }
    }

    void Map::carve(Misc::Point from, Misc::Point to, Random::Rng& rng)
    {
        Misc::Point p = from;
        while (p != to)
        {
            int32_t dx = to.x - p.x, dy = to.y - p.y;
            bool alongX = rng.randomInRange(0, std::abs(dx) + std::abs(dy) - 1) < std::abs(dx);
            if (alongX)
                p.x += dx > 0 ? 1 : -1;
            else
                p.y += dy > 0 ? 1 : -1;

            for (int32_t ox = 0; ox <= 1; ox++)
            {
                Misc::Point q(p.x + ox, p.y);
                if (!inside(q))
                    continue;
                mProps.get(q.x, q.y) = Prop::None;
                Ground& g = mGround.get(q.x, q.y);
                if (g == Ground::Deep)
                    g = Ground::Shallow; // a ford
                else if (g == Ground::Grass || g == Ground::Forest)
                    g = Ground::Path;
            }
        }
    }

    void Map::generate(Random::Rng& rng, int32_t day)
    {
        auto chance = [&](int32_t percent) { return rng.randomInRange(1, 100) <= percent; };
        spots.clear();
        clearings.clear();

        // The lake is a wavy band along one of the two far edges, so it is behind the camp on screen.
        const bool alongX = chance(50);
        const float phase = float(rng.randomInRange(0, 628)) / 100.0f;
        const float depth = biome == BiomeId::ReedyMarsh ? 13.0f : biome == BiomeId::WreckCove ? 12.0f : 10.0f;

        auto shore = [&](int32_t along) { return depth + 2.4f * std::sin(float(along) * 0.21f + phase) + 1.2f * std::sin(float(along) * 0.53f + phase * 2); };

        for (int32_t y = 0; y < SIZE; y++)
        {
            for (int32_t x = 0; x < SIZE; x++)
            {
                float fromShore = alongX ? float(y) - shore(x) : float(x) - shore(y);
                Ground g = Ground::Grass;
                if (fromShore < -2.2f)
                    g = Ground::Deep;
                else if (fromShore < 0)
                    g = Ground::Shallow;
                else if (fromShore < 1.8f)
                    g = Ground::Sand;
                mGround.get(x, y) = g;
                mProps.get(x, y) = Prop::None;
            }
        }

        const int32_t campAlong = rng.randomInRange(SIZE / 2 - 4, SIZE / 2 + 4);
        const int32_t campDepth = int32_t(shore(campAlong)) + 6;
        camp = alongX ? Misc::Point(campAlong, campDepth) : Misc::Point(campDepth, campAlong);
        const int32_t krakenDepth = int32_t(shore(campAlong)) - 5;
        krakenPos = alongX ? Misc::Point(campAlong, krakenDepth) : Misc::Point(krakenDepth, campAlong);

        trailhead = alongX ? Misc::Point(campAlong, SIZE - 4) : Misc::Point(SIZE - 4, campAlong);

        clearings.push_back(camp);
        for (int32_t tries = 0; tries < 400 && clearings.size() < 9; tries++)
        {
            Misc::Point p(rng.randomInRange(4, SIZE - 5), rng.randomInRange(4, SIZE - 5));
            bool ok = ground(p) == Ground::Grass;
            for (const auto& other : clearings)
                ok = ok && distance(Vec::centreOf(p), Vec::centreOf(other)) > 8.5f;
            if (ok)
                clearings.push_back(p);
        }

        // Forest everywhere that is not a clearing, thicker further from one.
        const int32_t density = biome == BiomeId::BerryWoods ? 34 : biome == BiomeId::GullRocks ? 20 : 26;
        for (int32_t y = 0; y < SIZE; y++)
        {
            for (int32_t x = 0; x < SIZE; x++)
            {
                Misc::Point p(x, y);
                Ground g = ground(p);
                if (g == Ground::Shallow && chance(biome == BiomeId::ReedyMarsh ? 30 : 9))
                    mProps.get(x, y) = Prop::Reeds;
                if (g == Ground::Sand && chance(biome == BiomeId::GullRocks ? 14 : 4) && distance(Vec::centreOf(p), Vec::centreOf(camp)) > 7)
                    mProps.get(x, y) = Prop::Rock;
                if (g != Ground::Grass)
                    continue;

                float nearest = 99;
                for (size_t i = 0; i < clearings.size(); i++)
                    nearest = std::min(nearest, distance(Vec::centreOf(p), Vec::centreOf(clearings[i])) - (i == 0 ? 3.0f : 0.0f));

                if (nearest < 3.2f)
                {
                    if (chance(7))
                        mProps.get(x, y) = Prop::Flowers;
                    continue;
                }
                mGround.get(x, y) = Ground::Forest;
                if (chance(density))
                {
                    int32_t kind = rng.randomInRange(0, 99);
                    int32_t rocks = biome == BiomeId::GullRocks ? 45 : 8;
                    mProps.get(x, y) = kind < rocks ? Prop::Rock : kind < rocks + 6 ? Prop::Stump : kind < rocks + 24 ? Prop::Birch : Prop::Pine;
                }
            }
        }

        // The dungeon generator's spanning tree picks which clearings get a trail between them.
        std::vector<std::vector<int32_t>> graph(clearings.size(), std::vector<int32_t>(clearings.size(), 0));
        for (size_t i = 0; i < clearings.size(); i++)
            for (size_t j = 0; j < clearings.size(); j++)
                graph[i][j] = int32_t(distance(Vec::centreOf(clearings[i]), Vec::centreOf(clearings[j])) * 10);
        std::vector<int32_t> parent(clearings.size(), -1);
        FALevelGen::minimumSpanningTree(graph, parent);
        for (size_t i = 1; i < clearings.size(); i++)
            carve(clearings[i], clearings[size_t(std::max(0, parent[i]))], rng);

        // The way in from the car park
        for (int32_t y = -1; y <= 1; y++)
            for (int32_t x = -1; x <= 1; x++)
                mProps.get(trailhead.x + x, trailhead.y + y) = Prop::None;
        size_t closest = 0;
        for (size_t i = 1; i < clearings.size(); i++)
            if (distance(Vec::centreOf(clearings[i]), Vec::centreOf(trailhead)) < distance(Vec::centreOf(clearings[closest]), Vec::centreOf(trailhead)))
                closest = i;
        carve(trailhead, clearings[closest], rng);

        // Nothing may grow in the tent
        for (int32_t y = -1; y <= 1; y++)
            for (int32_t x = -1; x <= 1; x++)
                mProps.get(camp.x + x, camp.y + y) = Prop::None;

        // What there is to find. Each clearing further from the camp holds something.
        int32_t coolers = biome == BiomeId::WreckCove ? 3 : biome == BiomeId::GullRocks ? 2 : 1;
        for (size_t i = clearings.size() - 1; i > 0; i--)
        {
            Vec centre = Vec::centreOf(clearings[i]);
            if (coolers > 0)
            {
                spots.push_back({SpotType::Cooler, centre});
                coolers--;
            }
            else if (i % 3 == 0)
                spots.push_back({SpotType::OldFire, centre});

            int32_t bushes = (chance(70) ? 1 : 0) + (biome == BiomeId::BerryWoods && chance(60) ? 1 : 0);
            for (int32_t b = 0; b < bushes; b++)
            {
                Misc::Point p(clearings[i].x + rng.randomInRange(-2, 2), clearings[i].y + rng.randomInRange(-2, 2));
                bool taken = p == clearings[i] || !walkable(p) || ground(p) == Ground::Shallow;
                for (const auto& s : spots)
                    taken = taken || s.pos.tile() == p;
                if (!taken)
                    spots.push_back({chance(65) ? SpotType::Berries : SpotType::Mushrooms, Vec::centreOf(p), rng.randomInRange(1, 2) + (day > 2 ? 1 : 0)});
            }
        }

        int32_t fishing = biome == BiomeId::ReedyMarsh ? 5 : 3;
        for (int32_t tries = 0; tries < 300 && fishing > 0; tries++)
        {
            Misc::Point p(rng.randomInRange(2, SIZE - 3), rng.randomInRange(2, SIZE - 3));
            if (ground(p) != Ground::Shallow || !walkable(p))
                continue;
            bool ok = true;
            for (const auto& s : spots)
                ok = ok && distance(s.pos, Vec::centreOf(p)) > 5;
            if (!ok)
                continue;
            spots.push_back({SpotType::Fishing, Vec::centreOf(p), rng.randomInRange(3, 4)});
            fishing--;
        }
    }

    bool Map::findReachable()
    {
        mReachable.assign(size_t(SIZE * SIZE), false);
        if (clearings.size() < 6 || ground(krakenPos) != Ground::Deep || !walkable(camp))
            return false;

        std::vector<Misc::Point> open = {camp};
        mReachable[size_t(camp.x + camp.y * SIZE)] = true;
        while (!open.empty())
        {
            Misc::Point p = open.back();
            open.pop_back();
            for (Misc::Point d : {Misc::Point(1, 0), Misc::Point(-1, 0), Misc::Point(0, 1), Misc::Point(0, -1)})
            {
                Misc::Point q = p + d;
                if (walkable(q) && !reachable(q))
                {
                    mReachable[size_t(q.x + q.y * SIZE)] = true;
                    open.push_back(q);
                }
            }
        }
        return std::all_of(spots.begin(), spots.end(), [&](const Spot& s) { return reachable(s.pos.tile()); });
    }
}
