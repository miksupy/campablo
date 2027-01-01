#include "../core/bot.h"
#include "../core/game.h"
#include <gtest/gtest.h>

using namespace Camp;

namespace
{
    const std::vector<HeroId> PARTY = {HeroId::FireStarter, HeroId::Navigator, HeroId::Cook};

    /// A camp with nothing hostile around and steady weather
    struct Quiet : Game
    {
        explicit Quiet(const std::vector<HeroId>& party = PARTY) : Game(7, party)
        {
            enemies.clear();
            map->spots.clear(); // opening a cooler would stop the clock
            // Skip the walk in
            for (auto& h : heroes)
                h.pos = Vec::centreOf(map->clearings.front());
            EXPECT_TRUE(makeCamp(map->clearings.front()));
            for (size_t i = 0; i < heroes.size(); i++)
            {
                float angle = 0.8f + float(i) * 1.1f;
                Vec at = fires[0].pos + Vec{std::cos(angle), std::sin(angle)} * 1.6f;
                heroes[i].pos = heroes[i].anchor = map->walkable(at.tile()) ? at : fires[0].pos;
            }
            setRain(false, 1000);
            events.clear();
        }
        void run(float seconds)
        {
            for (int32_t i = 0; i < int32_t(seconds / DT); i++)
                step();
        }
        bool saw(EventType type) const
        {
            for (const auto& e : events)
                if (e.type == type)
                    return true;
            return false;
        }
        void sendAway()
        {
            for (auto& h : heroes)
                h.pos = h.anchor = Vec::centreOf(map->clearings.back());
        }
    };
}

TEST(Map, everySpotCanBeReachedInEveryBiome)
{
    for (uint32_t seed = 0; seed < 60; seed++)
    {
        Random::RngMersenneTwister rng(seed);
        Map map(rng, BiomeId(seed % uint32_t(BiomeId::Count)), 1 + int32_t(seed % 5));
        EXPECT_TRUE(map.walkable(map.camp));
        EXPECT_EQ(map.ground(map.krakenPos), Ground::Deep);
        EXPECT_TRUE(map.canCamp(map.camp)) << seed;
        EXPECT_TRUE(map.reachable(map.trailhead)) << seed;
        int32_t food = 0;
        for (const auto& s : map.spots)
        {
            EXPECT_TRUE(map.reachable(s.pos.tile()));
            food += s.food;
        }
        EXPECT_GE(food, 8) << "seed " << seed;
    }
}

TEST(Rain, putsOutCampfires)
{
    Quiet g;
    g.sendAway();
    g.setRain(true, 1000);
    g.run(5);
    EXPECT_TRUE(g.fires[0].lit);
    g.run(6);
    EXPECT_FALSE(g.fires[0].lit);
    EXPECT_TRUE(g.saw(EventType::FireOut));
}

TEST(Rain, onlyTheFireStarterCanRelightInIt)
{
    for (bool starter : {false, true})
    {
        Quiet g({starter ? HeroId::FireStarter : HeroId::Cook});
        g.fires[0].lit = false;
        g.fires[0].heat = 0;
        g.setRain(true, 1000);
        g.run(4);
        EXPECT_EQ(g.saw(EventType::FireLit), starter);
    }
}

TEST(Rain, anyoneCanRelightWhenItIsDry)
{
    Quiet g({HeroId::Cook});
    g.fires[0].lit = false;
    g.run(4);
    EXPECT_TRUE(g.fires[0].lit);
}

TEST(Fire, healsOnlyWhileItBurns)
{
    Quiet g;
    g.heroes[2].hp = 20;
    g.run(2);
    EXPECT_GT(g.heroes[2].hp, 25);

    Quiet cold({HeroId::Cook});
    cold.setRain(true, 1000);
    cold.fires[0].lit = false;
    cold.heroes[0].hp = 20;
    cold.run(2);
    EXPECT_FLOAT_EQ(cold.heroes[0].hp, 20);
}

