#include "client.h"
#include <SDL.h>
#include <algorithm>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iostream>
#include <mutex>
#include <sstream>

/// The desktop version: a window, a keyboard and a mixer on top of SDL2.
namespace
{
    using namespace Camp;

    class SdlPlatform : public Platform
    {
    public:
        SdlPlatform()
        {
            for (int32_t i = 0; i < int32_t(Sfx::Count); i++)
                mSounds.push_back(synthesise(Sfx(i)));

            SDL_AudioSpec want;
            SDL_zero(want);
            want.freq = SAMPLE_RATE;
            want.format = AUDIO_F32SYS;
            want.channels = 1;
            want.samples = 512;
            want.userdata = this;
            want.callback = [](void* self, Uint8* out, int bytes) {
                static_cast<SdlPlatform*>(self)->mix(reinterpret_cast<float*>(out), size_t(bytes) / sizeof(float));
            };
            mDevice = SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);
            if (mDevice)
                SDL_PauseAudioDevice(mDevice, 0);
            else
                std::cerr << "No sound: " << SDL_GetError() << std::endl;

            if (char* path = SDL_GetPrefPath("campablo", "cursed-lake"))
            {
                mSavePath = std::string(path) + "save.txt";
                SDL_free(path);
            }
        }

        ~SdlPlatform() override
        {
            if (mDevice)
                SDL_CloseAudioDevice(mDevice);
        }

        void play(Sfx sfx, float volume, float pitch) override
        {
            std::lock_guard<std::mutex> lock(mMutex);
            if (mVoices.size() < 20)
                mVoices.push_back({size_t(sfx), 0, volume, pitch});
        }

        void setLoop(Sfx loop, float volume) override
        {
            std::lock_guard<std::mutex> lock(mMutex);
            mLoops[int32_t(loop) - FIRST_LOOP].wanted = volume;
        }

        void save(const std::string& data) override { std::ofstream(mSavePath) << data; }

        std::string load() override
        {
            std::ifstream in(mSavePath);
            std::stringstream all;
            all << in.rdbuf();
            return all.str();
        }

    private:
        struct Voice
        {
            size_t sound;
            double at;
            float volume, pitch;
        };
        struct Loop
        {
            size_t at = 0;
            float volume = 0, wanted = 0;
        };

        void mix(float* out, size_t count)
        {
            std::lock_guard<std::mutex> lock(mMutex);
            std::fill(out, out + count, 0.0f);
            for (auto& v : mVoices)
            {
                const auto& s = mSounds[v.sound];
                for (size_t i = 0; i < count && size_t(v.at) < s.size(); i++, v.at += double(v.pitch))
                    out[i] += s[size_t(v.at)] * v.volume * 0.5f;
            }
            mVoices.erase(std::remove_if(mVoices.begin(), mVoices.end(), [&](const Voice& v) { return size_t(v.at) >= mSounds[v.sound].size(); }),
                          mVoices.end());
            for (int32_t n = 0; n < int32_t(Sfx::Count) - FIRST_LOOP; n++)
            {
                Loop& l = mLoops[n];
                const auto& s = mSounds[size_t(FIRST_LOOP + n)];
                for (size_t i = 0; i < count; i++)
                {
                    l.volume += (l.wanted - l.volume) * 0.0002f;
                    out[i] += s[l.at] * l.volume * 0.5f;
                    l.at = (l.at + 1) % s.size();
                }
            }
            for (size_t i = 0; i < count; i++)
                out[i] = std::clamp(out[i], -1.0f, 1.0f);
        }

