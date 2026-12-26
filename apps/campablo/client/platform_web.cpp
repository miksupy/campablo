#include "client.h"
#include <emscripten.h>

/// The browser version. web/shell.html owns the canvas, input and sound, and calls the functions below.
namespace
{
    using namespace Camp;

    // clang-format off
    EM_JS(void, jsPlay, (int sfx, float volume, float pitch), { game.play(sfx, volume, pitch); });
    EM_JS(void, jsLoop, (int sfx, float volume), { game.loop(sfx, volume); });
    EM_JS(void, jsSave, (const char* data), { game.save(UTF8ToString(data)); });
    // clang-format on

    std::string saved;

    class WebPlatform : public Platform
    {
    public:
        void play(Sfx sfx, float volume, float pitch) override { jsPlay(int(sfx), volume, pitch); }
        void setLoop(Sfx loop, float volume) override { jsLoop(int(loop), volume); }
        void save(const std::string& data) override { jsSave(data.c_str()); }
        std::string load() override { return saved; }
    };

    WebPlatform platform;
    std::unique_ptr<Client> client;
    Input input;
    std::vector<float> sound;
}

extern "C" {
EMSCRIPTEN_KEEPALIVE void campStart(uint32_t seed, const char* save)
{
    saved = save;
    client = std::make_unique<Client>(platform, seed);
}
EMSCRIPTEN_KEEPALIVE void campMouse(int x, int y, int down, int pressed, int right)
{
    input.mouseX = x;
    input.mouseY = y;
    input.down = down;
    input.pressed = input.pressed || pressed;
    input.right = input.right || right;
}
EMSCRIPTEN_KEEPALIVE void campKey(int key) { input.keys += char(key); }
EMSCRIPTEN_KEEPALIVE void campHeld(int up, int left, int down, int right)
{
    input.up = up;
    input.left = left;
    input.downKey = down;
    input.rightKey = right;
}
/// @return the pixels, 640x360 RGBA
EMSCRIPTEN_KEEPALIVE const uint32_t* campFrame(float dt)
{
    client->frame(dt, input);
    input.pressed = input.right = false;
    input.keys.clear();
    return client->screen().px.data();
}
EMSCRIPTEN_KEEPALIVE int campSoundCount() { return int(Sfx::Count); }
EMSCRIPTEN_KEEPALIVE int campFirstLoop() { return FIRST_LOOP; }
EMSCRIPTEN_KEEPALIVE int campSampleRate() { return SAMPLE_RATE; }
EMSCRIPTEN_KEEPALIVE int campSoundLength(int sfx)
{
    sound = synthesise(Sfx(sfx));
    return int(sound.size());
}
EMSCRIPTEN_KEEPALIVE const float* campSoundData() { return sound.data(); }
}
