# Cursed Lake: design

A group of friends sets off on an ordinary camping trip. The lake turns out to be cursed pirate waters.

## Intent

A short, funny roguelite built on this repository. By day you explore and gather food, at night you defend the
tent. One run is five days and takes about 25 minutes.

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

Day: arrive with backpacks on and choose where to camp, explore a new lakeshore, pick berries, fish, open lost coolers (each holds a camp trick), then get back before dark.
Night: the camp is attacked until dawn, or until the boss is dead. Dawn: pick a trick, spend food, choose the next campsite.
The run ends when everyone is down or the tent is destroyed. Badges carry over between runs and unlock friends.

## Camping problems as rules

- **Campfires heal and dry you.** Rain puts them out. Someone has to stand by a dead fire to relight it, and only a
  Fire Starter (or Long Matches) can do it in the rain.
- **Night** gives every enemy more health, damage and speed.
- **Food replaces gold.** It buys defences and repairs, feeds the party at dusk, and is what raccoons and gulls steal.
- **Wet gear slows you down.** Rain and shallow water soak you, tents and fires keep you dry.
- **Ghosts are only solid in firelight.** In the dark they take half damage.

## Where to camp

Every day starts on the trail, away from the lake. Backpacks make everyone 15% slower, and there are no camp jobs,
campfire or defences until the player has put the camp somewhere. It needs three by three tiles of open, dry ground,
within six tiles of a friend, and can't be moved that day. If night falls first, the camp goes where the group stands.

| Place | Digging the latrine | At night |
|-------|---------------------|----------|
| By the lake | 40% faster | two more mosquitoes in each swarm |
| Open ground | normal | nothing special |
| In the woods | 25% slower | one more raccoon in each gang, two fewer mosquitoes in each swarm |

The kraken comes up in the deep water closest to the camp, so far from the lake only its tentacles reach you.

## Camp jobs

Every campsite starts with the tent in its bag. A friend with a job stays at the camp and works, everyone else follows
the player's orders. More hands make a job go faster, and progress stays when someone leaves. At dusk everyone drops
their tools, but can be sent back.

| Job | One average friend | What it does |
|-----|--------------------|--------------|
| Tent | 22 s | Until it stands it gives no shelter, takes double damage, and the night's rest heals less |
| Dinner | 16 s, needs a burning fire | Heals everyone at dusk, 15% more damage all night |
| Latrine | 60 s, longer in rock, shorter in marsh or rain | Without one, a friend walks off into the bushes now and then at night |
| Fence | 2.5 s for each section | A ring of logs that costs no food. Broken sections can be replaced |

Each friend is better or worse at some of it: the Cook cooks twice as fast, and The One Who Forgot The Tent Poles is
slow with the tent but digs twice as fast. A day is 200 seconds.

## Structure

- `apps/campablo/core`: all rules, no drawing and no platform code. Fixed time step and a seeded generator.
- `apps/campablo/client`: draws the game into a 640x360 pixel buffer, menus, input, synthesised sounds.
- `apps/campablo/client/platform_*.cpp`: the only platform code, one for SDL2 and one for the web page.

## Not included

Multiplayer, saving in the middle of a run, and music.
