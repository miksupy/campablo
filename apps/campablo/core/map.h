#pragma once
#include "defs.h"
#include <cmath>
#include <cstdint>
#include <misc/array2d.h>
#include <misc/simplevec2.h>
#include <vector>

namespace Random
{
    class Rng;
}

namespace Camp
{
    struct Vec
    {
        float x = 0, y = 0;

        Vec operator+(Vec o) const { return {x + o.x, y + o.y}; }
        Vec operator-(Vec o) const { return {x - o.x, y - o.y}; }
        Vec operator*(float s) const { return {x * s, y * s}; }
        float length() const { return std::sqrt(x * x + y * y); }
        Vec normalised() const
        {
            float l = length();
            return l > 0.0001f ? Vec{x / l, y / l} : Vec{};
        }
        Misc::Point tile() const { return {int32_t(std::floor(x)), int32_t(std::floor(y))}; }
        static Vec centreOf(Misc::Point p) { return {float(p.x) + 0.5f, float(p.y) + 0.5f}; }
    };

    inline float distance(Vec a, Vec b) { return (a - b).length(); }

    enum class Ground : uint8_t
    {
        Grass,
        Forest,
        Path,
        Sand,
        Shallow,
        Deep
    };

    enum class Prop : uint8_t
    {
        None,
        Pine,
        Birch,
        Rock,
        Stump,
        Reeds, ///< decoration, does not block
        Flowers
    };

    enum class SpotType
    {
        Berries,
        Mushrooms,
        Fishing,
        Cooler,
        OldFire
    };

    struct Spot
    {
        SpotType type;
        Vec pos;
        int32_t food = 0;
        float progress = 0;
        bool used = false;
    };

    class Map
    {
    public:
        static constexpr int32_t SIZE = 46;

        Map(Random::Rng& rng, BiomeId biome, int32_t day);

        bool inside(Misc::Point p) const { return mGround.pointIsValid(p.x, p.y); }
        Ground ground(Misc::Point p) const { return inside(p) ? mGround.get(p.x, p.y) : Ground::Deep; }
        Prop prop(Misc::Point p) const { return inside(p) ? mProps.get(p.x, p.y) : Prop::None; }
        /// Can something on foot stand here?
        bool walkable(Misc::Point p) const;

        /// Can something on foot get here from the camp?
        bool reachable(Misc::Point p) const { return inside(p) && mReachable[size_t(p.x + p.y * SIZE)]; }

        /// Room for a tent and nothing in the way?
        bool canCamp(Misc::Point p) const;
        /// Puts the tent at p. The kraken picks the closest deep water.
        void pitchAt(Misc::Point p);

        BiomeId biome;
        Misc::Point camp;      ///< the tent stands here. Starts out as a clearing by the lake that always has room.
        Misc::Point trailhead; ///< where the friends arrive, on the side away from the lake
        Misc::Point krakenPos; ///< deep water, close to the camp
        std::vector<Spot> spots;
        std::vector<Misc::Point> clearings;

    private:
        void carve(Misc::Point from, Misc::Point to, Random::Rng& rng);
        bool findReachable(); ///< @return true if every spot can be reached
        void generate(Random::Rng& rng, int32_t day);

        Misc::Array2D<Ground> mGround;
        Misc::Array2D<Prop> mProps;
        std::vector<bool> mReachable;
    };
}