TEST(Wet, slowsYouDownAndFireDriesYou)
{
    Quiet g;
    Hero& h = g.heroes[0];
    float dry = g.heroSpeed(h);
    h.wet = 1;
    EXPECT_NEAR(g.heroSpeed(h), dry * 0.55f, 0.01f);
    g.boons[size_t(BoonId::DrySocks)] = 1;
    EXPECT_GT(g.heroSpeed(h), dry * 0.75f);
    g.run(6);
    EXPECT_FLOAT_EQ(h.wet, 0);
}

TEST(Wet, rainSoaksYouUnlessYouAreInTheTent)
{
    Quiet g;
    g.finishJob(JobId::Tent);
    g.setRain(true, 1000);
    g.fires[0].lit = false;
    g.heroes[0].pos = g.heroes[0].anchor = g.campPos();
    g.heroes[1].pos = g.heroes[1].anchor = Vec::centreOf(g.map->clearings.back());
    g.run(5);
    EXPECT_FLOAT_EQ(g.heroes[0].wet, 0);
    EXPECT_GT(g.heroes[1].wet, 0.3f);
}

TEST(Night, strengthensEnemies)
{
    Quiet g;
    Enemy byDay = g.spawn(EnemyId::Bear, g.campPos());
    g.startNight();
    Enemy byNight = g.spawn(EnemyId::Bear, g.campPos());
    EXPECT_FLOAT_EQ(byNight.maxHp, byDay.maxHp * 1.25f);
    EXPECT_FLOAT_EQ(byNight.damage, byDay.damage * 1.35f);
    EXPECT_FLOAT_EQ(byNight.speed, byDay.speed * 1.15f);
}

TEST(Night, fallsWhenTheDayIsOver)
{
    Quiet g;
    g.run(Game::DAY_LENGTH - 1);
    EXPECT_EQ(g.phase, Phase::Day);
    g.run(2);
    EXPECT_EQ(g.phase, Phase::Night);
}

TEST(Food, feedsThePartyAtDusk)
{
    Quiet g;
    g.food = 5;
    g.startNight();
    EXPECT_EQ(g.food, 2);
    EXPECT_FALSE(g.hungry);

    Quiet starving;
    starving.food = 2;
    starving.startNight();
    EXPECT_EQ(starving.food, 0);
    EXPECT_TRUE(starving.hungry);
}

TEST(Food, buysDefences)
{
    Quiet g;
    Misc::Point spot = g.map->camp + Misc::Point(3, 0);
    g.food = def(BuildId::Fence).cost;
    EXPECT_TRUE(g.build(BuildId::Fence, spot));
    EXPECT_EQ(g.food, 0);
    EXPECT_FALSE(g.build(BuildId::Fence, g.map->camp + Misc::Point(0, 3)));
}

TEST(Food, raccoonsStealItAndDropItWhenCaught)
{
    Quiet g;
    g.sendAway();
    g.startNight();
    g.food = 10;
    Enemy& thief = g.spawn(EnemyId::Raccoon, g.campPos() + Vec{1, 1});
    thief.awake = true;
    thief.home = Vec::centreOf(g.map->clearings[1]);
    const int32_t id = thief.id;
    g.run(1.8f);
    EXPECT_LT(g.food, 10);
    const Enemy* e = g.findEnemy(id);
    ASSERT_TRUE(e);
    EXPECT_TRUE(e->fleeing);
    int32_t stolen = e->stolen;
    EXPECT_GT(stolen, 0);
    g.damageEnemy(const_cast<Enemy&>(*e), 1000);
    ASSERT_FALSE(g.pickups.empty());
    EXPECT_GE(g.pickups[0].food, stolen);
}

TEST(Ghosts, takeHalfDamageOutsideTheLight)
{
    Quiet g;
    g.sendAway();
    Enemy lit = g.spawn(EnemyId::GhostPirate, g.fires[0].pos);
    Enemy dark = g.spawn(EnemyId::GhostPirate, Vec::centreOf(g.map->krakenPos));
    float hp = lit.hp;
    g.damageEnemy(lit, 10);
    g.damageEnemy(dark, 10);
    EXPECT_FLOAT_EQ(hp - lit.hp, 10);
    EXPECT_FLOAT_EQ(hp - dark.hp, 5);
}

