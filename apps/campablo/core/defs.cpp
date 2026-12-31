#include "defs.h"
#include <misc/assert.h>

namespace Camp
{
    // clang-format off
    static const HeroDef heroes[] = {
        {"Aino", "Fire Starter", "Campfire", "Lights a new campfire, even in the rain. Burns whatever stands next to it.",
         "It's fine. I've done this before.", 80, 11, 4.5f, 0.85f, 3.0f, 22, 0, 0, {1, 1, 1, 1.5f}},
        {"Otto", "Navigator", "Bearings", "Everyone runs 50% faster and nearby enemies take 35% more damage for 7 seconds.",
         "We're not lost. We're early.", 75, 10, 5.2f, 0.80f, 3.3f, 18, 0, 0, {1.5f, 1, 0.75f, 1}},
        {"Mikko", "Cook", "Hot Stew", "Heals everyone for 45 and dries them off. Costs 2 food.",
         "Who touched my good pan?", 115, 17, 1.25f, 0.80f, 2.9f, 16, 2, 0, {1, 2, 1, 1}},
        {"Jaska", "The One Who Forgot The Tent Poles", "Improvised Shelter", "Throws up a tarp fort that enemies attack instead. It keeps rain off.",
         "I said I was sorry.", 150, 13, 1.25f, 0.90f, 2.7f, 20, 0, 0, {0.5f, 1, 2, 1.25f}},
        {"Veera", "Angler", "Big Cast", "Hooks every enemy in a line, hurts them and drags them in, stunned.",
         "Shh. You'll scare the fish.", 85, 15, 5.6f, 1.15f, 3.0f, 14, 0, 3, {1, 1.5f, 1, 1}},
        {"Eetu", "The One Who Brought A Guitar", "That One Song", "Nobody can bear it. Stuns everything nearby for 3 seconds.",
         "Anyway, here's another one.", 95, 9, 3.6f, 0.65f, 3.0f, 19, 0, 7, {1, 1, 0.75f, 1.5f}},
    };

    static const EnemyDef enemies[] = {
        {"Mosquito swarm", 11, 2.5f, 0.7f, 0.7f, 2.9f, 0.22f, 6.0f, true, false, false},
        {"Raccoon thief", 32, 4, 0.9f, 0.9f, 3.3f, 0.3f, 4.5f, false, false, false},
        {"Gull", 24, 6, 0.8f, 1.5f, 3.6f, 0.3f, 5.5f, true, false, false},
        {"Cursed pike", 42, 8, 2.8f, 1.7f, 2.2f, 0.35f, 3.6f, false, false, false},
        {"Bear", 150, 17, 1.2f, 1.6f, 2.2f, 0.5f, 3.8f, false, false, false},
        {"Ghost pirate", 48, 9, 1.0f, 1.1f, 1.9f, 0.35f, 6.0f, true, true, false},
        {"Ghost gunner", 36, 8, 4.8f, 2.2f, 1.6f, 0.35f, 7.0f, true, true, false},
        {"Bear Captain", 1000, 24, 1.5f, 1.5f, 2.1f, 0.7f, 99, false, false, true},
        {"Tentacle", 120, 16, 2.3f, 2.4f, 0, 0.5f, 99, false, false, false},
        {"The Kraken", 1300, 15, 9.0f, 3.0f, 0, 1.6f, 99, false, false, true},
    };

    static const BoonDef boons[] = {
        {"Dry Socks", "Wet gear slows you half as much.", 1},
        {"Long Matches", "Anyone can relight fires in the rain. Fires last twice as long in it.", 1},
        {"Marshmallows", "Campfires heal 60% faster.", 2},
        {"Bug Spray", "Mosquitoes do half damage and take double.", 1},
        {"Bear Bell", "Bears of any rank do 30% less damage.", 1},
        {"Trail Mix", "Everyone moves 15% faster.", 2},
        {"Sharp Sticks", "Everyone does 20% more damage.", 3},
        {"Sleeping Bags", "Everyone gets 25 more health.", 2},
        {"Big Cooler", "Find 25% more food. Thieves get away with half.", 1},
        {"Duct Tape", "Tent and fences get 60% more health.", 1},
        {"Head Torches", "Night makes enemies only half as strong. You see further.", 1},
        {"Ghost Stories", "Ghosts take full damage in the dark too.", 1},
        {"Second Breakfast", "Abilities recharge 20% faster.", 2},
        {"Fishing Licence", "Fishing spots give double food, and pikes do half damage.", 1},
    };

    static const BuildDef builds[] = {
        {"Log fence", "Blocks anything on foot.", 3, 90},
        {"Citronella", "Hurts bugs, lights up ghosts. Rain can't touch it.", 5, 40},
        {"Tin cans", "Stuns whoever walks into it. Not ghosts. Resets.", 4, 30},
    };

    static const JobDef jobs[] = {
        {"Tent", "Until it stands it keeps nobody dry, and attacks on it hurt twice as much.", 22, 1.7f},
        {"Dinner", "Needs a burning fire. A hot meal heals everyone and makes them hit 15% harder all night.", 16, 1.1f},
        {"Latrine", "Hard ground, long job. Rain softens it. Without one, people wander off at night.", 60, 1.0f},
        {"Fence", "Puts logs around the camp one by one, and replaces broken ones. Costs no food.", 2.5f, 1.2f},
    };

    static const BiomeDef biomes[] = {
        {"Berry Woods", "Plenty of berries. The bears know.", 1},
        {"Reedy Marsh", "Good fishing, wet feet, mosquitoes.", 0.7f},
        {"Gull Rocks", "Two lost coolers. Gulls want your lunch.", 1.35f},
        {"Wreck Cove", "Three lost coolers, and their owners.", 0.85f},
    };
    // clang-format on

    template <typename T, size_t N, typename Id> static const T& lookup(const T (&table)[N], Id id)
    {
        static_assert(N == size_t(Id::Count), "every id needs an entry");
        release_assert(int32_t(id) >= 0 && int32_t(id) < int32_t(Id::Count));
        return table[size_t(id)];
    }

    const HeroDef& def(HeroId id) { return lookup(heroes, id); }
    const EnemyDef& def(EnemyId id) { return lookup(enemies, id); }
    const BoonDef& def(BoonId id) { return lookup(boons, id); }
    const BuildDef& def(BuildId id) { return lookup(builds, id); }
    const BiomeDef& def(BiomeId id) { return lookup(biomes, id); }
    const JobDef& def(JobId id) { return lookup(jobs, id); }

    const char* nightName(int32_t day)
    {
        static const char* names[DAYS] = {"Whine in the dark", "Something in the bins", "The Bear Captain", "Lanterns on the water", "The Kraken"};
        return names[(day - 1) % DAYS];
    }

    const char* nightHint(int32_t day)
    {
        static const char* hints[DAYS] = {"Mosquitoes and thieves. Stay by the fire and guard the tent.",
                                          "Raccoons steal food. Drop them before they get away.",
                                          "He charges in a straight line. Step out of the way.",
                                          "Ghosts are only solid in firelight. Keep the fires going.",
                                          "Cut the tentacles to hurt it. Its ink puts out fires."};
        return hints[(day - 1) % DAYS];
    }
}
