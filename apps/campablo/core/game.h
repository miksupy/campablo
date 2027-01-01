#pragma once
#include "defs.h"
#include "map.h"
#include <array>
#include <memory>
#include <random/random.h>
#include <vector>

/// The rules of the game. Knows nothing about drawing, sound or input devices.
namespace Camp
{
    enum class Phase
    {
        Day,
        Night,
        Dawn, ///< survived the night, waiting for the player to pick what's next
        Won,
        Lost
    };

    /// What kind of place the camp is in
    enum class Site
    {
        Open,
        Lakeside, ///< soft ground, more mosquitoes
        Woods     ///< roots in the ground, fewer mosquitoes, more raccoons
    };

    enum class Order
    {
        None,
        Move,
        Attack
    };

    struct Hero
    {
        HeroId id = HeroId::FireStarter;
        Vec pos, facing{1, 1};
        float hp = 0, maxHp = 0;
        float wet = 0; ///< 0 is dry, 1 is soaked
        float cooldown = 0, attackTimer = 0;
        bool down = false;
        float revive = 0;

        Order order = Order::None;
        Vec target;
        Vec anchor; ///< where the hero stands guard
        int32_t targetEnemy = 0;
        std::vector<Misc::Point> path;
        float repath = 0;
        Vec manual; ///< keyboard movement, a direction

        JobId job = JobId::Count; ///< Count is no job
        bool working = false;     ///< at it right now, not on the way there
        float bushTime = 0;       ///< caught short: seconds still to spend in the bushes
        Vec bush;

        // for the renderer
        float walked = 0, attackAnim = 0, hurtAnim = 0;
        bool moving = false;
    };

    struct Enemy
    {
        int32_t id = 0;
        EnemyId type = EnemyId::Mosquito;
        Vec pos, home, facing{1, 1};
        float hp = 0, maxHp = 0;
        float damage = 0, speed = 0;
        float attackTimer = 0, windup = 0;
        float stun = 0, marked = 0;
        int32_t stolen = 0;
        bool fleeing = false;
        bool awake = false; ///< has noticed the party
        float special = 0;  ///< time to the next boss move
        float special2 = 0;
        float charge = 0; ///< > 1 while winding up, 0 to 1 while charging
        Vec chargeDir;
        std::vector<int32_t> chargeHits;
        float retreat = 0;
        float age = 0;
        std::vector<Misc::Point> path;
        float repath = 0;

        float walked = 0, hurtAnim = 0;
        bool moving = false;
    };

    struct Fire
    {
        Vec pos;
        bool lit = true;
        float heat = 1; ///< rain takes it down to 0, then the fire is out
        float relight = 0;
        float life = -1; ///< seconds left, negative for fires that stay
        float rainproof = 0;
    };

    struct Job
    {
        Vec pos;
        float progress = 0; ///< 0 to 1. For the fence, of the section being built.
        bool done = false;
    };

    struct Structure
    {
        BuildId type = BuildId::Fence;
        Misc::Point tile;
        float hp = 0, maxHp = 0;
        float cooldown = 0;
        bool homemade = false; ///< built by hand, so there is no food to get back
    };

    struct Fort
    {
        Vec pos;
        float hp = 0, maxHp = 0;
        float life = 0;
    };

    enum class ShotKind
    {
        Ember,
        Stone,
        Hook,
        Note,
        Water,
        Bullet,
        Ink
    };

    struct Shot
    {
        Vec pos, vel;
        float damage = 0, life = 0;
        bool fromHero = false;
        ShotKind kind = ShotKind::Stone;
    };

    /// A marked spot on the ground that hurts whoever still stands there when the time runs out
    struct Hazard
    {
        Vec pos;
        float radius = 1, delay = 1, total = 1, damage = 0;
        bool ink = false; ///< puts out fires
    };

    struct Pickup
    {
        Vec pos;
        int32_t food = 1;
        float age = 0;
    };