TEST(Heroes, everyAbilityDoesItsJob)
{
    Quiet g({HeroId::FireStarter, HeroId::Navigator, HeroId::Cook, HeroId::TentPoles, HeroId::Angler, HeroId::Guitarist});
    Vec aim = g.heroes[0].pos + Vec{2, 0};
    size_t fires = g.fires.size();
    EXPECT_TRUE(g.useAbility(0, aim));
    EXPECT_EQ(g.fires.size(), fires + 1);
    EXPECT_FALSE(g.useAbility(0, aim)) << "still on cooldown";

    float speed = g.heroSpeed(g.heroes[0]);
    EXPECT_TRUE(g.useAbility(1, aim));
    EXPECT_FLOAT_EQ(g.heroSpeed(g.heroes[0]), speed * 1.5f);

    g.heroes[0].hp = 10;
    int32_t food = g.food;
    EXPECT_TRUE(g.useAbility(2, aim));
    EXPECT_FLOAT_EQ(g.heroes[0].hp, 55);
    EXPECT_EQ(g.food, food - 2);

    EXPECT_TRUE(g.useAbility(3, aim));
    EXPECT_EQ(g.forts.size(), 1u);

    int32_t bear = g.spawn(EnemyId::Bear, g.heroes[4].pos + Vec{5, 0}).id;
    EXPECT_TRUE(g.useAbility(4, g.heroes[4].pos + Vec{5, 0}));
    EXPECT_LT(distance(g.findEnemy(bear)->pos, g.heroes[4].pos), 3.5f);
    EXPECT_GT(g.findEnemy(bear)->stun, 1);

    int32_t gull = g.spawn(EnemyId::Gull, g.heroes[5].pos + Vec{2, 0}).id;
    EXPECT_TRUE(g.useAbility(5, aim));
    EXPECT_GT(g.findEnemy(gull)->stun, 2);
}

TEST(Heroes, helpEachOtherUp)
{
    Quiet g;
    g.damageHero(g.heroes[0], 1000);
    EXPECT_TRUE(g.heroes[0].down);
    g.heroes[1].pos = g.heroes[1].anchor = g.heroes[0].pos;
    g.run(3.2f);
    EXPECT_FALSE(g.heroes[0].down);
}

TEST(Run, endsWhenEveryoneIsDownOrTheTentIsGone)
{
    Quiet g;
    for (auto& h : g.heroes)
        g.damageHero(h, 1000);
    g.step();
    EXPECT_EQ(g.phase, Phase::Lost);

    Quiet tent;
    tent.tentHp = 0;
    tent.step();
    EXPECT_EQ(tent.phase, Phase::Lost);
}

TEST(Run, bearIsSlowedByAFenceItHasToBreak)
{
    Quiet g;
    g.sendAway();
    g.startNight();
    g.food = 200;
    // a closed ring
    for (int32_t y = -3; y <= 3; y++)
        for (int32_t x = -3; x <= 3; x++)
            if (std::max(std::abs(x), std::abs(y)) == 3)
                g.build(BuildId::Fence, g.map->camp + Misc::Point(x, y));
    size_t before = g.structures.size();
    ASSERT_GT(before, 12u);
    int32_t id = g.spawn(EnemyId::Bear, g.campPos() + Vec{5, 5}).id;
    const_cast<Enemy*>(g.findEnemy(id))->awake = true;
    g.run(4);
    EXPECT_FLOAT_EQ(g.tentHp, g.tentMaxHp);
    g.run(20);
    EXPECT_LT(g.structures.size(), before);
}

TEST(Run, isTheSameForTheSameSeed)
{
    Game a(99, PARTY), b(99, PARTY);
    for (int32_t i = 0; i < 60 * 150; i++)
    {
        botPlay(a);
        a.step();
        botPlay(b);
        b.step();
    }
    EXPECT_EQ(a.food, b.food);
    EXPECT_EQ(a.kills, b.kills);
    EXPECT_FLOAT_EQ(a.heroes[0].pos.x, b.heroes[0].pos.x);
}

