#pragma once
#include <cstdint>
#include <vector>

namespace Camp
{
    enum class Sfx : int32_t
    {
        Click,
        Hit,
        Hurt,
        Shoot,
        Food,
        Stolen,
        FireOut,
        FireLit,
        Ability,
        Build,
        Break,
        Slam,
        Roar,
        Night,
        Dawn,
        Heal,
        Down,
        Song,
        Splash,
        Win,
        Lose,
        // these play all the time, at a changing volume
        LoopRain,
        LoopFire,
        LoopNight,
        LoopWaves,
        Count
    };
    constexpr int32_t FIRST_LOOP = int32_t(Sfx::LoopRain);
    constexpr int32_t SAMPLE_RATE = 22050;

    /// Makes the sound from scratch, one channel, -1 to 1
    std::vector<float> synthesise(Sfx sfx);
}
