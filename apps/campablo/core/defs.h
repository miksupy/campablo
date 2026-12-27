#pragma once
#include <cstdint>
#include <string>

/// Static data: who the friends are, what attacks them and what tricks they can learn.
namespace Camp
{
    enum class HeroId : int32_t
    {
        FireStarter,
        Navigator,
        Cook,
        TentPoles,
        Angler,
        Guitarist,
        Count
    };

    /// Work around the camp. Every day it all has to be done again.
    enum class JobId : int32_t
    {
        Tent,
        Dinner,
        Latrine,
        Fence,
        Count
    };

    struct JobDef
    {
        const char* name;
        const char* text;
        float seconds; ///< for one friend of average skill. The fence counts this for every section.
        float reach;   ///< how close to stand, in tiles
    };

    struct HeroDef
    {
        const char* name;
        const char* title;
        const char* ability;
        const char* abilityText;
        const char* quote;
        float maxHp;
        float damage;
        float range; ///< in tiles
        float attackTime;
        float speed;
        float cooldown;
        int32_t foodCost;
        int32_t badgesNeeded;
        float skill[size_t(JobId::Count)]; ///< how fast they work, 1 is average
    };

    enum class EnemyId : int32_t
    {
        Mosquito,
        Raccoon,
        Gull,
        Pike,
        Bear,
        GhostPirate,
        GhostGunner,
        BearCaptain,
        Tentacle,
        Kraken,
        Count
    };

    struct EnemyDef
    {
        const char* name;
        float maxHp;
        float damage;
        float range;
        float attackTime;
        float speed;
        float radius;
        float aggro; ///< distance at which it notices heroes by day
        bool flies;  ///< ignores obstacles and fences
        bool ghost;
        bool boss;
    };

    enum class BoonId : int32_t
    {
        DrySocks,
        LongMatches,
        Marshmallows,
        BugSpray,
        BearBell,
        TrailMix,
        SharpSticks,
        SleepingBags,
        BigCooler,
        DuctTape,
        HeadTorches,
        GhostStories,
        SecondBreakfast,
        FishingLicence,
        Count
    };

    struct BoonDef
    {
        const char* name;
        const char* text;
        int32_t maxStacks;
    };

    enum class BuildId : int32_t
    {
        Fence,
        Citronella,
        TinCans,
        Count
    };

    struct BuildDef
    {
        const char* name;
        const char* text;
        int32_t cost;
        float hp;
    };

    enum class BiomeId : int32_t
    {
        BerryWoods,
        ReedyMarsh,
        GullRocks,
        WreckCove,
        Count
    };

    struct BiomeDef
    {
        const char* name;
        const char* text;
        float digging; ///< how much longer a hole takes here
    };

    const HeroDef& def(HeroId id);
    const EnemyDef& def(EnemyId id);
    const BoonDef& def(BoonId id);
    const BuildDef& def(BuildId id);
    const BiomeDef& def(BiomeId id);
    const JobDef& def(JobId id);

    constexpr int32_t DAYS = 5;
    const char* nightName(int32_t day);
    const char* nightHint(int32_t day);
}