    enum class EventType
    {
        HitEnemy,
        HitHero,
        EnemyDied,
        HeroDown,
        HeroUp,
        Heal,
        Food,
        Stolen,
        FireOut,
        FireLit,
        RainStart,
        RainStop,
        NightStart,
        DawnStart,
        Ability,
        Build,
        BuildBroken,
        JobDone, ///< id is the job
        CaughtShort,
        CampMade, ///< value is 1 if night fell before anyone chose
        TentHit,
        Slam,
        Roar,
        Cooler,
        Hungry,
        Shoot,
        Splash,
        Stun,
        Boss,
        Won,
        Lost
    };

    struct Event
    {
        EventType type;
        Vec pos;
        float value = 0;
        int32_t id = 0; ///< hero or enemy type, depending on the event
    };

    class Game
    {
    public:
        static constexpr float DT = 1.0f / 60.0f;
        static constexpr float FIRE_HEAL_RADIUS = 3.0f;
        static constexpr float FIRE_LIGHT_RADIUS = 4.6f;
        static constexpr float CITRONELLA_RADIUS = 3.0f;
        static constexpr float CANS_TRIP_RADIUS = 1.6f, CANS_STUN_RADIUS = 2.4f;
        static constexpr float BUILD_RADIUS = 8.0f;
        static constexpr float DUSK_WARNING = 20.0f;
        static constexpr float DAY_LENGTH = 200.0f;
        static constexpr float CAMP_REACH = 6.0f;      ///< how far from a friend the camp can go
        static constexpr float BACKPACK_SPEED = 0.85f; ///< walking with everything on your back

        Game(uint32_t seed, const std::vector<HeroId>& party);

        void step();

        // What the player can do
        void orderMove(const std::vector<int32_t>& who, Vec where);
        void orderAttack(const std::vector<int32_t>& who, int32_t enemyId);
        void steer(const std::vector<int32_t>& who, Vec direction);
        bool useAbility(int32_t hero, Vec aim);
        bool canUseAbility(int32_t hero) const;
        bool canBuild(BuildId what, Misc::Point tile) const;
        bool build(BuildId what, Misc::Point tile);
        void skipToNight();
        /// The day starts on the trail, with everything still in the backpacks
        bool canMakeCamp(Misc::Point tile) const;
        bool makeCamp(Misc::Point tile);
        /// Give a friend a job. JobId::Count takes them off it. Any other order does too.
        void assign(int32_t hero, JobId job);
        bool canAssign(int32_t hero, JobId job) const;

        // Picking a trick. The world stands still while there is an offer.
        bool isPaused() const { return !offer.empty() || phase == Phase::Dawn || phase == Phase::Won || phase == Phase::Lost; }
        void pickBoon(size_t index);

        // Dawn
        static constexpr int32_t REPAIR_COST = 4, PATCH_COST = 5, TRICK_COST = 12;
        /// Every extra trick costs more than the last one
        int32_t trickCost() const { return TRICK_COST + 6 * mTricksBought; }
        bool repairTent();
        bool patchUp();
        bool buyTrick();
        void nextDay(size_t route);

        // Questions
        const Job& job(JobId id) const { return jobs[size_t(id)]; }
        /// Work done by one friend in a second. 0 if something is in the way, like a dead fire.
        float jobRate(const Hero& hero, JobId id) const;
        float jobProgress(JobId id) const; ///< the whole job, 0 to 1
        bool tentUp() const { return job(JobId::Tent).done; }
        int32_t fenceSections() const { return int32_t(fencePlan.size()); }
        int32_t fenceStanding() const;
        int32_t stacks(BoonId id) const { return boons[size_t(id)]; }
        bool isLit(Vec pos) const; ///< in the light of a fire or a citronella torch
        bool isSheltered(Vec pos) const;
        float heroSpeed(const Hero& hero) const;
        float nightFactor() const; ///< how much of the night bonus enemies get, 0 by day
        bool isBossNight() const { return day == 3 || day == 5; }
        const Enemy* findEnemy(int32_t id) const;
        const Enemy* boss() const;
        float dayLeft() const { return phase == Phase::Day ? phaseTime : 0; }
        Site siteAt(Misc::Point tile) const;
        Vec campPos() const { return Vec::centreOf(map->camp); }
        int32_t nightsSurvived() const { return phase == Phase::Won ? DAYS : phase == Phase::Dawn ? day : day - 1; }

