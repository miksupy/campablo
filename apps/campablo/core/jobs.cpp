#include "game.h"
#include <algorithm>

/// Work around the camp: the tent, dinner, the latrine and the fence.
namespace Camp
{
    namespace
    {
        constexpr int32_t FENCE_DISTANCE = 3;
        constexpr float DINNER_HEAL = 0.3f;
        constexpr float BUSH_SECONDS = 2.5f;
    }

    void Game::planJobs()
    {
        const Vec camp = campPos();
        jobs[size_t(JobId::Tent)].pos = camp;
        jobs[size_t(JobId::Dinner)].pos = fires.front().pos;

        // The latrine goes away from the lake, where nobody has to look at it
        const Vec inland = (camp - Vec::centreOf(map->krakenPos)).normalised();
        jobs[size_t(JobId::Latrine)].pos = Vec::centreOf(nearestWalkable(camp + inland * 5.5f).tile());

        for (int32_t y = -FENCE_DISTANCE; y <= FENCE_DISTANCE; y++)
            for (int32_t x = -FENCE_DISTANCE; x <= FENCE_DISTANCE; x++)
            {
                Misc::Point tile = map->camp + Misc::Point(x, y);
                bool taken = std::any_of(fires.begin(), fires.end(), [&](const Fire& f) { return f.pos.tile() == tile; });
                if (std::max(std::abs(x), std::abs(y)) == FENCE_DISTANCE && map->reachable(tile) && !taken)
                    fencePlan.push_back(tile);
            }
        // The side that faces the woods first
        std::stable_sort(fencePlan.begin(), fencePlan.end(), [&](const Misc::Point& a, const Misc::Point& b) {
            Vec da = Vec::centreOf(a) - camp, db = Vec::centreOf(b) - camp;
            return da.x * inland.x + da.y * inland.y > db.x * inland.x + db.y * inland.y;
        });
        jobs[size_t(JobId::Fence)].pos = fencePlan.empty() ? camp : Vec::centreOf(fencePlan.front());
        jobs[size_t(JobId::Fence)].done = fencePlan.empty();
    }

    // ---------------------------------------------------------------- questions

    int32_t Game::fenceStanding() const
    {
        return int32_t(std::count_if(fencePlan.begin(), fencePlan.end(), [&](const Misc::Point& p) {
            return std::any_of(structures.begin(), structures.end(), [&](const Structure& s) { return s.tile == p; });
        }));
    }

    const Misc::Point* Game::nextSection(Vec from) const
    {
        const Misc::Point* best = nullptr;
        float nearest = 1e9f;
        for (size_t i = 0; i < fencePlan.size(); i++)
        {
            const Misc::Point& p = fencePlan[i];
            if (std::any_of(structures.begin(), structures.end(), [&](const Structure& s) { return s.tile == p; }))
                continue;
            // The first section in the plan decides where to start, after that go on next to the last one
            float d = distance(Vec::centreOf(p), from) + 0.05f * float(i);
            if (d < nearest)
            {
                nearest = d;
                best = &p;
            }
        }
        return best;
    }

    float Game::jobProgress(JobId id) const
    {
        const Job& j = job(id);
        if (j.done)
            return 1;
        if (id == JobId::Fence)
            return (float(fenceStanding()) + j.progress) / float(std::max(1, fenceSections()));
        return j.progress;
    }

    float Game::jobRate(const Hero& hero, JobId id) const
    {
        float rate = def(hero.id).skill[size_t(id)];
        if (id == JobId::Dinner && !fires.front().lit)
            return 0;
        if (id == JobId::Latrine)
            rate *= (raining ? 1.5f : 1.0f) / def(map->biome).digging;
        if (id == JobId::Latrine && site != Site::Open)
            rate *= site == Site::Lakeside ? 1.4f : 0.75f;
        return rate;
    }

    bool Game::canAssign(int32_t index, JobId id) const
    {
        return !isPaused() && campMade && id != JobId::Count && !heroes[size_t(index)].down && !job(id).done && !(id == JobId::Dinner && hungry);
    }

    // ---------------------------------------------------------------- orders