namespace
{
    /// One enemy that starts next to a trap by the tent and walks across it at night
    struct Trapped : Quiet
    {
        int32_t id = 0;
        float hp = 0, stun = 0;
        Trapped(BuildId trap, EnemyId type)
        {
            sendAway();
            finishJob(JobId::Latrine);
            startNight();
            food = 99;
            Misc::Point tile = map->camp + Misc::Point(3, 0);
            EXPECT_TRUE(build(trap, tile));
            Enemy& e = spawn(type, Vec::centreOf(tile) + Vec{2.5f, 0});
            e.awake = true;
            id = e.id;
            hp = e.hp;
            for (int32_t i = 0; i < 60 * 4; i++)
            {
                step();
                if (const Enemy* now = findEnemy(id))
                    stun = std::max(stun, now->stun);
            }
        }
    };
}

TEST(Traps, tinCansStunWhateverWalks)
{
    for (EnemyId type : {EnemyId::Raccoon, EnemyId::Bear, EnemyId::BearCaptain})
    {
        Trapped t(BuildId::TinCans, type);
        EXPECT_GT(t.stun, 0.9f) << def(type).name;
        ASSERT_TRUE(t.findEnemy(t.id));
        EXPECT_LT(t.findEnemy(t.id)->hp, t.hp) << def(type).name;
    }
    for (EnemyId type : {EnemyId::Gull, EnemyId::GhostPirate})
        EXPECT_FLOAT_EQ(Trapped(BuildId::TinCans, type).stun, 0) << def(type).name;
}

TEST(Traps, tinCansResetAndWorkAgain)
{
    Trapped t(BuildId::TinCans, EnemyId::Bear);
    t.enemies.clear();
    t.run(7);
    t.events.clear();
    t.spawn(EnemyId::Bear, Vec::centreOf(t.structures[0].tile)).awake = true;
    t.run(1);
    EXPECT_TRUE(t.saw(EventType::Stun));
}

TEST(Traps, citronellaKillsMosquitoesAndLightsUpGhosts)
{
    Trapped t(BuildId::Citronella, EnemyId::Mosquito);
    EXPECT_FALSE(t.findEnemy(t.id));

    Trapped g(BuildId::Citronella, EnemyId::GhostPirate);
    g.fires.clear();
    EXPECT_TRUE(g.isLit(Vec::centreOf(g.structures[0].tile) + Vec{2, 0}));
}

TEST(Traps, aFenceIsBrokenEvenWithSomeoneRightBehindIt)
{
    Quiet g({HeroId::Cook});
    g.finishJob(JobId::Latrine);
    g.startNight();
    Structure fence;
    fence.type = BuildId::Fence;
    fence.hp = fence.maxHp = 90;
    fence.tile = g.map->camp + Misc::Point(3, 0);
    g.structures.push_back(fence);
    // Too far to be hit, too close to walk around
    const Vec at = Vec::centreOf(fence.tile);
    Enemy& bear = g.spawn(EnemyId::Bear, at + Vec{0.6f, 0});
    bear.awake = true;
    bear.maxHp = bear.hp = 100000;
    for (int32_t i = 0; i < 60 * 15 && !g.structures.empty(); i++)
    {
        g.heroes[0].hp = g.heroes[0].maxHp;
        g.heroes[0].pos = g.heroes[0].anchor = at - Vec{0.75f, 0};
        g.step();
    }
    EXPECT_TRUE(g.structures.empty());
}

TEST(Camp, startsInTheBackpacks)
{
    Game g(7, PARTY);
    EXPECT_FALSE(g.campMade);
    EXPECT_GT(distance(g.heroes[0].pos, Vec::centreOf(g.map->clearings.front())), 10);
    EXPECT_FALSE(g.canAssign(0, JobId::Tent));
    EXPECT_FALSE(g.canBuild(BuildId::Fence, g.map->clearings.front() + Misc::Point(3, 0)));
    EXPECT_FALSE(g.makeCamp(g.map->clearings.front())) << "nobody is there yet";

    float loaded = g.heroSpeed(g.heroes[0]);
    g.heroes[0].pos = Vec::centreOf(g.map->clearings.front());
    EXPECT_TRUE(g.makeCamp(g.map->clearings.front()));
    EXPECT_GT(g.heroSpeed(g.heroes[0]), loaded);
    EXPECT_TRUE(g.canAssign(0, JobId::Tent));
    EXPECT_FALSE(g.canMakeCamp(g.map->clearings.front() + Misc::Point(1, 0))) << "only once a day";
}

