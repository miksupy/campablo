#include "game.h"
#include <algorithm>
#include <faworld/findpath.h>
#include <faworld/gamelevel.h>
#include <misc/assert.h>

namespace Camp
{
    namespace
    {
        constexpr float TENT_RADIUS = 1.3f;
        constexpr float SPOT_REACH = 1.6f;

        /// Lets the engine's path finder walk our map
        class PathGrid : public FAWorld::GameLevelImpl
        {
        public:
            PathGrid(const Map& map, const std::vector<Structure>* fences) : mMap(map), mFences(fences) {}
            int32_t width() const override { return Map::SIZE; }
            int32_t height() const override { return Map::SIZE; }
            bool isPassable(const Misc::Point& point, const FAWorld::Actor*) const override
            {
                if (!mMap.walkable(point))
                    return false;
                if (mFences)
                    for (const auto& s : *mFences)
                        if (s.type == BuildId::Fence && s.tile == point)
                            return false;
                return true;
            }

        private:
            const Map& mMap;
            const std::vector<Structure>* mFences;
        };

        void tick(float& timer, float dt) { timer = std::max(0.0f, timer - dt); }
    }

    Game::Game(uint32_t seed, const std::vector<HeroId>& party) : mRng(seed)
    {
        release_assert(!party.empty());
        for (HeroId id : party)
        {
            Hero h;
            h.id = id;
            h.hp = h.maxHp = def(id).maxHp;
            heroes.push_back(h);
        }
        tentHp = tentMaxHp = 320;
        startDay(BiomeId::BerryWoods);
    }

    // ---------------------------------------------------------------- days and nights

    void Game::startDay(BiomeId biome)
    {
        map = std::make_unique<Map>(mRng, biome, day);
        phase = Phase::Day;
        phaseTime = phaseTotal = DAY_LENGTH;
        enemies.clear();
        structures.clear();
        forts.clear();
        shots.clear();
        hazards.clear();
        pickups.clear();
        fires.clear();
        mWaves.clear();
        bearings = 0;

        campMade = false;
        site = Site::Open;
        jobs = {};
        fencePlan.clear();
        wellFed = false;
        for (const auto& s : map->spots)
        {
            if (s.type == SpotType::OldFire)
            {
                Fire old;
                old.pos = s.pos;
                old.lit = false;
                old.heat = 0;
                fires.push_back(old);
            }
        }

        for (size_t i = 0; i < heroes.size(); i++)
        {
            float angle = 0.8f + float(i) * 1.1f;
            Hero& h = heroes[i];
            h.pos = h.anchor = nearestWalkable(Vec::centreOf(map->trailhead) + Vec{std::cos(angle), std::sin(angle)} * 0.9f);
            h.order = Order::None;
            h.path.clear();
            h.manual = {};
            h.cooldown = 0;
            h.wet = 0;
            h.job = JobId::Count;
            h.working = false;
            h.bushTime = 0;
        }

        raining = false;
        // The first day always shows what rain does
        weatherTimer = day == 1 ? 42.0f : randomRange(18, 45);
        populateDay();
    }

    void Game::populateDay()
    {
        const BiomeId biome = map->biome;
        for (size_t i = 1; i < map->clearings.size(); i++)
        {
            Vec centre = Vec::centreOf(map->clearings[i]);
            if (distance(centre, Vec::centreOf(map->trailhead)) < (day == 1 ? 10.0f : 6.0f))
                continue;

            auto group = [&](EnemyId type, int32_t count) {
                for (int32_t n = 0; n < count; n++)
                    spawn(type, nearestWalkable(centre + Vec{randomRange(-2, 2), randomRange(-2, 2)}));
            };

            int32_t roll = mRng.randomInRange(0, 99);
            if (biome == BiomeId::WreckCove && roll < 45)
                group(day >= 3 ? EnemyId::GhostPirate : EnemyId::Raccoon, 1 + day / 3);
            else if (biome == BiomeId::GullRocks && roll < 55)
                group(EnemyId::Gull, 2 + day / 2);
            else if (roll < (biome == BiomeId::BerryWoods ? 25 : 12) && day > 1)
                group(EnemyId::Bear, 1);
            else if (roll < 50)
                group(EnemyId::Mosquito, 3 + day);
            else if (roll < 68)
                group(EnemyId::Raccoon, 1 + day / 2);
            else if (roll < 82)
                group(EnemyId::Gull, 1 + day / 2);
        }
        for (const auto& s : map->spots)
            if (s.type == SpotType::Fishing && chance(day == 1 ? 34 : 60))
                spawn(EnemyId::Pike, s.pos + Vec{0.3f, 0.3f});
    }

    void Game::skipToNight()
    {
        if (phase == Phase::Day)
            phaseTime = std::min(phaseTime, 0.01f);
    }

    // ---------------------------------------------------------------- choosing where to camp

    Site Game::siteAt(Misc::Point tile) const
    {
        constexpr int32_t look = 6;
        int32_t water = 0, trees = 0;
        for (int32_t y = -look; y <= look; y++)
            for (int32_t x = -look; x <= look; x++)
            {
                Misc::Point p = tile + Misc::Point(x, y);
                Ground g = map->ground(p);
                if (map->inside(p) && (g == Ground::Shallow || g == Ground::Deep))
                    water++;
                else if (!map->walkable(p))
                    trees++;
            }
        return water > 12 ? Site::Lakeside : trees > 30 ? Site::Woods : Site::Open;
    }

    bool Game::canMakeCamp(Misc::Point tile) const
    {
        if (isPaused() || campMade || !map->canCamp(tile))
            return false;
        return std::any_of(heroes.begin(), heroes.end(), [&](const Hero& h) { return !h.down && distance(h.pos, Vec::centreOf(tile)) < CAMP_REACH; });
    }

    bool Game::makeCamp(Misc::Point tile)
    {
        if (!canMakeCamp(tile))
            return false;
        settle(tile, false);
        return true;
    }

    void Game::settle(Misc::Point tile, bool forced)
    {
        campMade = true;
        site = siteAt(tile);
        map->pitchAt(tile);
        Fire fire;
        fire.pos = nearestWalkable(campPos() + Vec{2.2f, 2.2f});
        fires.insert(fires.begin(), fire);
        planJobs();
        emit(EventType::CampMade, campPos(), forced ? 1.0f : 0.0f);
    }

    void Game::startNight()
    {
        if (!campMade)
        {
            // Too late to be picky. Everything lands where the first friend stands.
            Misc::Point best = map->clearings.front();
            const Hero* first = nullptr;
            for (const auto& h : heroes)
                if (!first && !h.down)
                    first = &h;
            float nearest = 1e9f;
            for (int32_t y = 0; y < Map::SIZE && first; y++)
                for (int32_t x = 0; x < Map::SIZE; x++)
                {
                    float d = distance(Vec::centreOf(Misc::Point(x, y)), first->pos);
                    if (d < nearest && map->canCamp(Misc::Point(x, y)))
                    {
                        nearest = d;
                        best = Misc::Point(x, y);
                    }
                }
            settle(best, true);
        }
        phase = Phase::Night;
        phaseTime = phaseTotal = isBossNight() ? 90.0f : 55.0f + float(day) * 3;

        int32_t needed = int32_t(heroes.size());
        hungry = food < needed;
        food = std::max(0, food - needed);
        emit(EventType::NightStart, campPos(), float(day));
        if (hungry)
            emit(EventType::Hungry, campPos());
        else if (job(JobId::Dinner).done)
            serveDinner();
        // Everyone drops their tools. Whoever is needed at them can be sent back.
        for (auto& h : heroes)
            h.job = JobId::Count;
        mBushTimer = 12;

        // What was dangerous by day is stronger now
        for (auto& e : enemies)
        {
            float bonus = 1 + 0.25f * nightFactor();
            e.hp *= bonus;
            e.maxHp *= bonus;
            e.damage *= 1 + 0.35f * nightFactor();
            e.speed *= 1 + 0.15f * nightFactor();
        }
        planNight();
    }

