#pragma once
#include "game.h"

namespace Camp
{
    /// A simple player: gathers by day, goes home at dusk, uses abilities as soon as they help.
    /// The tests use it to check that runs can be won and lost.
    void botPlay(Game& game, bool jobs = true);
}
