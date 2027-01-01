#pragma once
#include "../core/defs.h"
#include "../core/map.h"
#include "canvas.h"
#include <array>

namespace Camp
{
    /// A picture and the point in it that touches the ground
    struct Sprite
    {
        Bitmap image;
        int32_t footX = 0, footY = 0;
    };

    /// Every picture in the game is drawn by code when it starts. There are no image files.
    class Art
    {
    public:
        static constexpr int32_t PORTRAIT = 44;
        enum HeroFrame
        {
            Walk0,
            Walk1,
            Walk2,
            Walk3,
            Idle,
            Attack,
            HeroFrames
        };

        Art();

        Sprite heroes[size_t(HeroId::Count)][2][HeroFrames]; ///< facing the viewer, facing away
        Sprite loaded[size_t(HeroId::Count)][2][HeroFrames]; ///< the same with everything on their backs
        Sprite fallen[size_t(HeroId::Count)];
        Sprite packs; ///< put down next to the tent
        Bitmap portraits[size_t(HeroId::Count)];
        Bitmap faces[size_t(HeroId::Count)]; ///< the portraits at half size
        std::vector<Sprite> enemies[size_t(EnemyId::Count)]; ///< walking frames, then one attack frame
        std::vector<Sprite> pines, birches, rocks;
        Sprite stump, reeds, flowers[2];
        Sprite tentStages[3]; ///< on the ground, first pole, nearly there
        Sprite latrineSpot, latrineHole, latrine, pot;
        Sprite tent, tentBroken, cooler, coolerOpen, berries, berriesPicked, mushrooms, fireLogs, fence, citronella, cans, fort, foodDrop, ship;
        Bitmap foodIcon, sunIcon, moonIcon, rainIcon, boonIcons[size_t(BoonId::Count)];
    };

    /// The ground of a whole map as one picture
    struct GroundPicture
    {
        static constexpr int32_t TILE_W = 32, TILE_H = 16;
        static constexpr int32_t WIDTH = Map::SIZE * TILE_W, HEIGHT = Map::SIZE * TILE_H;

        explicit GroundPicture(const Map& map);
        Bitmap image;
        std::vector<uint8_t> water; ///< 0 is land, 1 shallow, 2 deep, 3 foam
        std::vector<uint8_t> glint;
    };
}