    void Game::planNight()
    {
        mWaves.clear();
        auto wave = [&](float at, EnemyId type, int32_t count) {
            if (type == EnemyId::Mosquito)
                count = site == Site::Lakeside ? count + 2 : site == Site::Woods ? count - 2 : count;
            if (type == EnemyId::Raccoon && site == Site::Woods)
                count++;
            mWaves.push_back({at, type, count});
        };
        switch (day)
        {
            case 1:
                wave(2, EnemyId::Mosquito, 5);
                wave(12, EnemyId::Raccoon, 1);
                wave(18, EnemyId::Mosquito, 6);
                wave(28, EnemyId::Raccoon, 2);
                wave(36, EnemyId::Mosquito, 7);
                wave(42, EnemyId::Raccoon, 2);
                break;
            case 2:
                wave(2, EnemyId::Raccoon, 2);
                wave(10, EnemyId::Gull, 4);
                wave(18, EnemyId::Mosquito, 7);
                wave(24, EnemyId::Raccoon, 3);
                wave(32, EnemyId::Bear, 1);
                wave(40, EnemyId::Gull, 4);
                wave(46, EnemyId::Raccoon, 3);
                break;
            case 3:
                wave(2, EnemyId::Raccoon, 3);
                wave(9, EnemyId::BearCaptain, 1);
                for (int32_t i = 0; i < 12; i++)
                    wave(26.0f + float(i) * 17, i % 2 ? EnemyId::Mosquito : EnemyId::Raccoon, i % 2 ? 5 : 2);
                break;
            case 4:
                wave(2, EnemyId::GhostPirate, 3);
                wave(12, EnemyId::Mosquito, 7);
                wave(18, EnemyId::GhostGunner, 2);
                wave(26, EnemyId::GhostPirate, 4);
                wave(36, EnemyId::Bear, 1);
                wave(42, EnemyId::GhostGunner, 2);
                wave(48, EnemyId::GhostPirate, 4);
                break;
            default:
                wave(2, EnemyId::GhostPirate, 3);
                wave(8, EnemyId::Kraken, 1);
                for (int32_t i = 0; i < 12; i++)
                    wave(24.0f + float(i) * 16, i % 3 == 0 ? EnemyId::Mosquito : i % 3 == 1 ? EnemyId::GhostPirate : EnemyId::GhostGunner, i % 3 == 0 ? 6 : 2);
                break;
        }
    }

    void Game::endNight()
    {
        enemies.clear();
        mSpawned.clear();
        mWaves.clear();
        shots.clear();
        hazards.clear();
        for (const auto& p : pickups)
            addFood(p.food, p.pos);
        pickups.clear();

        if (day == DAYS)
        {
            phase = Phase::Won;
            emit(EventType::Won, campPos());
            return;
        }

        phase = Phase::Dawn;
        raining = false;
        // Pack up: half the price of what is still standing comes back
        int32_t refund = 0;
        for (const auto& s : structures)
            refund += s.homemade ? 0 : def(s.type).cost;
        food += refund / 2;

        for (auto& h : heroes)
        {
            h.hp = h.down ? h.maxHp * 0.5f : std::min(h.maxHp, h.hp + h.maxHp * (tentUp() ? 0.3f : 0.1f));
            h.down = false;
            h.revive = 0;
            h.wet = 0;
        }

        // Two different places to go next. The first night's camp is never one of the hard ones.
        routes.clear();
        while (routes.size() < 2)
        {
            BiomeId b = BiomeId(mRng.randomInRange(0, int32_t(BiomeId::Count) - 1));
            if (std::find(routes.begin(), routes.end(), b) == routes.end())
                routes.push_back(b);
        }
        emit(EventType::DawnStart, campPos(), float(day));
        makeOffer();
    }

    void Game::lose()
    {
        phase = Phase::Lost;
        emit(EventType::Lost, campPos());
    }

    void Game::nextDay(size_t route)
    {
        if (phase != Phase::Dawn || !offer.empty() || route >= routes.size())
            return;
        day++;
        startDay(routes[route]);
    }

    bool Game::repairTent()
    {
        if (phase != Phase::Dawn || food < REPAIR_COST || tentHp >= tentMaxHp)
            return false;
        food -= REPAIR_COST;
        tentHp = std::min(tentMaxHp, tentHp + tentMaxHp * 0.4f);
        return true;
    }

    bool Game::patchUp()
    {
        bool hurt = std::any_of(heroes.begin(), heroes.end(), [](const Hero& h) { return h.hp < h.maxHp; });
        if (phase != Phase::Dawn || food < PATCH_COST || !hurt)
            return false;
        food -= PATCH_COST;
        for (auto& h : heroes)
            h.hp = h.maxHp;
        return true;
    }

    bool Game::buyTrick()
    {
        if (phase != Phase::Dawn || food < trickCost() || !offer.empty())
            return false;
        makeOffer();
        if (offer.empty())
            return false;
        food -= trickCost();
        mTricksBought++;
        return true;
    }

    // ---------------------------------------------------------------- tricks and food

    void Game::makeOffer()
    {
        offer.clear();
        std::vector<BoonId> pool;
        for (int32_t i = 0; i < int32_t(BoonId::Count); i++)
            if (stacks(BoonId(i)) < def(BoonId(i)).maxStacks)
                pool.push_back(BoonId(i));
        while (offer.size() < 3 && !pool.empty())
        {
            size_t i = size_t(mRng.randomInRange(0, int32_t(pool.size()) - 1));
            offer.push_back(pool[i]);
            pool.erase(pool.begin() + int32_t(i));
        }
    }

    void Game::pickBoon(size_t index)
    {
        if (index >= offer.size())
            return;
        BoonId id = offer[index];
        offer.clear();
        boons[size_t(id)]++;

        if (id == BoonId::SleepingBags)
        {
            for (auto& h : heroes)
            {
                h.maxHp += 25;
                if (!h.down)
                    h.hp += 25;
            }
        }
        if (id == BoonId::DuctTape)
        {
            tentMaxHp *= 1.6f;
            tentHp *= 1.6f;
            for (auto& s : structures)
            {
                s.maxHp *= 1.6f;
                s.hp *= 1.6f;
            }
        }
    }

    void Game::addFood(int32_t amount, Vec pos)
    {
        if (amount <= 0)
            return;
        mFoodFraction += stacks(BoonId::BigCooler) ? 0.25f * float(amount) : 0.0f;
        int32_t extra = int32_t(mFoodFraction);
        mFoodFraction -= float(extra);
        food += amount + extra;
        foodFound += amount + extra;
        emit(EventType::Food, pos, float(amount + extra));
    }

    // ---------------------------------------------------------------- questions

    float Game::nightFactor() const
    {
        if (phase != Phase::Night)
            return 0;
        return stacks(BoonId::HeadTorches) ? 0.5f : 1.0f;
    }

    bool Game::isLit(Vec pos) const
    {
        for (const auto& f : fires)
            if (f.lit && distance(f.pos, pos) < FIRE_LIGHT_RADIUS)
                return true;
        for (const auto& s : structures)
            if (s.type == BuildId::Citronella && distance(Vec::centreOf(s.tile), pos) < CITRONELLA_RADIUS)
                return true;
        return false;
    }

