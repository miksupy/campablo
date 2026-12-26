#pragma once
#include <misc/simplevec2.h>

namespace FAWorld
{
    class GameLevelImpl;
    class Actor;

    Misc::Points neighbors(GameLevelImpl* level, const Actor* actor, const Misc::Point& location);
    Misc::Points pathFind(GameLevelImpl* level,
                          const Actor* actor,
                          const Misc::Point& start,
                          const Misc::Point& goal,
                          bool& bArrivable,
                          bool findAdjacent,
                          int32_t maxIterations = 1000);
}