TEST(Camp, goesWhereThePlayerWantsIfThereIsRoom)
{
    for (uint32_t seed = 1; seed <= 20; seed++)
    {
        Game g(seed, PARTY);
        int32_t places = 0;
        for (int32_t y = 0; y < Map::SIZE; y++)
            for (int32_t x = 0; x < Map::SIZE; x++)
                places += g.map->canCamp(Misc::Point(x, y));
        EXPECT_GT(places, 40) << seed;
        for (const auto& s : g.map->spots)
            EXPECT_FALSE(g.map->canCamp(s.pos.tile()));
    }
}

TEST(Camp, isMadeOnTheSpotWhenNightFalls)
{
    Game g(7, PARTY);
    g.enemies.clear();
    Vec where = g.heroes[0].pos;
    g.skipToNight();
    g.step();
    EXPECT_EQ(g.phase, Phase::Night);
    EXPECT_TRUE(g.campMade);
    EXPECT_FALSE(g.tentUp());
    EXPECT_LT(distance(g.campPos(), where), 12);
    EXPECT_EQ(g.map->ground(g.map->krakenPos), Ground::Deep);
}

TEST(Camp, thePlaceMatters)
{
    auto digging = [](Site site) {
        Quiet g({HeroId::Cook});
        g.site = site;
        return g.jobRate(g.heroes[0], JobId::Latrine);
    };
    EXPECT_GT(digging(Site::Lakeside), digging(Site::Open));
    EXPECT_LT(digging(Site::Woods), digging(Site::Open));
}

TEST(Jobs, takeTimeAndGoFasterTogether)
{
    auto secondsToPitch = [](size_t workers) {
        Quiet g({HeroId::FireStarter, HeroId::Cook});
        for (size_t i = 0; i < workers; i++)
            g.assign(int32_t(i), JobId::Tent);
        float seconds = 0;
        for (; !g.tentUp() && seconds < 90; seconds += Game::DT)
            g.step();
        EXPECT_EQ(g.heroes[0].job, JobId::Count) << "a finished job lets go of people";
        return seconds;
    };
    float one = secondsToPitch(1), two = secondsToPitch(2);
    EXPECT_GT(one, def(JobId::Tent).seconds);
    EXPECT_LT(one, def(JobId::Tent).seconds + 4);
    EXPECT_LT(two, one * 0.65f);
}

TEST(Jobs, anotherOrderTakesYouOffTheJobButKeepsTheProgress)
{
    Quiet g;
    g.assign(0, JobId::Latrine);
    g.run(15);
    float progress = g.jobProgress(JobId::Latrine);
    EXPECT_GT(progress, 0.1f);
    g.orderMove({0}, g.campPos() + Vec{3, 3});
    EXPECT_EQ(g.heroes[0].job, JobId::Count);
    g.run(5);
    EXPECT_FLOAT_EQ(g.jobProgress(JobId::Latrine), progress);
}

TEST(Jobs, anUnpitchedTentKeepsNobodyDryAndTearsEasily)
{
    Quiet g;
    EXPECT_FALSE(g.isSheltered(g.campPos()));
    float before = g.tentHp;
    g.damageTent(10);
    EXPECT_FLOAT_EQ(before - g.tentHp, 20);
    g.finishJob(JobId::Tent);
    EXPECT_TRUE(g.isSheltered(g.campPos()));
    before = g.tentHp;
    g.damageTent(10);
    EXPECT_FLOAT_EQ(before - g.tentHp, 10);
}

TEST(Jobs, dinnerNeedsAFireAndMakesTheNightEasier)
{
    Quiet g({HeroId::Cook, HeroId::Navigator});
    g.setRain(true, 1000);
    g.fires[0].lit = false;
    g.assign(0, JobId::Dinner);
    g.run(12);
    EXPECT_FLOAT_EQ(g.jobProgress(JobId::Dinner), 0);
    g.setRain(false, 1000);
    g.run(13); // relights it first
    EXPECT_TRUE(g.job(JobId::Dinner).done);
    EXPECT_FALSE(g.wellFed) << "nobody eats before dusk";

    g.heroes[1].hp = 10;
    g.startNight();
    EXPECT_TRUE(g.wellFed);
    EXPECT_GT(g.heroes[1].hp, 20);
    Enemy bear = g.spawn(EnemyId::Bear, g.campPos());
    float hp = bear.hp;
    g.damageEnemy(bear, 10);
    EXPECT_FLOAT_EQ(hp - bear.hp, 11.5f);
}