    bool Game::isSheltered(Vec pos) const
    {
        if (tentUp() && distance(pos, campPos()) < 1.9f)
            return true;
        return std::any_of(forts.begin(), forts.end(), [&](const Fort& f) { return distance(f.pos, pos) < 1.9f; });
    }

    float Game::heroSpeed(const Hero& hero) const
    {
        float slow = 0.45f * hero.wet * (stacks(BoonId::DrySocks) ? 0.5f : 1.0f);
        float speed = def(hero.id).speed * (1 - slow) * (1 + 0.15f * float(stacks(BoonId::TrailMix)));
        if (hungry)
            speed *= 0.9f;
        if (!campMade)
            speed *= BACKPACK_SPEED;
        if (bearings > 0)
            speed *= 1.5f;
        return speed;
    }

    const Enemy* Game::findEnemy(int32_t id) const
    {
        for (const auto& e : enemies)
            if (e.id == id)
                return &e;
        return nullptr;
    }

    Enemy* Game::enemyById(int32_t id) { return const_cast<Enemy*>(findEnemy(id)); }

    const Enemy* Game::boss() const
    {
        for (const auto& e : enemies)
            if (def(e.type).boss)
                return &e;
        return nullptr;
    }

    Structure* Game::fenceAt(Misc::Point tile)
    {
        for (auto& s : structures)
            if (s.type == BuildId::Fence && s.tile == tile)
                return &s;
        return nullptr;
    }

    Vec Game::nearestWalkable(Vec pos) const
    {
        Misc::Point p = pos.tile();
        if (map->reachable(p))
            return pos;
        Vec best = Vec::centreOf(map->camp);
        float bestDistance = 1e9f;
        for (int32_t r = 1; r < Map::SIZE; r++)
        {
            for (int32_t y = -r; y <= r; y++)
            {
                for (int32_t x = -r; x <= r; x++)
                {
                    if (std::max(std::abs(x), std::abs(y)) != r)
                        continue;
                    Misc::Point q(p.x + x, p.y + y);
                    float d = distance(Vec::centreOf(q), pos);
                    if (map->reachable(q) && d < bestDistance)
                    {
                        best = Vec::centreOf(q);
                        bestDistance = d;
                    }
                }
            }
            if (bestDistance < float(r))
                break;
        }
        return best;
    }

    Vec Game::randomEdgePos()
    {
        Vec camp = campPos();
        for (int32_t tries = 0; tries < 200; tries++)
        {
            float angle = randomRange(0, 6.2832f);
            Vec p = camp + Vec{std::cos(angle), std::sin(angle)} * randomRange(12, 16);
            if (map->reachable(p.tile()) && map->ground(p.tile()) != Ground::Shallow)
                return Vec::centreOf(p.tile());
        }
        return nearestWalkable(camp + Vec{12, 12});
    }

    Hero* Game::nearestHero(Vec pos, float within)
    {
        Hero* best = nullptr;
        for (auto& h : heroes)
        {
            float d = distance(h.pos, pos);
            if (!h.down && d < within)
            {
                within = d;
                best = &h;
            }
        }
        return best;
    }

    // ---------------------------------------------------------------- orders

    void Game::orderMove(const std::vector<int32_t>& who, Vec where)
    {
        static const Vec formation[] = {{0, 0}, {0.8f, -0.3f}, {-0.3f, 0.8f}, {0.8f, 0.8f}};
        size_t slot = 0;
        for (int32_t i : who)
        {
            Hero& h = heroes[size_t(i)];
            if (h.down)
                continue;
            h.job = JobId::Count;
            h.order = Order::Move;
            h.target = nearestWalkable(where + (who.size() > 1 ? formation[slot++ % 4] : Vec{}));
            h.anchor = h.target;
            h.repath = 0;
        }
    }

    void Game::orderAttack(const std::vector<int32_t>& who, int32_t enemyId)
    {
        for (int32_t i : who)
        {
            Hero& h = heroes[size_t(i)];
            if (h.down)
                continue;
            h.job = JobId::Count;
            h.order = Order::Attack;
            h.targetEnemy = enemyId;
            h.repath = 0;
        }
    }

    void Game::steer(const std::vector<int32_t>& who, Vec direction)
    {
        for (int32_t i : who)
        {
            Hero& h = heroes[size_t(i)];
            h.manual = direction.normalised();
            if (direction.length() > 0)
            {
                h.order = Order::None;
                h.job = JobId::Count;
                h.path.clear();
            }
        }
    }

    bool Game::canUseAbility(int32_t index) const
    {
        const Hero& h = heroes[size_t(index)];
        return !isPaused() && !h.down && h.bushTime <= 0 && h.cooldown <= 0 && food >= def(h.id).foodCost;
    }

    bool Game::useAbility(int32_t index, Vec aim)
    {
        if (!canUseAbility(index))
            return false;
        Hero& h = heroes[size_t(index)];
        const HeroDef& d = def(h.id);
        Vec toAim = aim - h.pos;

        switch (h.id)
        {
            case HeroId::FireStarter: {
                Vec reach = toAim.length() > 5 ? toAim.normalised() * 5 : toAim;
                Fire f;
                f.pos = nearestWalkable(h.pos + reach);
                f.life = 45;
                f.rainproof = 20;
                fires.push_back(f);
                emit(EventType::FireLit, f.pos);
                for (auto& e : enemies)
                    if (distance(e.pos, f.pos) < 2.2f)
                        damageEnemy(e, 35);
                break;
            }
            case HeroId::Navigator:
                bearings = 7;
                for (auto& e : enemies)
                    if (distance(e.pos, h.pos) < 9)
                        e.marked = 7;
                break;
            case HeroId::Cook:
                for (auto& o : heroes)
                {
                    if (o.down)
                        continue;
                    o.hp = std::min(o.maxHp, o.hp + 45);
                    o.wet = 0;
                    emit(EventType::Heal, o.pos, 45);
                }
                break;
            case HeroId::TentPoles: {
                Vec reach = toAim.length() > 3 ? toAim.normalised() * 3 : toAim;
                Fort f;
                f.pos = nearestWalkable(h.pos + reach);
                f.hp = f.maxHp = 160 + float(day) * 30;
                f.life = 14;
                forts.push_back(f);
                break;
            }
            case HeroId::Angler: {
                Vec dir = toAim.length() > 0.1f ? toAim.normalised() : h.facing.normalised();
                for (auto& e : enemies)
                {
                    Vec rel = e.pos - h.pos;
                    float along = rel.x * dir.x + rel.y * dir.y;
                    float across = std::abs(rel.x * dir.y - rel.y * dir.x);
                    if (along < 0 || along > 8 || across > 1.0f + def(e.type).radius)
                        continue;
                    bool heavy = def(e.type).speed <= 0 || def(e.type).boss;
                    if (!heavy)
                    {
                        Vec to = h.pos + dir * std::min(along, 1.8f);
                        e.pos = def(e.type).flies ? to : nearestWalkable(to);
                        e.path.clear();
                    }
                    e.stun = std::max(e.stun, heavy ? 0.6f : 2.0f);
                    damageEnemy(e, 40);
                }
                h.facing = dir;
                break;
            }
            case HeroId::Guitarist:
                for (auto& e : enemies)
                {
                    if (distance(e.pos, h.pos) < 5.5f)
                    {
                        e.stun = std::max(e.stun, def(e.type).boss ? 1.5f : 3.0f);
                        e.windup = 0;
                        damageEnemy(e, 12);
                    }
                }
                break;
            case HeroId::Count:
                invalid_enum(HeroId, h.id);
        }

        food -= d.foodCost;
        h.cooldown = d.cooldown * std::pow(0.8f, float(stacks(BoonId::SecondBreakfast)));
        h.attackAnim = 0.4f;
        emit(EventType::Ability, h.pos, 0, int32_t(h.id));
        return true;
    }