    void Game::assign(int32_t index, JobId id)
    {
        Hero& h = heroes[size_t(index)];
        if (id != JobId::Count && !canAssign(index, id))
            return;
        h.job = id;
        h.order = Order::None;
        h.path.clear();
        h.repath = 0;
        h.anchor = h.pos;
    }

    bool Game::work(Hero& h, float speed)
    {
        if (h.job == JobId::Count)
            return false;
        const JobDef& d = def(h.job);
        Job& j = jobs[size_t(h.job)];

        // Stay put while near enough, others may push a little
        float away = distance(h.pos, j.pos);
        if (away > d.reach + (h.moving ? 0.0f : 0.5f))
        {
            if (!followPath(h.pos, h.path, h.repath, j.pos, speed, false, nullptr))
                h.job = JobId::Count;
            return true;
        }
        h.path.clear();
        h.repath = 0;
        h.facing = (j.pos - h.pos).normalised();
        const float rate = jobRate(h, h.job);
        h.working = rate > 0;
        j.progress += DT * rate / d.seconds;
        return true;
    }

    // ---------------------------------------------------------------- every step

    void Game::updateJobs()
    {
        if (!campMade)
            return;
        for (int32_t i = 0; i < int32_t(JobId::Count); i++)
        {
            const JobId id = JobId(i);
            Job& j = jobs[size_t(i)];
            if (id == JobId::Fence)
            {
                // Broken sections open the job again
                if (const Misc::Point* next = nextSection(j.pos))
                {
                    j.done = false;
                    j.pos = Vec::centreOf(*next);
                    if (j.progress < 1)
                        continue;
                    Structure s;
                    s.type = BuildId::Fence;
                    s.tile = *next;
                    s.hp = s.maxHp = def(BuildId::Fence).hp * (stacks(BoonId::DuctTape) ? 1.6f : 1.0f);
                    s.homemade = true;
                    structures.push_back(s);
                    emit(EventType::Build, j.pos);
                    j.progress = 0;
                    if (const Misc::Point* after = nextSection(j.pos))
                        j.pos = Vec::centreOf(*after);
                    else
                        finishJob(id);
                }
                else if (!j.done)
                    finishJob(id);
            }
            else if (!j.done && j.progress >= 1)
                finishJob(id);
        }
    }

    void Game::finishJob(JobId id)
    {
        Job& j = jobs[size_t(id)];
        j.done = true;
        j.progress = 0;
        for (auto& h : heroes)
        {
            if (h.job != id)
                continue;
            h.job = JobId::Count;
            h.working = false;
            h.anchor = h.pos;
        }
        emit(EventType::JobDone, j.pos, 0, int32_t(id));
        if (id == JobId::Dinner && phase == Phase::Night && !hungry)
            serveDinner();
    }

    void Game::serveDinner()
    {
        wellFed = true;
        for (auto& h : heroes)
        {
            if (h.down)
                continue;
            float amount = h.maxHp * DINNER_HEAL;
            h.hp = std::min(h.maxHp, h.hp + amount);
            emit(EventType::Heal, h.pos, amount);
        }
    }

    void Game::updateBushes()
    {
        if (phase != Phase::Night || job(JobId::Latrine).done)
            return;
        mBushTimer -= DT;
        if (mBushTimer > 0)
            return;
        mBushTimer = randomRange(17, 23);

        std::vector<Hero*> able;
        for (auto& h : heroes)
            if (!h.down)
                able.push_back(&h);
        if (able.size() < 2) // nobody leaves their last friend alone
            return;
        Hero& h = *able[size_t(mRng.randomInRange(0, int32_t(able.size()) - 1))];
        float angle = randomRange(0, 6.2832f);
        h.bush = nearestWalkable(campPos() + Vec{std::cos(angle), std::sin(angle)} * 7.0f);
        h.bushTime = BUSH_SECONDS;
        h.path.clear();
        h.repath = 0;
        emit(EventType::CaughtShort, h.pos, 0, int32_t(h.id));
    }

    void Game::damageTent(float amount)
    {
        if (!campMade)
            return;
        // Canvas on the ground tears easily
        amount *= tentUp() ? 1.0f : 2.0f;
        tentHp -= amount;
        emit(EventType::TentHit, campPos(), amount);
    }
}