TEST(Jobs, latrineTakesLongerInHardGroundAndLessInRain)
{
    Quiet g({HeroId::Cook});
    const Hero& h = g.heroes[0];
    float woods = g.jobRate(h, JobId::Latrine);
    g.setRain(true, 1000);
    EXPECT_GT(g.jobRate(h, JobId::Latrine), woods);
    g.setRain(false, 1000);
    g.map->biome = BiomeId::GullRocks;
    EXPECT_LT(g.jobRate(h, JobId::Latrine), woods);
}

TEST(Jobs, withoutALatrinePeopleWanderOffAtNight)
{
    for (bool dug : {false, true})
    {
        Quiet g;
        g.setRain(false, 1000);
        if (dug)
            g.finishJob(JobId::Latrine);
        g.startNight();
        g.run(13);
        EXPECT_EQ(g.saw(EventType::CaughtShort), !dug);
        bool away = false;
        for (const auto& h : g.heroes)
            away = away || h.bushTime > 0;
        EXPECT_EQ(away, !dug);
    }
}

TEST(Jobs, theFenceGoesUpPieceByPieceAndIsMended)
{
    Quiet g;
    g.food = 0;
    ASSERT_GT(g.fenceSections(), 8);
    g.assign(0, JobId::Fence);
    g.run(12);
    int32_t some = g.fenceStanding();
    EXPECT_GT(some, 2);
    EXPECT_LT(some, g.fenceSections());
    for (int32_t i = 1; i < 3; i++)
        g.assign(i, JobId::Fence);
    g.run(50);
    EXPECT_EQ(g.fenceStanding(), g.fenceSections());
    EXPECT_TRUE(g.job(JobId::Fence).done);
    EXPECT_EQ(g.food, 0);

    g.structures[0].hp = 0;
    g.run(0.1f);
    EXPECT_TRUE(g.canAssign(0, JobId::Fence));
    g.assign(0, JobId::Fence);
    g.run(8);
    EXPECT_EQ(g.fenceStanding(), g.fenceSections());
}

TEST(Jobs, duskSendsEveryoneToTheDefence)
{
    Quiet g;
    g.assign(0, JobId::Latrine);
    g.run(3);
    g.startNight();
    EXPECT_EQ(g.heroes[0].job, JobId::Count);
    EXPECT_TRUE(g.canAssign(0, JobId::Latrine));
}

namespace
{
    int32_t playRuns(bool jobs)
    {
        const HeroId parties[][3] = {{HeroId::FireStarter, HeroId::Navigator, HeroId::Cook},
                                     {HeroId::FireStarter, HeroId::Cook, HeroId::TentPoles},
                                     {HeroId::Angler, HeroId::Guitarist, HeroId::Cook}};
        int32_t won = 0, reached[DAYS + 1] = {};
        for (uint32_t seed = 1; seed <= 30; seed++)
        {
            const auto& p = parties[seed % 3];
            Game g(seed, {p[0], p[1], p[2]});
            while (g.phase != Phase::Won && g.phase != Phase::Lost && g.time < 3600)
            {
                botPlay(g, jobs);
                g.step();
                g.events.clear();
            }
            EXPECT_LT(g.time, 3600) << "a run never ended, seed " << seed;
            won += g.phase == Phase::Won;
            reached[g.nightsSurvived()]++;
        }
        printf("%s: won %d of 30, nights survived:", jobs ? "with jobs" : "without jobs", won);
        for (int32_t n : reached)
            printf(" %d", n);
        printf("\n");
        return won;
    }
}

TEST(Run, canBeWonAndLostAndTheJobsMatter)
{
    int32_t with = playRuns(true), without = playRuns(false);
    EXPECT_GT(with, 0);
    EXPECT_LT(with, 30);
    EXPECT_GT(with, without);
}