    bool Game::canBuild(BuildId what, Misc::Point tile) const
    {
        Vec pos = Vec::centreOf(tile);
        if (isPaused() || !campMade || food < def(what).cost || !map->reachable(tile))
            return false;
        float toCamp = distance(pos, campPos());
        if (toCamp > BUILD_RADIUS || toCamp < 1.6f)
            return false;
        for (const auto& s : structures)
            if (s.tile == tile)
                return false;
        for (const auto& f : fires)
            if (f.pos.tile() == tile)
                return false;
        return true;
    }

    bool Game::build(BuildId what, Misc::Point tile)
    {
        if (!canBuild(what, tile))
            return false;
        food -= def(what).cost;
        Structure s;
        s.type = what;
        s.tile = tile;
        s.hp = s.maxHp = def(what).hp * (stacks(BoonId::DuctTape) ? 1.6f : 1.0f);
        structures.push_back(s);
        emit(EventType::Build, Vec::centreOf(tile));
        return true;
    }

    // ---------------------------------------------------------------- damage

    Enemy& Game::spawn(EnemyId type, Vec pos)
    {
        const EnemyDef& d = def(type);
        Enemy e;
        e.id = mNextId++;
        e.type = type;
        e.pos = e.home = pos;
        float growth = float(day - 1);
        float night = nightFactor();
        e.maxHp = d.maxHp * (d.boss ? 1.0f : (1 + 0.36f * growth) * (1 + 0.25f * night));
        e.hp = e.maxHp;
        e.damage = d.damage * (d.boss ? 1.0f : 1 + 0.16f * growth) * (1 + 0.35f * night);
        e.speed = d.speed * (1 + 0.15f * night);
        e.special = 5;
        e.special2 = 9;
        e.attackTimer = randomRange(0, d.attackTime);
        auto& list = mUpdatingEnemies ? mSpawned : enemies;
        list.push_back(e);
        return list.back();
    }

    void Game::damageEnemy(Enemy& e, float amount)
    {
        if (e.hp <= 0)
            return;
        const EnemyDef& d = def(e.type);
        amount *= 1 + 0.2f * float(stacks(BoonId::SharpSticks));
        if (hungry)
            amount *= 0.8f;
        if (wellFed)
            amount *= 1.15f;
        if (e.marked > 0)
            amount *= 1.35f;
        if (d.ghost && !stacks(BoonId::GhostStories) && !isLit(e.pos))
            amount *= 0.5f;
        if (e.type == EnemyId::Mosquito && stacks(BoonId::BugSpray))
            amount *= 2;
        e.hp -= amount;
        e.awake = true;
        e.hurtAnim = 0.15f;
        emit(EventType::HitEnemy, e.pos, amount, int32_t(e.type));
        if (e.hp > 0)
            return;

        kills++;
        emit(EventType::EnemyDied, e.pos, 0, int32_t(e.type));
        int32_t drop = e.stolen;
        switch (e.type)
        {
            case EnemyId::Pike:
                drop += 3;
                break;
            case EnemyId::Bear:
                drop += 3;
                break;
            case EnemyId::Gull:
                drop += chance(40) ? 1 : 0;
                break;
            case EnemyId::Raccoon:
                drop += chance(50) ? 1 : 0;
                break;
            case EnemyId::GhostPirate:
            case EnemyId::GhostGunner:
                drop += chance(40) ? 2 : 0;
                break;
            case EnemyId::BearCaptain:
                drop += 12;
                break;
            default:
                break;
        }
        if (drop > 0)
            pickups.push_back({nearestWalkable(e.pos), drop, 0});

        if (e.type == EnemyId::Tentacle)
            for (auto& k : enemies)
                if (k.type == EnemyId::Kraken && k.hp > 0)
                    damageEnemy(k, 100);
    }

    void Game::damageHero(Hero& h, float amount)
    {
        if (h.down)
            return;
        h.hp -= amount;
        h.hurtAnim = 0.2f;
        emit(EventType::HitHero, h.pos, amount, int32_t(h.id));
        if (h.hp <= 0)
        {
            h.hp = 0;
            h.down = true;
            h.revive = 0;
            h.job = JobId::Count;
            h.working = false;
            h.bushTime = 0;
            h.order = Order::None;
            h.path.clear();
            emit(EventType::HeroDown, h.pos, 0, int32_t(h.id));
        }
    }

    // ---------------------------------------------------------------- movement

    bool Game::slide(Vec& pos, Vec delta, bool enemy)
    {
        auto free = [&](Vec p) { return walkable(p) && !(enemy && fenceAt(p.tile())); };
        // Something that was pushed into a tree must be able to leave it
        if (free(pos + delta) || !free(pos))
        {
            pos = pos + delta;
            return true;
        }
        if (free(pos + Vec{delta.x, 0}))
            pos.x += delta.x;
        else if (free(pos + Vec{0, delta.y}))
            pos.y += delta.y;
        else
            return false;
        return true;
    }

    bool Game::followPath(Vec& pos, std::vector<Misc::Point>& path, float& repath, Vec target, float dist, bool enemy, Structure** blockedBy)
    {
        tick(repath, DT);
        if (repath <= 0)
        {
            repath = enemy ? randomRange(0.6f, 1.0f) : 0.4f;
            bool arrivable = false;
            constexpr int32_t searchAll = Map::SIZE * Map::SIZE * 4;
            Misc::Point goal = target.tile();
            PathGrid grid(*map, enemy ? &structures : nullptr);
            path = FAWorld::pathFind(&grid, nullptr, pos.tile(), goal, arrivable, false, searchAll);
            if (!arrivable && enemy)
            {
                // Fenced in. Go straight through.
                PathGrid through(*map, nullptr);
                path = FAWorld::pathFind(&through, nullptr, pos.tile(), goal, arrivable, false, searchAll);
            }
            if (!arrivable)
            {
                path.clear();
                return false;
            }
            if (!path.empty())
                path.erase(path.begin()); // the tile we are on
        }

        while (dist > 0)
        {
            Vec next = path.empty() ? target : Vec::centreOf(path.front());
            if (path.size() == 1 && path.front() == target.tile())
                next = target;
            if (enemy)
            {
                Structure* fence = fenceAt(next.tile());
                if (fence && !(pos.tile() == next.tile()))
                {
                    if (blockedBy)
                        *blockedBy = fence;
                    if (distance(pos, next) < 1.1f)
                        return true;
                }
            }
            float left = distance(pos, next);
            if (left > dist)
            {
                pos = pos + (next - pos).normalised() * dist;
                return true;
            }
            pos = next;
            dist -= left;
            if (path.empty())
                return true;
            path.erase(path.begin());
        }
        return true;
    }

    void Game::separate()
    {
        for (size_t i = 0; i < enemies.size(); i++)
        {
            Enemy& a = enemies[i];
            if (a.speed <= 0)
                continue;
            for (size_t j = 0; j < enemies.size(); j++)
            {
                const Enemy& b = enemies[j];
                float want = def(a.type).radius + def(b.type).radius;
                Vec d = a.pos - b.pos;
                float l = d.length();
                if (i == j || l >= want)
                    continue;
                Vec push = l > 0.01f ? d.normalised() : Vec{i < j ? 1.0f : -1.0f, 0.3f};
                Vec to = a.pos + push * ((want - l) * 0.12f);
                if (def(a.type).flies || (walkable(to) && !fenceAt(to.tile())))
                    a.pos = to;
            }
        }
        for (size_t i = 0; i < heroes.size(); i++)
        {
            for (size_t j = 0; j < heroes.size(); j++)
            {
                Hero& a = heroes[i];
                Vec d = a.pos - heroes[j].pos;
                float l = d.length();
                if (i == j || a.down || heroes[j].down || l >= 0.6f)
                    continue;
                Vec push = l > 0.01f ? d.normalised() : Vec{i < j ? 1.0f : -1.0f, 0.3f};
                Vec to = a.pos + push * ((0.6f - l) * 0.1f);
                if (walkable(to))
                    a.pos = to;
            }
        }
    }

