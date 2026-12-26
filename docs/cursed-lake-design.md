# Cursed Lake: design

A group of friends sets off on an ordinary camping trip. The lake turns out to be cursed pirate waters.

## Intent

A short, funny roguelite built on this repository. By day you explore and gather food, at night you defend the
tent. One run is five days and takes about 15 minutes.

## Approaches considered

1. **Standalone game on the engine's building blocks (built).** New rules, maps and art in `apps/campablo`, using this
   repository's random generator, path finding, map connection code, SDL2 and gtest. Runs without any other files.
2. **Mod of Diablo.** freeablo ships no art or monsters and does not start without `DIABDAT.MPQ` and `Diablo.exe`, so
   every player would need Diablo, and the result could not be shared.
3. **Rewrite in another engine.** Drops the base that was asked for.

## The run

| Day | Night | Threat |
|-----|-------|--------|
| 1 | Whine in the dark | mosquito swarms, first raccoons |
| 2 | Something in the bins | raccoon crew, gulls, a bear |
| 3 | The Bear Captain | boss |
| 4 | Lanterns on the water | ghost pirates, cannon fire from their ship |
| 5 | The Kraken | boss, tentacles and ghosts |

Day: explore a new lakeshore, pick berries, fish, open lost coolers (each holds a camp trick), then get back before dark.
Night: the camp is attacked until dawn, or until the boss is dead. Dawn: pick a trick, spend food, choose the next campsite.
The run ends when everyone is down or the tent is destroyed. Badges carry over between runs and unlock friends.

## Camping problems as rules

- **Campfires heal and dry you.** Rain puts them out. Someone has to stand by a dead fire to relight it, and only a
  Fire Starter (or Long Matches) can do it in the rain.
- **Night** gives every enemy more health, damage and speed.
- **Food replaces gold.** It buys defences and repairs, feeds the party at dusk, and is what raccoons and gulls steal.
- **Wet gear slows you down.** Rain and shallow water soak you, tents and fires keep you dry.
- **Ghosts are only solid in firelight.** In the dark they take half damage.

## Structure

- `apps/campablo/core`: all rules, no drawing and no platform code. Fixed time step and a seeded generator.
- `apps/campablo/client`: draws the game into a 640x360 pixel buffer, menus, input, synthesised sounds.
- `apps/campablo/client/platform_*.cpp`: the only platform code, one for SDL2 and one for the web page.

## Not included

Multiplayer, saving in the middle of a run, and music.