        // Spawning is public so that tests can set up a scene
        Enemy& spawn(EnemyId type, Vec pos);
        void startNight();
        void setRain(bool on, float duration);
        void damageHero(Hero& hero, float amount);
        void damageEnemy(Enemy& enemy, float amount);
        void damageTent(float amount);
        void finishJob(JobId id);

        Phase phase = Phase::Day;
        int32_t day = 1;
        float phaseTime = 0;  ///< time left
        float phaseTotal = 1; ///< full length of this day or night
        double time = 0;
        int32_t food = 8;
        bool hungry = false;
        bool campMade = false;
        Site site = Site::Open;
        bool wellFed = false; ///< had a hot dinner tonight
        bool raining = false;
        float weatherTimer = 0;
        float tentHp = 0, tentMaxHp = 0;
        float bearings = 0; ///< seconds left of the Navigator's ability
        int32_t kills = 0, foodFound = 0;

        std::unique_ptr<Map> map;
        std::vector<Hero> heroes;
        std::vector<Enemy> enemies;
        std::vector<Fire> fires;
        std::vector<Structure> structures;
        std::array<Job, size_t(JobId::Count)> jobs{};
        std::vector<Misc::Point> fencePlan; ///< where the fence job puts its logs
        std::vector<Fort> forts;
        std::vector<Shot> shots;
        std::vector<Hazard> hazards;
        std::vector<Pickup> pickups;
        std::array<int32_t, size_t(BoonId::Count)> boons{};
        std::vector<BoonId> offer;
        std::vector<BiomeId> routes;
        std::vector<Event> events; ///< emptied by whoever draws the game

    private:
        struct Wave
        {
            float at;
            EnemyId type;
            int32_t count;
        };

        void startDay(BiomeId biome);
        void settle(Misc::Point tile, bool forced);
        void populateDay();
        void planNight();
        void endNight();
        void lose();
        void makeOffer();
        void addFood(int32_t amount, Vec pos);
        void emit(EventType type, Vec pos, float value = 0, int32_t id = 0) { events.push_back({type, pos, value, id}); }

        void updateWeather();
        void updateFires();
        void updateHero(Hero& hero);
        void updateSpots();
        void planJobs();
        void updateJobs();
        void updateBushes();
        /// @return the closest fence section that is still missing, or null
        const Misc::Point* nextSection(Vec from) const;
        void serveDinner();
        bool work(Hero& hero, float speed); ///< @return false if there is nothing to do
        void updateEnemy(Enemy& enemy);
        void updateBearCaptain(Enemy& enemy);
        void updateKraken(Enemy& enemy);
        void updateTentacle(Enemy& enemy);
        void updateStructures();
        void updateShots();
        void updateHazards();
        void updatePickups();
        void separate();
        void heroAttack(Hero& hero, Enemy& enemy);
        void strike(Enemy& enemy, Vec target);

        bool walkable(Vec pos) const { return map->walkable(pos.tile()); }
        Structure* fenceAt(Misc::Point tile);
        bool slide(Vec& pos, Vec delta, bool enemy);
        /// @return false if there is no way there
        bool followPath(Vec& pos, std::vector<Misc::Point>& path, float& repath, Vec target, float distance, bool enemy, Structure** blockedBy);
        Vec nearestWalkable(Vec pos) const;
        Vec randomEdgePos();
        Hero* nearestHero(Vec pos, float within);
        Enemy* enemyById(int32_t id);
        float random01() { return float(mRng.randomInRange(0, 10000)) / 10000.0f; }
        float randomRange(float a, float b) { return a + (b - a) * random01(); }
        bool chance(int32_t percent) { return mRng.randomInRange(1, 100) <= percent; }

        Random::RngMersenneTwister mRng;
        int32_t mNextId = 1;
        float mFoodFraction = 0;
        int32_t mTricksBought = 0;
        float mBushTimer = 0;
        std::vector<Wave> mWaves;
        std::vector<Enemy> mSpawned; ///< spawned during the enemy update, added after it
        bool mUpdatingEnemies = false;
    };
}