    // ---------------------------------------------------------------- the step

    void Game::step()
    {
        if (isPaused())
            return;

        time += double(DT);
        phaseTime -= DT;
        tick(bearings, DT);

        updateWeather();
        updateFires();
        for (auto& h : heroes)
            updateHero(h);
        updateSpots();
        updateJobs();
        updateBushes();

        if (phase == Phase::Night)
        {
            float elapsed = phaseTotal - phaseTime;
            for (auto& w : mWaves)
            {
                if (w.count <= 0 || elapsed < w.at)
                    continue;
                bool fromLake = def(w.type).ghost || w.type == EnemyId::Kraken;
                Vec from = fromLake ? Vec::centreOf(map->krakenPos) : randomEdgePos();
                for (; w.count > 0; w.count--)
                {
                    Vec offset = w.type == EnemyId::Kraken ? Vec{} : Vec{randomRange(-1.5f, 1.5f), randomRange(-1.5f, 1.5f)};
                    Vec at = from + offset;
                    Enemy& e = spawn(w.type, def(w.type).flies || fromLake ? at : nearestWalkable(at));
                    e.awake = true;
                    if (def(w.type).boss)
                        emit(EventType::Boss, e.pos, 0, int32_t(w.type));
                }
            }
        }

        mUpdatingEnemies = true;
        for (auto& e : enemies)
            if (e.hp > 0)
                updateEnemy(e);
        mUpdatingEnemies = false;
        enemies.insert(enemies.end(), mSpawned.begin(), mSpawned.end());
        mSpawned.clear();
        separate();

        updateStructures();
        updateShots();
        updateHazards();
        updatePickups();

        const bool hadBoss = boss() != nullptr;
        enemies.erase(std::remove_if(enemies.begin(), enemies.end(), [](const Enemy& e) { return e.hp <= 0; }), enemies.end());

        if (tentHp <= 0 || std::all_of(heroes.begin(), heroes.end(), [](const Hero& h) { return h.down; }))
        {
            lose();
            return;
        }

        if (phase == Phase::Day && phaseTime <= 0)
            startNight();
        else if (phase == Phase::Night)
        {
            if (isBossNight())
            {
                if (hadBoss && !boss())
                    endNight();
            }
            else
            {
                bool allSpawned = std::all_of(mWaves.begin(), mWaves.end(), [](const Wave& w) { return w.count <= 0; });
                bool quiet = std::none_of(enemies.begin(), enemies.end(), [](const Enemy& e) { return e.awake; });
                if (phaseTime <= 0 || (allSpawned && quiet))
                    endNight();
            }
        }
    }

    // ---------------------------------------------------------------- weather and fire

    void Game::setRain(bool on, float duration)
    {
        if (on != raining)
            emit(on ? EventType::RainStart : EventType::RainStop, campPos());
        raining = on;
        weatherTimer = duration;
    }

    void Game::updateWeather()
    {
        tick(weatherTimer, DT);
        if (weatherTimer > 0)
            return;
        bool marsh = map->biome == BiomeId::ReedyMarsh;
        if (raining)
            setRain(false, randomRange(22, marsh ? 34 : 48));
        else
            setRain(true, randomRange(12, 17) + float(day));
    }

    void Game::updateFires()
    {
        for (auto& f : fires)
        {
            tick(f.rainproof, DT);
            if (f.life > 0)
                f.life = std::max(0.0f, f.life - DT);

            if (f.lit)
            {
                if (raining && f.rainproof <= 0)
                    f.heat -= DT / (stacks(BoonId::LongMatches) ? 18.0f : 9.0f);
                else
                    f.heat = std::min(1.0f, f.heat + DT / 6);
                if (f.heat <= 0)
                {
                    f.heat = 0;
                    f.lit = false;
                    f.relight = 0;
                    emit(EventType::FireOut, f.pos);
                }
                continue;
            }

            float work = 0;
            for (const auto& h : heroes)
            {
                bool canLight = !raining || h.id == HeroId::FireStarter || stacks(BoonId::LongMatches);
                if (!h.down && !h.moving && canLight && distance(h.pos, f.pos) < SPOT_REACH + 0.4f)
                    work += h.id == HeroId::FireStarter ? 2.0f : 1.0f;
            }
            if (work > 0)
                f.relight += DT * work / 2.5f;
            else
                f.relight = std::max(0.0f, f.relight - DT);
            if (f.relight >= 1)
            {
                f.lit = true;
                f.heat = 1;
                f.relight = 0;
                f.rainproof = 5;
                emit(EventType::FireLit, f.pos);
            }
        }
        fires.erase(std::remove_if(fires.begin(), fires.end(), [](const Fire& f) { return f.life == 0; }), fires.end());
    }

    // ---------------------------------------------------------------- heroes

    void Game::heroAttack(Hero& h, Enemy& e)
    {
        const HeroDef& d = def(h.id);
        h.facing = (e.pos - h.pos).normalised();
        if (h.attackTimer > 0)
            return;
        h.attackTimer = d.attackTime;
        h.attackAnim = 0.25f;

        if (d.range < 2)
        {
            damageEnemy(e, d.damage);
            return;
        }
        Shot s;
        s.pos = h.pos;
        s.vel = h.facing * 10;
        s.damage = d.damage;
        s.life = (d.range + 1.5f) / 10;
        s.fromHero = true;
        s.kind = h.id == HeroId::FireStarter ? ShotKind::Ember
                 : h.id == HeroId::Angler    ? ShotKind::Hook
                 : h.id == HeroId::Guitarist ? ShotKind::Note
                                             : ShotKind::Stone;
        shots.push_back(s);
        emit(EventType::Shoot, h.pos, 0, int32_t(h.id));
    }

