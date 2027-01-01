#pragma once
#include "../core/game.h"
#include "art.h"
#include "sound.h"
#include <memory>
#include <random>
#include <string>

namespace Camp
{
    /// What the client needs from the machine it runs on
    class Platform
    {
    public:
        virtual ~Platform() = default;
        virtual void play(Sfx sfx, float volume, float pitch) = 0;
        virtual void setLoop(Sfx loop, float volume) = 0;
        virtual void save(const std::string& data) = 0;
        virtual std::string load() = 0;
    };

    /// One frame's worth of input, in canvas pixels
    struct Input
    {
        int32_t mouseX = 0, mouseY = 0;
        bool down = false;                                                ///< left button or finger is held
        bool pressed = false;                                             ///< went down since the last frame
        bool right = false;                                               ///< right button went down since the last frame
        std::string keys;                                                 ///< keys pressed since the last frame. Lower case, 27 is escape, 13 is enter
        bool up = false, left = false, downKey = false, rightKey = false; ///< held
    };

    class Client
    {
    public:
        static constexpr int32_t WIDTH = 640, HEIGHT = 360;

        Client(Platform& platform, uint32_t seed);
        void frame(float dt, const Input& input);
        const Bitmap& screen() const { return mScreen; }

        /// Lets tools look at the game or set up a scene
        Game* game() { return mGame.get(); }
        void startRun(const std::vector<HeroId>& party, uint32_t seed);

    private:
        enum class Screen
        {
            Title,
            Party,
            Help,
            Play
        };

        struct Particle
        {
            Vec pos, vel;
            float z, vz, gravity, life, total;
            Colour colour;
            float size;
        };

        struct Floater
        {
            Vec pos;
            float age;
            std::string text;
            Colour colour;
        };

        struct Save
        {
            int32_t badges = 0, runs = 0, wins = 0, best = 0;
            bool muted = false, seenHelp = false;
        };

        // screens
        void title();
        void party();
        void help();
        void play(float dt);

        // the world
        void control();
        void handleEvents();
        void drawWorld();
        void drawGroundLayer();
        void drawThings();
        void drawAmbience();
        void light();
        void drawRain();
        void addLight(float sx, float sy, float radius, float r, float g, float b);
        void burst(Vec pos, float z, int32_t count, Colour a, Colour b, float speed, float life, float size, float gravity = 14);
        void updateParticles(float dt);
        void updateLoops();

        // on top of it
        void hud();
        void heroCard(int32_t index, int32_t y);
        void jobPanel();
        void campPanel();
        void giveJob(int32_t hero, JobId job);
        void minimap();
        void offerScreen();
        void dawnScreen();
        void endScreen();
        void pauseScreen();
        void tips();
        void banner(const std::string& text, const std::string& below, Colour colour);
        void finishRun();

        // widgets
        bool hover(int32_t x, int32_t y, int32_t w, int32_t h) const;
        bool button(int32_t x, int32_t y, int32_t w, int32_t h, const std::string& text, char key = 0, bool enabled = true, bool strong = false);
        void panel(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t alpha = 235);
        bool key(char k) const { return mInput.keys.find(k) != std::string::npos; }
        void dim(uint32_t alpha);
        void click() { mPlatform.play(Sfx::Click, 0.6f, 1); }

        std::pair<int32_t, int32_t> toScreen(Vec v) const;
        Vec toWorld(int32_t x, int32_t y) const;
        const Enemy* enemyUnderMouse() const;
        Misc::Point campTile() const; ///< the best place for the tent near the mouse, fingers are not that exact
        std::vector<int32_t> selected() const; ///< whoever listens to orders. Everyone means everyone without a job.
        Vec inView(Vec pos) const;             ///< pos, or the middle of the screen if that is out of sight
        void store();

        Platform& mPlatform;
        Bitmap mScreen;
        Art mArt;
        Input mInput;
        Screen mAt = Screen::Title;
        Save mSave;
        std::mt19937 mRng; ///< for looks only, the game has its own
        float mClock = 0;
        bool mTaken = false; ///< the click landed on something

        std::vector<HeroId> mParty;
        std::unique_ptr<Game> mGame;
        std::unique_ptr<GroundPicture> mGround;
        const Map* mGroundOf = nullptr;
        Bitmap mTitlePicture;
        float mStepTime = 0;
        float mCamX = 0, mCamY = 0;
        bool mCamReady = false;
        float mShake = 0;
        int32_t mSelected = -1; ///< -1 is everyone
        int32_t mPlacing = -1;  ///< the BuildId that is being placed
        bool mCamping = false;  ///< choosing where the tent goes
        int32_t mAiming = -1;   ///< the hero whose ability needs a target
        bool mPaused = false;
        bool mFirstHelp = false; ///< help is shown before the very first trip
        bool mWalking = false;   ///< button went down on the ground and is still held
        float mWalkRepeat = 0;
        bool mCounted = false;
        std::vector<HeroId> mUnlocked;
        int32_t mEarned = 0;

        std::vector<Particle> mParticles;
        std::vector<Floater> mFloaters;
        std::string mBanner, mBannerBelow;
        Colour mBannerColour = 0;
        float mBannerTime = 0;
        Vec mMarker;
        float mMarkerTime = 0;
        float mTentFlash = 0;
        int32_t mTip = 0;
        std::vector<float> mLight; ///< r, g, b for every 4x4 block
    };
}