        std::vector<std::vector<float>> mSounds;
        std::vector<Voice> mVoices;
        Loop mLoops[int32_t(Sfx::Count) - FIRST_LOOP];
        std::mutex mMutex;
        SDL_AudioDeviceID mDevice = 0;
        std::string mSavePath;
    };

    int run()
    {
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
        SDL_Window* window =
            SDL_CreateWindow("Cursed Lake", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, Client::WIDTH * 2, Client::HEIGHT * 2, SDL_WINDOW_RESIZABLE);
        SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, -1, SDL_RENDERER_PRESENTVSYNC) : nullptr;
        if (window && !renderer)
            renderer = SDL_CreateRenderer(window, -1, 0); // the software renderer has no vsync
        SDL_Texture* texture =
            renderer ? SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, Client::WIDTH, Client::HEIGHT) : nullptr;
        if (!texture)
        {
            std::cerr << "Could not open a window: " << SDL_GetError() << std::endl;
            return EXIT_FAILURE;
        }
        SDL_SetWindowMinimumSize(window, Client::WIDTH, Client::HEIGHT);
        // Keeps the shape, and translates mouse positions in events
        SDL_RenderSetLogicalSize(renderer, Client::WIDTH, Client::HEIGHT);

        SdlPlatform platform;
        Client client(platform, uint32_t(time(nullptr)));
        Input input;
        bool fullscreen = false, open = true;
        Uint64 last = SDL_GetPerformanceCounter();

        while (open)
        {
            input.pressed = input.right = false;
            input.keys.clear();
            SDL_Event e;
            while (SDL_PollEvent(&e))
            {
                switch (e.type)
                {
                    case SDL_QUIT:
                        open = false;
                        break;
                    case SDL_MOUSEMOTION:
                        input.mouseX = e.motion.x;
                        input.mouseY = e.motion.y;
                        break;
                    case SDL_MOUSEBUTTONDOWN:
                    case SDL_MOUSEBUTTONUP: {
                        const bool down = e.type == SDL_MOUSEBUTTONDOWN;
                        input.mouseX = e.button.x;
                        input.mouseY = e.button.y;
                        if (e.button.button == SDL_BUTTON_LEFT)
                        {
                            input.down = down;
                            input.pressed = input.pressed || down;
                        }
                        else if (e.button.button == SDL_BUTTON_RIGHT && down)
                            input.right = true;
                        break;
                    }
                    case SDL_KEYDOWN:
                        if (e.key.repeat)
                            break;
                        if (e.key.keysym.sym == SDLK_F11)
                        {
                            fullscreen = !fullscreen;
                            SDL_SetWindowFullscreen(window, fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
                        }
                        else if (e.key.keysym.sym > 0 && e.key.keysym.sym < 127)
                            input.keys += char(e.key.keysym.sym);
                        break;
                    default:
                        break;
                }
            }
            const Uint8* held = SDL_GetKeyboardState(nullptr);
            input.up = held[SDL_SCANCODE_W] || held[SDL_SCANCODE_UP];
            input.downKey = held[SDL_SCANCODE_S] || held[SDL_SCANCODE_DOWN];
            input.left = held[SDL_SCANCODE_A] || held[SDL_SCANCODE_LEFT];
            input.rightKey = held[SDL_SCANCODE_D] || held[SDL_SCANCODE_RIGHT];

            Uint64 now = SDL_GetPerformanceCounter();
            client.frame(float(double(now - last) / double(SDL_GetPerformanceFrequency())), input);
            last = now;

            SDL_UpdateTexture(texture, nullptr, client.screen().px.data(), Client::WIDTH * 4);
            SDL_SetRenderDrawColor(renderer, 12, 20, 20, 255);
            SDL_RenderClear(renderer);
            SDL_RenderCopy(renderer, texture, nullptr, nullptr);
            SDL_RenderPresent(renderer);
            // Without vsync nothing else would slow us down
            const double spent = double(SDL_GetPerformanceCounter() - now) / double(SDL_GetPerformanceFrequency());
            SDL_Delay(spent < 0.004 ? 5 : 1);
        }
        SDL_DestroyTexture(texture);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        return EXIT_SUCCESS;
    }
}

int main(int, char**)
{
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0 && SDL_Init(SDL_INIT_VIDEO) != 0)
    {
        std::cerr << "SDL did not start: " << SDL_GetError() << std::endl;
        return EXIT_FAILURE;
    }
    int result = run();
    SDL_Quit();
    return result;
}