    void Game::updateHero(Hero& h)
    {
        const HeroDef& d = def(h.id);
        tick(h.attackAnim, DT);
        tick(h.hurtAnim, DT);

        if (h.down)
        {
            h.moving = false;
            bool helped = false;
            for (const auto& o : heroes)
                helped = helped || (!o.down && distance(o.pos, h.pos) < 1.5f);
            h.revive = helped ? h.revive + DT / 3 : std::max(0.0f, h.revive - DT / 3);
            if (h.revive >= 1)
            {
                h.down = false;
                h.hp = h.maxHp * 0.35f;
                h.anchor = h.pos;
                emit(EventType::HeroUp, h.pos, 0, int32_t(h.id));
            }
            return;
        }

        tick(h.cooldown, DT);
        tick(h.attackTimer, DT);

        // Wet gear
        bool byFire = false;
        for (const auto& f : fires)
            byFire = byFire || (f.lit && distance(f.pos, h.pos) < FIRE_HEAL_RADIUS);
        if (map->ground(h.pos.tile()) == Ground::Shallow)
            h.wet = std::min(1.0f, h.wet + DT * 0.35f);
        else if (raining && !isSheltered(h.pos))
            h.wet = std::min(1.0f, h.wet + DT * 0.07f);
        else
            h.wet = std::max(0.0f, h.wet - DT * (byFire ? 0.2f : 0.03f));

        if (byFire && h.hp < h.maxHp)
            h.hp = std::min(h.maxHp, h.hp + DT * 3.5f * (1 + 0.6f * float(stacks(BoonId::Marshmallows))));

        h.working = false;
        const float speed = heroSpeed(h) * DT;
        const Vec before = h.pos;
        auto fight = [&](Enemy& e) {
            float reach = d.range + def(e.type).radius;
            if (distance(e.pos, h.pos) <= reach)
            {
                h.path.clear();
                h.repath = 0;
                heroAttack(h, e);
            }
            else if (def(e.type).flies || e.type == EnemyId::Pike)
            {
                // May be over water. Get as close as possible.
                Vec to = nearestWalkable(e.pos);
                if (distance(to, h.pos) > 0.3f)
                    followPath(h.pos, h.path, h.repath, to, speed, false, nullptr);
            }
            else
                followPath(h.pos, h.path, h.repath, e.pos, speed, false, nullptr);
        };

        if (h.bushTime > 0)
        {
            // Nothing is more important right now
            if (distance(h.pos, h.bush) > 0.3f)
            {
                if (!followPath(h.pos, h.path, h.repath, h.bush, speed, false, nullptr))
                    h.bushTime = 0;
            }
            else
                tick(h.bushTime, DT);
            if (h.bushTime <= 0)
            {
                h.path.clear();
                h.repath = 0;
            }
        }
        else if (h.manual.length() > 0)
        {
            slide(h.pos, h.manual * speed, false);
            h.anchor = h.pos;
        }
        else if (h.order == Order::Move)
        {
            bool possible = followPath(h.pos, h.path, h.repath, h.target, speed, false, nullptr);
            if (!possible || distance(h.pos, h.target) < 0.05f)
            {
                h.order = Order::None;
                h.anchor = h.pos;
                h.path.clear();
            }
        }
        else if (h.order == Order::Attack)
        {
            Enemy* e = enemyById(h.targetEnemy);
            if (e && e->hp > 0)
            {
                fight(*e);
                h.anchor = h.pos;
            }
            else
                h.order = Order::None;
        }
        else
        {
            // Stand guard: shoot what is in range, melee fighters step out a little
            const float leash = std::max(d.range + 0.3f, 3.2f);
            Enemy* best = nullptr;
            float bestDistance = 1e9f;
            for (auto& e : enemies)
            {
                float dist = distance(e.pos, h.pos) - def(e.type).radius;
                bool reachable = dist <= d.range || (d.range < 2 && distance(e.pos, h.anchor) < leash && (walkable(e.pos) || def(e.type).flies));
                if (e.hp > 0 && reachable && dist < bestDistance)
                {
                    best = &e;
                    bestDistance = dist;
                }
            }
            if (best)
                fight(*best);
            else if (work(h, speed))
                h.anchor = h.pos;
            else if (distance(h.pos, h.anchor) > 0.5f)
                followPath(h.pos, h.path, h.repath, h.anchor, speed, false, nullptr);
        }

        Vec moved = h.pos - before;
        h.moving = moved.length() > 0.001f;
        if (h.moving)
        {
            h.walked += moved.length();
            if (h.attackAnim <= 0)
                h.facing = moved.normalised();
        }
    }

    void Game::updateSpots()
    {
        for (auto& s : map->spots)
        {
            if (s.used || s.type == SpotType::OldFire) // old fires are in the list of fires
                continue;
            float work = 0;
            for (const auto& h : heroes)
                if (!h.down && !h.moving && h.attackTimer <= 0 && distance(h.pos, s.pos) < SPOT_REACH)
                    work += 1;
            if (work <= 0)
            {
                s.progress = std::max(0.0f, s.progress - DT * 0.3f);
                continue;
            }

            float seconds = s.type == SpotType::Fishing ? 5.0f : s.type == SpotType::Cooler ? 3.0f : 1.6f;
            s.progress += DT * (0.6f + 0.4f * work) / seconds;
            if (s.progress < 1)
                continue;
            s.used = true;
            if (s.type == SpotType::Cooler)
            {
                addFood(2, s.pos);
                emit(EventType::Cooler, s.pos);
                makeOffer();
                return;
            }
            addFood(s.food * (s.type == SpotType::Fishing && stacks(BoonId::FishingLicence) ? 2 : 1), s.pos);
        }
    }

    // ---------------------------------------------------------------- enemies

    void Game::strike(Enemy& e, Vec target)
    {
        const EnemyDef& d = def(e.type);
        float damage = e.damage;
        if (e.type == EnemyId::Mosquito && stacks(BoonId::BugSpray))
            damage *= 0.5f;
        if ((e.type == EnemyId::Bear || e.type == EnemyId::BearCaptain) && stacks(BoonId::BearBell))
            damage *= 0.7f;
        if (e.type == EnemyId::Pike && stacks(BoonId::FishingLicence))
            damage *= 0.5f;

        if (d.range > 2)
        {
            Shot s;
            s.pos = e.pos;
            s.vel = (target - e.pos).normalised() * 6.5f;
            s.damage = damage;
            s.life = (d.range + 1) / 6.5f;
            s.kind = e.type == EnemyId::GhostGunner ? ShotKind::Bullet : e.type == EnemyId::Kraken ? ShotKind::Ink : ShotKind::Water;
            shots.push_back(s);
            emit(EventType::Shoot, e.pos, 1, int32_t(e.type));
            return;
        }

        const float reach = d.range * 1.35f + 0.3f;
        for (auto& f : forts)
        {
            if (distance(f.pos, target) < 0.1f && distance(f.pos, e.pos) < reach + 1)
            {
                f.hp -= damage;
                emit(EventType::TentHit, f.pos, damage);
                return;
            }
        }
        if (Hero* h = nearestHero(target, 0.6f))
        {
            if (distance(h->pos, e.pos) < reach)
            {
                damageHero(*h, damage);
                bool thief = e.type == EnemyId::Raccoon || (e.type == EnemyId::Gull && chance(35));
                if (thief && food > 0)
                {
                    int32_t amount = std::min(food, 1);
                    food -= amount;
                    e.stolen += amount;
                    emit(EventType::Stolen, h->pos, float(amount));
                    if (e.type == EnemyId::Raccoon)
                        e.fleeing = true;
                }
            }
            return;
        }
        if (distance(target, campPos()) < 0.1f && distance(e.pos, campPos()) < reach + TENT_RADIUS)
        {
            if (e.type == EnemyId::Raccoon && food > 0)
            {
                int32_t amount = std::min(food, 2 + day / 2);
                food -= amount;
                e.stolen += amount;
                e.fleeing = true;
                emit(EventType::Stolen, campPos(), float(amount));
                return;
            }
            damageTent(damage);
        }
    }

