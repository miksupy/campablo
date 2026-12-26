#include "sound.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <random>

namespace Camp
{
    namespace
    {
        constexpr float TAU = 6.2831853f;

        std::vector<float> make(float seconds, const std::function<float(float)>& f)
        {
            std::vector<float> out(size_t(seconds * float(SAMPLE_RATE)));
            for (size_t i = 0; i < out.size(); i++)
                out[i] = std::clamp(f(float(i) / float(SAMPLE_RATE)), -1.0f, 1.0f);
            return out;
        }

        float square(float phase) { return std::fmod(phase, 1.0f) < 0.5f ? 1.0f : -1.0f; }
        float triangle(float phase) { return 4 * std::abs(std::fmod(phase, 1.0f) - 0.5f) - 1; }

        /// Notes one after another
        std::vector<float> tune(const std::vector<float>& notes, float each, float ring, float volume)
        {
            return make(each * float(notes.size()) + ring, [=](float t) {
                float sum = 0;
                for (size_t i = 0; i < notes.size(); i++)
                {
                    float at = t - float(i) * each;
                    if (at > 0 && notes[i] > 0)
                        sum += (triangle(at * notes[i]) + 0.3f * std::sin(at * notes[i] * 2 * TAU)) * std::exp(-at * 3.2f / ring);
                }
                return sum * volume;
            });
        }
    }

    std::vector<float> synthesise(Sfx sfx)
    {
        std::mt19937 rng(uint32_t(sfx) + 11);
        auto noise = [&rng] { return float(rng() & 0xFFFF) / 32768.0f - 1; };
        float low = 0;
        auto smooth = [&](float amount) { return low += (noise() - low) * amount; };
        auto endless = [&](std::vector<float> s) {
            // fade the end into the start so that the loop has no seam
            size_t fade = size_t(SAMPLE_RATE / 2);
            for (size_t i = 0; i < fade; i++)
            {
                float k = float(i) / float(fade);
                s[i] = s[i] * k + s[s.size() - fade + i] * (1 - k);
            }
            s.resize(s.size() - fade);
            return s;
        };

        switch (sfx)
        {
            case Sfx::Click:
                return make(0.05f, [](float t) { return square(t * 660) * std::exp(-t * 70) * 0.25f; });
            case Sfx::Hit:
                return make(0.12f, [&](float t) { return (smooth(0.5f) * 0.9f + square(t * (240 - t * 900)) * 0.2f) * std::exp(-t * 30) * 0.6f; });
            case Sfx::Hurt:
                return make(0.2f, [&](float t) { return (triangle(t * (300 - t * 700)) + smooth(0.3f) * 0.5f) * std::exp(-t * 16) * 0.5f; });
            case Sfx::Shoot:
                return make(0.12f, [&](float t) { return smooth(0.7f - t * 4) * std::exp(-t * 26) * 0.35f; });
            case Sfx::Food:
                return tune({660, 880}, 0.06f, 0.16f, 0.25f);
            case Sfx::Stolen:
                return tune({520, 440, 330}, 0.07f, 0.16f, 0.3f);
            case Sfx::FireOut:
                return make(0.9f, [&](float t) { return noise() * std::exp(-t * 4) * 0.3f * std::min(1.0f, t * 40); });
            case Sfx::FireLit:
                return make(0.6f, [&](float t) { return smooth(0.12f + t * 0.2f) * std::sin(std::min(1.0f, t * 1.7f) * 3.14f) * 1.4f; });
            case Sfx::Ability:
                return make(0.35f, [](float t) { return triangle(t * (330 + t * 1400)) * std::exp(-t * 8) * 0.4f; });
            case Sfx::Build:
                return make(0.3f, [&](float t) {
                    float at = std::fmod(t, 0.15f);
                    return (smooth(0.4f) + triangle(at * 170)) * std::exp(-at * 45) * 0.6f;
                });
            case Sfx::Break:
                return make(0.4f, [&](float t) { return smooth(0.35f) * (noise() > 0.2f ? 1.0f : 0.2f) * std::exp(-t * 9) * 1.1f; });
            case Sfx::Slam:
                return make(0.6f, [&](float t) { return (std::sin(TAU * t * (75 - t * 50)) + smooth(0.15f)) * std::exp(-t * 7) * 0.9f; });
            case Sfx::Roar:
                return make(1.1f, [&](float t) {
                    float pitch = 85 + 25 * std::sin(t * 4) + smooth(0.02f) * 60;
                    return (square(t * pitch) * 0.4f + smooth(0.2f)) * std::sin(std::min(1.0f, t / 1.1f) * 3.14f) * 0.8f;
                });
            case Sfx::Night:
                return tune({220, 207.7f, 174.6f, 164.8f}, 0.28f, 0.9f, 0.3f);
            case Sfx::Dawn:
                return tune({392, 523.3f, 659.3f, 784}, 0.16f, 0.8f, 0.25f);
            case Sfx::Heal:
                return tune({523.3f, 659.3f, 784, 1046.5f}, 0.06f, 0.3f, 0.2f);
            case Sfx::Down:
                return tune({330, 262, 196}, 0.14f, 0.4f, 0.35f);
            case Sfx::Song:
                return tune({196, 246.9f, 293.7f, 392, 293.7f, 246.9f, 329.6f, 392}, 0.11f, 0.5f, 0.25f);
            case Sfx::Splash:
                return make(0.5f, [&](float t) { return smooth(0.5f - t * 0.8f) * std::exp(-t * 8) * std::min(1.0f, t * 60) * 0.9f; });
            case Sfx::Win:
                return tune({392, 392, 523.3f, 659.3f, 523.3f, 659.3f, 784, 1046.5f}, 0.17f, 1.2f, 0.25f);
            case Sfx::Lose:
                return tune({329.6f, 293.7f, 261.6f, 220, 0, 164.8f}, 0.24f, 1.2f, 0.3f);
            case Sfx::LoopRain:
                return endless(make(3.5f, [&](float) { return noise() * 0.10f + smooth(0.3f) * 0.18f; }));
            case Sfx::LoopFire: {
                float crack = 0;
                return endless(make(4.5f, [&, crack](float) mutable {
                    if (rng() % 2600 == 0)
                        crack = 0.7f;
                    crack *= 0.985f;
                    return smooth(0.05f) * 0.5f + noise() * crack * 0.6f;
                }));
            }
            case Sfx::LoopNight:
                return endless(make(4.5f, [&](float t) {
                    float chirp = std::fmod(t, 1.0f) < 0.42f ? std::max(0.0f, std::sin(t * TAU * 14)) : 0;
                    float far = std::fmod(t + 0.55f, 1.5f) < 0.3f ? std::max(0.0f, std::sin(t * TAU * 18)) : 0;
                    return std::sin(t * TAU * 3900) * chirp * 0.05f + std::sin(t * TAU * 4400) * far * 0.03f;
                }));
            case Sfx::LoopWaves:
                return endless(make(6.5f, [&](float t) { return smooth(0.06f) * (0.35f + 0.3f * std::sin(t * TAU / 3)) * 0.7f; }));
            case Sfx::Count:
                break;
        }
        return {};
    }
}
