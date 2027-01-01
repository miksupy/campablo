#include "bot.h"

namespace Camp
{
    static void useAbilities(Game& game)
    {
        for (int32_t i = 0; i < int32_t(game.heroes.size()); i++)
        {
            const Hero& h = game.heroes[size_t(i)];
            if (!game.canUseAbility(i))
                continue;
            int32_t close = 0;
            Vec aim = h.pos;
            float nearest = 6;
            for (const auto& e : game.enemies)
            {
                float d = distance(e.pos, h.pos);
                if (d < 5)
                    close += def(e.type).maxHp > 100 ? 3 : 1;
                if (d < nearest)
                {
                    nearest = d;
                    aim = e.pos;
                }
            }
            bool use = close >= 3;
            if (h.id == HeroId::Cook)
            {
                float missing = 0;
                for (const auto& o : game.heroes)
                    missing += o.down ? 0 : o.maxHp - o.hp;
                use = missing > 70 && game.food >= 2;
            }
            if (use)
                game.useAbility(i, aim);
        }
    }

    /// Everyone pitches the tent. Then the best digger stays at the camp and does the rest.
    static void giveJobs(Game& game)
    {
        int32_t keeper = 0;
        for (int32_t i = 0; i < int32_t(game.heroes.size()); i++)
        {
            const Hero& h = game.heroes[size_t(i)];
            if (h.job == JobId::Count && game.canAssign(i, JobId::Tent))
                game.assign(i, JobId::Tent);
            if (def(h.id).skill[size_t(JobId::Latrine)] > def(game.heroes[size_t(keeper)].id).skill[size_t(JobId::Latrine)])
                keeper = i;
        }
        if (game.heroes[size_t(keeper)].job != JobId::Count)
            return;
        for (JobId id : {JobId::Dinner, JobId::Latrine, JobId::Fence})
        {
            if (game.canAssign(keeper, id))
            {
                game.assign(keeper, id);
                return;
            }
        }
    }

    void botPlay(Game& game, bool jobs)
    {
        if (!game.offer.empty())
        {
            game.pickBoon(0);
            return;
        }
        if (game.phase == Phase::Dawn)
        {
            if (game.tentHp < game.tentMaxHp * 0.6f && game.repairTent())
                return;
            if (game.food >= game.trickCost() + 6 && game.buyTrick())
                return;
            game.nextDay(0);
            return;
        }

        // Decide four times a second, like a person would
        if (int32_t(game.time * 4) == int32_t((game.time - double(Game::DT)) * 4) && game.time > 0.1)
            return;

        useAbilities(game);
        if (!game.campMade && game.phase == Phase::Day)
        {
            // Straight to the clearing by the lake
            const Misc::Point place = game.map->clearings.front();
            std::vector<int32_t> everyone;
            for (int32_t i = 0; i < int32_t(game.heroes.size()); i++)
                everyone.push_back(i);
            if (!game.makeCamp(place))
                game.orderMove(everyone, Vec::centreOf(place));
            return;
        }
        if (jobs && game.phase == Phase::Day)
            giveJobs(game);

        std::vector<int32_t> all;
        Vec middle;
        for (int32_t i = 0; i < int32_t(game.heroes.size()); i++)
        {
            if (game.heroes[size_t(i)].job != JobId::Count)
                continue;
            all.push_back(i);
            middle = middle + game.heroes[size_t(i)].pos;
        }
        if (all.empty())
            return;
        middle = middle * (1.0f / float(all.size()));

        // Help up whoever is down
        for (const auto& h : game.heroes)
        {
            if (h.down)
            {
                game.orderMove(all, h.pos);
                return;
            }
        }

        const Vec home = game.fires.front().pos + Vec{0.6f, 0.6f};
        const bool goHome = game.phase == Phase::Night || game.dayLeft() < 8 + distance(middle, home) / 2.4f;
        if (goHome)
        {
            if (game.phase == Phase::Night && game.food > 8)
            {
                Misc::Point p = game.map->camp;
                for (Misc::Point o : {Misc::Point(3, 0), Misc::Point(0, 3), Misc::Point(-2, 2)})
                    if (game.build(BuildId::Citronella, p + o))
                        break;
            }
            // Whatever gets close to the tent comes first
            const Enemy* threat = nullptr;
            float closest = game.phase == Phase::Night ? 7.0f : 0.0f;
            for (const auto& e : game.enemies)
            {
                float d = distance(e.pos, game.campPos()) - (e.stolen > 0 ? 3.0f : 0.0f);
                if (e.awake && d < closest)
                {
                    closest = d;
                    threat = &e;
                }
            }
            if (threat)
            {
                game.orderAttack(all, threat->id);
                return;
            }
            for (int32_t i : all)
                if (distance(game.heroes[size_t(i)].pos, home) > 3 && game.heroes[size_t(i)].order == Order::None)
                    game.orderMove({i}, home);
            return;
        }

        for (const auto& e : game.enemies)
        {
            if (e.awake && e.type != EnemyId::Pike && distance(e.pos, middle) < 5)
            {
                game.orderAttack(all, e.id);
                return;
            }
        }

        const Spot* best = nullptr;
        float nearest = 1e9f;
        for (const auto& s : game.map->spots)
        {
            float d = distance(s.pos, middle) - (s.type == SpotType::Cooler ? 12.0f : 0.0f);
            if (!s.used && s.type != SpotType::OldFire && d < nearest)
            {
                nearest = d;
                best = &s;
            }
        }
        const Hero& leader = game.heroes[size_t(all[0])];
        if (best && (leader.order == Order::None ? distance(best->pos, leader.pos) > 1.3f : distance(best->pos, leader.target) > 0.9f))
            game.orderMove(all, best->pos);
        else if (!best)
            game.orderMove(all, home);
    }
}