    void Game::updateEnemy(Enemy& e)
    {
        const EnemyDef& d = def(e.type);
        e.age += DT;
        tick(e.hurtAnim, DT);
        tick(e.marked, DT);
        tick(e.retreat, DT);
        e.moving = false;
        if (e.stun > 0)
        {
            tick(e.stun, DT);
            return;
        }
        tick(e.attackTimer, DT);

        if (e.type == EnemyId::Kraken)
            return updateKraken(e);
        if (e.type == EnemyId::Tentacle)
            return updateTentacle(e);
        if (e.type == EnemyId::BearCaptain)
        {
            updateBearCaptain(e);
            if (e.charge > 0)
                return;
        }

        float speed = e.speed * DT;
        if (e.type == EnemyId::Mosquito)
            for (const auto& f : fires)
                if (f.lit && distance(f.pos, e.pos) < FIRE_HEAL_RADIUS)
                    speed = e.speed * DT * 0.5f; // smoke

        const Vec before = e.pos;
        auto finishMove = [&] {
            Vec moved = e.pos - before;
            e.moving = moved.length() > 0.001f;
            e.walked += moved.length();
            if (e.moving)
                e.facing = moved.normalised();
        };
        Structure* blockedBy = nullptr;
        auto go = [&](Vec to) {
            if (d.flies)
            {
                Vec dir = (to - e.pos).normalised();
                if (e.type == EnemyId::Mosquito)
                {
                    float wobble = std::sin(e.age * 5 + float(e.id)) * 0.9f;
                    dir = (dir + Vec{-dir.y, dir.x} * wobble).normalised();
                }
                e.pos = e.pos + dir * std::min(speed, distance(to, e.pos));
            }
            else if (distance(e.pos, to) < 1.5f)
            {
                Vec dir = (to - e.pos).normalised();
                slide(e.pos, dir * speed, true);
                // Sliding along nothing counts as standing still
                if (distance(e.pos, before) < speed * 0.1f)
                    blockedBy = fenceAt((e.pos + dir * 0.7f).tile());
            }
            else
                followPath(e.pos, e.path, e.repath, to, speed, true, &blockedBy);
        };

        // Thieves run for the woods
        if (e.fleeing)
        {
            Vec away = nearestWalkable(e.home);
            speed *= 0.85f;
            go(away);
            finishMove();
            if (distance(e.pos, away) < 0.6f)
            {
                e.hp = 0; // got away
                if (stacks(BoonId::BigCooler) && e.stolen > 1)
                    addFood(e.stolen / 2, e.pos);
            }
            return;
        }

        // What to go for
        const bool night = phase == Phase::Night && e.awake;
        Vec target;
        float targetRadius = 0;
        bool hasTarget = false;

        Hero* prey = nearestHero(e.pos,
                                 night ? (e.type == EnemyId::Raccoon               ? 1.0f
                                          : d.ghost || e.type == EnemyId::Mosquito ? 30.0f
                                                                                   : 4.5f)
                                       : (e.awake ? 9.0f : d.aggro));
        if (prey)
        {
            if (!e.awake)
                e.awake = true;
            target = prey->pos;
            hasTarget = true;
        }
        else if (night)
        {
            target = campPos();
            targetRadius = TENT_RADIUS;
            hasTarget = true;
        }
        for (const auto& f : forts)
        {
            if (distance(f.pos, e.pos) < 5 && f.hp > 0 && e.type != EnemyId::Pike)
            {
                target = f.pos;
                targetRadius = 0.6f;
                hasTarget = true;
            }
        }
        // By day everything has a home
        if (!night && distance(e.pos, e.home) > 11)
            hasTarget = false;

        if (!hasTarget)
        {
            e.windup = 0;
            if (phase == Phase::Day)
                e.awake = false;
            if (distance(e.pos, e.home) > 1 && e.type != EnemyId::Pike)
                go(e.home);
            finishMove();
            return;
        }

        const float gap = distance(e.pos, target) - targetRadius;
        if (e.windup > 0)
        {
            e.facing = (target - e.pos).normalised();
            e.windup -= DT;
            if (e.windup <= 0)
            {
                e.windup = 0;
                strike(e, target);
                if (e.type == EnemyId::Gull)
                    e.retreat = 1.6f;
            }
            return;
        }

        if (e.type == EnemyId::Gull && e.retreat > 0)
        {
            Vec away = (e.pos - target).normalised();
            Vec side{-away.y, away.x};
            e.pos = e.pos + (away + side * 0.7f).normalised() * speed;
            finishMove();
            return;
        }

        if (gap <= d.range)
        {
            e.facing = (target - e.pos).normalised();
            if (e.attackTimer <= 0)
            {
                e.attackTimer = d.attackTime;
                bool big = e.type == EnemyId::Bear || e.type == EnemyId::BearCaptain;
                e.windup = big ? 0.55f : 0.25f;
            }
            return;
        }

        if (e.type == EnemyId::Pike)
        {
            Vec to = e.pos + (target - e.pos).normalised() * speed;
            Ground g = map->ground(to.tile());
            if (map->inside(to.tile()) && (g == Ground::Shallow || g == Ground::Deep))
                e.pos = to;
            finishMove();
            return;
        }

        go(target);
        finishMove();

        if (blockedBy && !e.moving && e.attackTimer <= 0)
        {
            e.attackTimer = d.attackTime;
            blockedBy->hp -= e.damage;
            emit(EventType::TentHit, Vec::centreOf(blockedBy->tile), e.damage);
        }
    }

    void Game::updateBearCaptain(Enemy& e)
    {
        const float chargeTime = 0.9f, warnTime = 0.9f;
        if (e.charge > 0)
        {
            float before = e.charge;
            e.charge -= DT;
            if (e.charge > chargeTime) // still pawing the ground
                return;
            if (before > chargeTime)
                e.chargeHits.clear();

            Vec to = e.pos + e.chargeDir * (9.5f * DT);
            if (Structure* fence = fenceAt(to.tile()))
                fence->hp = 0;
            if (!walkable(to))
            {
                // Hit a tree. That's what you want.
                e.charge = 0;
                e.stun = 1.8f;
                emit(EventType::Slam, e.pos, 1);
                emit(EventType::Stun, e.pos);
                return;
            }
            e.pos = to;
            e.walked += 9.5f * DT;
            e.moving = true;
            e.facing = e.chargeDir;
            for (size_t i = 0; i < heroes.size(); i++)
            {
                bool already = std::find(e.chargeHits.begin(), e.chargeHits.end(), int32_t(i)) != e.chargeHits.end();
                if (!already && !heroes[i].down && distance(heroes[i].pos, e.pos) < 1.2f)
                {
                    e.chargeHits.push_back(int32_t(i));
                    damageHero(heroes[i], e.damage * 1.2f * (stacks(BoonId::BearBell) ? 0.7f : 1.0f));
                }
            }
            e.charge = std::max(0.0f, e.charge);
            return;
        }

        tick(e.special, DT);
        tick(e.special2, DT);
        if (e.special2 <= 0)
        {
            e.special2 = 15;
            emit(EventType::Roar, e.pos);
            int32_t crew = int32_t(std::count_if(enemies.begin(), enemies.end(), [](const Enemy& o) { return o.type == EnemyId::Raccoon && o.hp > 0; }));
            for (int32_t i = crew; i < std::min(crew + 2, 6); i++)
            {
                Vec from = randomEdgePos();
                spawn(EnemyId::Raccoon, from).awake = true;
            }
        }
        if (e.special <= 0 && e.windup <= 0)
        {
            Hero* prey = nearestHero(e.pos, 9);
            if (!prey)
                return;
            e.special = e.hp < e.maxHp * 0.4f ? 4.5f : 7.0f;
            e.charge = chargeTime + warnTime;
            e.chargeDir = (prey->pos - e.pos).normalised();
            e.facing = e.chargeDir;
        }
    }

    void Game::updateTentacle(Enemy& e)
    {
        if (e.age < 1.0f)
            return; // still coming up
        if (e.attackTimer > 0)
            return;
        Vec target = campPos();
        bool found = false;
        if (Hero* h = nearestHero(e.pos, def(e.type).range + 0.5f))
        {
            target = h->pos;
            found = true;
        }
        else if (distance(e.pos, campPos()) < def(e.type).range + TENT_RADIUS)
            found = true;
        if (!found)
            return;
        e.attackTimer = def(e.type).attackTime;
        e.windup = 0;
        e.facing = (target - e.pos).normalised();
        hazards.push_back({target, 1.1f, 0.9f, 0.9f, e.damage, false});
    }

    void Game::updateKraken(Enemy& e)
    {
        tick(e.special, DT);
        tick(e.special2, DT);

        if (e.special <= 0)
        {
            e.special = e.hp < e.maxHp * 0.5f ? 4.5f : 6.5f;
            auto alive = std::count_if(enemies.begin(), enemies.end(), [](const Enemy& o) { return o.type == EnemyId::Tentacle && o.hp > 0; });
            if (alive < 4)
            {
                Hero* h = nearestHero(e.pos, 99);
                Vec around = h && chance(70) ? h->pos : campPos();
                float angle = randomRange(0, 6.2832f);
                Vec at = nearestWalkable(around + Vec{std::cos(angle), std::sin(angle)} * randomRange(1.8f, 2.6f));
                if (distance(at, campPos()) < 1.8f)
                    at = nearestWalkable(at + (at - campPos() + Vec{0.1f, 0.1f}).normalised() * 1.5f);
                spawn(EnemyId::Tentacle, at).awake = true;
                emit(EventType::Splash, at);
            }
        }
        if (e.special2 <= 0)
        {
            // Ink on a fire
            e.special2 = 11;
            std::vector<Vec> lit;
            for (const auto& f : fires)
                if (f.lit && distance(f.pos, campPos()) < 9)
                    lit.push_back(f.pos);
            if (!lit.empty())
                hazards.push_back({lit[size_t(mRng.randomInRange(0, int32_t(lit.size()) - 1))], 1.7f, 1.6f, 1.6f, e.damage, true});
        }
        if (e.attackTimer <= 0)
        {
            if (Hero* h = nearestHero(e.pos, def(e.type).range))
            {
                e.attackTimer = def(e.type).attackTime;
                strike(e, h->pos);
            }
        }
    }

    // ---------------------------------------------------------------- everything else

    void Game::updateStructures()
    {
        for (auto& s : structures)
        {
            Vec pos = Vec::centreOf(s.tile);
            tick(s.cooldown, DT);
            if (s.type == BuildId::Citronella && s.cooldown <= 0)
            {
                bool hit = false;
                for (auto& e : enemies)
                {
                    if (e.type == EnemyId::Mosquito && e.hp > 0 && distance(e.pos, pos) < CITRONELLA_RADIUS)
                    {
                        damageEnemy(e, 4);
                        hit = true;
                    }
                }
                if (hit)
                    s.cooldown = 0.5f;
            }
            if (s.type == BuildId::TinCans && s.cooldown <= 0)
            {
                bool tripped = false;
                for (const auto& e : enemies)
                    tripped = tripped || (e.hp > 0 && !def(e.type).flies && e.speed > 0 && !(e.type == EnemyId::Pike) && distance(e.pos, pos) < CANS_TRIP_RADIUS);
                if (tripped)
                {
                    s.cooldown = 6;
                    emit(EventType::Stun, pos);
                    for (auto& e : enemies)
                    {
                        if (distance(e.pos, pos) < CANS_STUN_RADIUS && !def(e.type).ghost)
                        {
                            e.stun = std::max(e.stun, def(e.type).boss ? 1.0f : 2.5f);
                            e.windup = 0;
                            damageEnemy(e, 15);
                        }
                    }
                }
            }
        }
        structures.erase(std::remove_if(structures.begin(),
                                        structures.end(),
                                        [&](const Structure& s) {
                                            if (s.hp > 0)
                                                return false;
                                            emit(EventType::BuildBroken, Vec::centreOf(s.tile));
                                            return true;
                                        }),
                         structures.end());

        for (auto& f : forts)
            f.life -= DT;
        forts.erase(std::remove_if(forts.begin(),
                                   forts.end(),
                                   [&](const Fort& f) {
                                       if (f.hp > 0 && f.life > 0)
                                           return false;
                                       emit(EventType::BuildBroken, f.pos);
                                       return true;
                                   }),
                    forts.end());
    }

    void Game::updateShots()
    {
        for (auto& s : shots)
        {
            s.pos = s.pos + s.vel * DT;
            s.life -= DT;
            if (s.fromHero)
            {
                for (auto& e : enemies)
                {
                    if (e.hp > 0 && distance(e.pos, s.pos) < def(e.type).radius + 0.25f)
                    {
                        damageEnemy(e, s.damage);
                        s.life = 0;
                        break;
                    }
                }
            }
            else
            {
                for (auto& f : forts)
                {
                    if (s.life > 0 && distance(f.pos, s.pos) < 0.8f)
                    {
                        f.hp -= s.damage;
                        s.life = 0;
                    }
                }
                Hero* h = s.life > 0 ? nearestHero(s.pos, 0.45f) : nullptr;
                if (h)
                {
                    damageHero(*h, s.damage);
                    if (s.kind == ShotKind::Water || s.kind == ShotKind::Ink)
                        h->wet = std::min(1.0f, h->wet + 0.3f);
                    s.life = 0;
                }
                else if (s.life > 0 && s.kind == ShotKind::Bullet && distance(s.pos, campPos()) < 0.9f)
                {
                    damageTent(s.damage);
                    s.life = 0;
                }
            }
        }
        shots.erase(std::remove_if(shots.begin(), shots.end(), [](const Shot& s) { return s.life <= 0; }), shots.end());
    }

    void Game::updateHazards()
    {
        // The ghost ship fires on the camp
        if (phase == Phase::Night && day == 4)
        {
            float elapsed = phaseTotal - phaseTime;
            if (elapsed > 14 && int32_t(elapsed / 6) != int32_t((elapsed - DT) / 6))
            {
                const Hero& h = heroes[size_t(mRng.randomInRange(0, int32_t(heroes.size()) - 1))];
                hazards.push_back({h.pos + Vec{randomRange(-1, 1), randomRange(-1, 1)}, 1.5f, 1.6f, 1.6f, 18, false});
            }
        }

        for (auto& z : hazards)
        {
            z.delay -= DT;
            if (z.delay > 0)
                continue;
            emit(z.ink ? EventType::Splash : EventType::Slam, z.pos, z.radius);
            for (auto& h : heroes)
                if (distance(h.pos, z.pos) < z.radius)
                    damageHero(h, z.damage);
            for (auto& f : forts)
                if (distance(f.pos, z.pos) < z.radius)
                    f.hp -= z.damage;
            for (auto& s : structures)
                if (distance(Vec::centreOf(s.tile), z.pos) < z.radius)
                    s.hp -= z.damage;
            if (distance(campPos(), z.pos) < z.radius + 0.6f)
            {
                damageTent(z.damage);
            }
            if (z.ink)
            {
                for (auto& f : fires)
                {
                    if (f.lit && distance(f.pos, z.pos) < z.radius)
                    {
                        f.lit = false;
                        f.heat = 0;
                        f.relight = 0;
                        emit(EventType::FireOut, f.pos);
                    }
                }
            }
        }
        hazards.erase(std::remove_if(hazards.begin(), hazards.end(), [](const Hazard& z) { return z.delay <= 0; }), hazards.end());
    }

    void Game::updatePickups()
    {
        for (auto& p : pickups)
        {
            p.age += DT;
            Hero* h = p.age > 0.4f ? nearestHero(p.pos, 2.2f) : nullptr;
            if (!h)
                continue;
            p.pos = p.pos + (h->pos - p.pos).normalised() * (6 * DT);
            if (distance(p.pos, h->pos) < 0.4f)
            {
                addFood(p.food, p.pos);
                p.food = 0;
            }
        }
        pickups.erase(std::remove_if(pickups.begin(), pickups.end(), [](const Pickup& p) { return p.food <= 0; }), pickups.end());
    }
}
