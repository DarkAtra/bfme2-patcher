# game-patcher

## Build

```
gradlew clean build
```

This will generate a `game-patcher.dll` file in `build/lib/main/release`. The file needs to be injected into the game process.

The `EasyHook32.lib` comes from [here](https://easyhook.github.io/tutorials/nativemanuallyaddref.html), `user32.lib` and `WS2_32.Lib` come from the Windows Dev
Kit 10.0.22000.0 (`C:\Program Files (x86)\Windows Kits\10\Lib\10.0.22000.0\um\x86`).

## Patches

Uses [EasyHook](https://easyhook.github.io/) to patch the `gethostbyname` function and modifies the result for the following GameSpy and EA addresses:

- `gpcm.gamespy.com` -> `gpcm.server.cnc-online.net`
- `peerchat.gamespy.com` -> `peerchat.server.cnc-online.net`
- `master.gamespy.com` -> `master.server.cnc-online.net`
- `gamestats.gamespy.com` -> `gamestats2.server.cnc-online.net`
- `psweb.gamespy.com` -> `server.cnc-online.net`
- `arenasdk.gamespy.com` -> `server.cnc-online.net`
- `lotrbfme.arenasdk.gamespy.com` -> `server.cnc-online.net`
- `ingamead.gamespy.com` -> `server.cnc-online.net`
- `lotrbme.available.gamespy.com` -> `master.server.cnc-online.net`
- `lotrbme.master.gamespy.com` -> `master.server.cnc-online.net`
- `lotrbme.ms13.gamespy.com` -> `master.server.cnc-online.net`
- `lotrbme2r.available.gamespy.com` -> `master.server.cnc-online.net`
- `lotrbme2r.master.gamespy.com` -> `master.server.cnc-online.net`
- `lotrbme2r.ms9.gamespy.com` -> `master.server.cnc-online.net`
- `lotrbme.gamestats.gamespy.com` -> `gamestats2.server.cnc-online.net`
- `lotrbme2r.gamestats.gamespy.com` -> `gamestats2.server.cnc-online.net`
- `lotrbme2wk.gamestats.gamespy.com` -> `gamestats2.server.cnc-online.net`
- `servserv.generals.ea.com` -> `http.server.cnc-online.net`
- `na.llnet.eadownloads.ea.com` -> `http.server.cnc-online.net`
- `bfme.fesl.ea.com` -> `login.server.cnc-online.net`
- `bfme2.fesl.ea.com` -> `login.server.cnc-online.net`
- `bfme2-ep1-pc.fesl.ea.com` -> `login.server.cnc-online.net`

Also modifies the game to skip certificate validation to allow connections to custom FESL servers.

### Gameplay and performance patches

Every patch can be switched off on its own in `src/main/headers/features.h` (e.g. `#define GAME_PATCHER_RENDER_LOCK 0`).
Patches that change the simulation must be the same for every player in a match.

| Patch                                                         | What it does                                                                                                                                                                                                                                                                                                                       |
|---------------------------------------------------------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `CRASH_DUMP`                                                  | The dump the game writes when it crashes (`DUMP_*.dmp` in the game folder) also holds the memory around the crash, the patches' code and which patches were applied.                                                                                                                                                               |
| `RENDER_RATE`                                                 | Draws 60 frames per second at the stock game speed; camera, particles and animations keep their 30 fps speed. Needs the 2.02 build without the delay fix (`lotrbfme2ep1.exe`).                                                                                                                                                     |
| `FRAME_LIMITER_SLEEP`                                         | The frame limiter sleeps instead of spinning, so the game no longer keeps a CPU core busy.                                                                                                                                                                                                                                         |
| `FRAME_RATE_UNCAP`                                            | Draws as many frames as the computer and the display allow while the game keeps its speed and its exact logic; needs `RENDER_RATE`. Units, animations, effects and particles move on smoothly between two game steps, the camera by the time that passed; with the render thread the pictures are held to the display's refreshes. |
| `SHROUD_FADE`                                                 | The fog of war fades in and out at its intended speed at any frame rate (it lost part of its speed at 60 frames per second and stops above 64).                                                                                                                                                                                    |
| `RENDER_SCOPE_NAMES`                                          | Skips building profiler names that nothing reads on every render call.                                                                                                                                                                                                                                                             |
| `RENDER_LOCK`                                                 | Uses a user mode lock instead of a kernel mutex around every render call.                                                                                                                                                                                                                                                          |
| `SSE_MATH`                                                    | Faster `floor`, `ceil`, `sqrt` and `fabs` with identical results.                                                                                                                                                                                                                                                                  |
| `SSE_CONTROL_RESET`                                           | The SSE settings are reset to the Windows default every logic frame, so a driver that changed them cannot desync a match.                                                                                                                                                                                                          |
| `PATHFINDER_CELL_CENTRE`                                      | The pathfinder's crowd cost computes the cell centre once per call instead of once per unit.                                                                                                                                                                                                                                       |
| `PATHFINDER_CROWD_COST_MEMO`, `PATHFINDER_CROWD_COST_REWRITE` | Caches per-unit answers during a path search, so path finding with big armies is much faster.                                                                                                                                                                                                                                      |
| `COLLISION_PAIR_TABLE`                                        | Gives collision detection a bigger lookup table, so big armies no longer slow it down.                                                                                                                                                                                                                                             |
| `COLLISION_CONTACT_HANDLER`                                   | Skips module calls that always return nothing when two objects touch.                                                                                                                                                                                                                                                              |
| `HEALTH_BAR_CRASH_FIX`, `HEALTH_BAR_CRASH_FIX_FLUSH`          | Fixes the crash when too many health bars are on screen.                                                                                                                                                                                                                                                                           |
| `AI_CONSTRUCTION_SITE_PRODUCTION`                             | The AI no longer produces units or revives heroes in buildings that are still under construction.                                                                                                                                                                                                                                  |
| `AI_ABILITY_CONDITIONS`                                       | The AI no longer casts abilities whose button is disabled, e.g. by a silenced hero.                                                                                                                                                                                                                                                |
| `PRODUCTION_IDS`                                              | Off by default. Recruiting a hero at a second building no longer takes the money and starts nothing.                                                                                                                                                                                                                               |
| `AI_BUILD_QUEUE`                                              | An AI build order that cannot get a builder no longer blocks every order behind it.                                                                                                                                                                                                                                                |
| `MOUNT_TOGGLE_CRASH_FIX`                                      | Fixes a crash when a unit mounts or changes form after its move target is gone.                                                                                                                                                                                                                                                    |
| `AI_TACTIC_TEARDOWN`                                          | Fixes a crash when leaving a match with AI players: the AI's tactics, destroyed one after the other, read the ones already freed.                                                                                                                                                                                                  |
| `EVACUATE_ALL_PASSENGERS`                                     | EVACUATE also sends out passengers with a contain of their own (the Dwarven battle wagon, Sharku on a ship), which it left inside.                                                                                                                                                                                                 |
| `SIEGE_WALL_TELEPORT_FIX`                                     | Siege engines pushed against a wall are no longer lifted onto it.                                                                                                                                                                                                                                                                  |
| `AI_REBUILD_TARGETS`                                          | The AI no longer casts Rebuild, Snowbind or Untamed Allegiance on buildings under construction.                                                                                                                                                                                                                                    |
| `GROUP_ABILITY_CONDITIONS`                                    | In a group cast, units whose own ability button is disabled no longer cast.                                                                                                                                                                                                                                                        |
| `PATHFINDER_CLOSED_GATES`                                     | Units no longer walk through a gate that closed after their path was planned.                                                                                                                                                                                                                                                      |
| `PATHFINDER_CLOSEST_CELL`, `PATHFINDER_CLOSEST_CELL_ALLIES`   | A path search that cannot reach its goal falls back to the closest cell where the unit fits, or where only allies are in the way (`_ALLIES`), so units ordered into a crowd move instead of dropping the order.                                                                                                                    |
| `MOVE_PARTIAL_PATH`                                           | A unit on a move order that reached only the closest reachable cell plans again towards its goal, as long as it keeps getting closer, instead of stopping there.                                                                                                                                                                   |
| `TOOLTIP_UPGRADE_DESCRIPTION`                                 | A researched upgrade's tooltip keeps its description.                                                                                                                                                                                                                                                                              |
| `TOOLTIP_KILL_COUNT`                                          | A unit's hover tooltip shows its kills (needs the mod string `TOOLTIP:Kills`).                                                                                                                                                                                                                                                     |
| `MOUNT_HEALTH_RATIO`                                          | Mounting and dismounting keep the health percentage instead of the hit points.                                                                                                                                                                                                                                                     |
| `HERO_RECRUIT_QUEUE`                                          | A hero being recruited no longer holds up the units and upgrades queued behind it.                                                                                                                                                                                                                                                 |
| `HERO_BATTALION_ABSORPTION`                                   | A hero leaving a building no longer joins a battalion walking out of it.                                                                                                                                                                                                                                                           |
| `CONSTRUCTION_INITIAL_HEALTH`                                 | Structures start construction at 10 % health instead of 1 hit point.                                                                                                                                                                                                                                                               |
| `COOLDOWN_MODIFIERS`                                          | A recharge modifier gained or lost during a cooldown also changes the rest of that cooldown.                                                                                                                                                                                                                                       |
| `GROUP_ABILITY_COOLDOWN`                                      | A group ability stays usable while any selected unit has it ready.                                                                                                                                                                                                                                                                 |
| `LIFE_DRAIN`                                                  | Life drain also heals on delayed hits and on every damage-over-time tick.                                                                                                                                                                                                                                                          |
| `MULTI_BUILDING_SELECT`                                       | With only buildings of one kind selected, the select-same-type key (E) also selects the other buildings of that kind; units queued or cancelled go to each of them, heroes and revives to the first. Not for fortresses, camps, walls, gates and plots.                                                                            |
| `MULTI_BUILDING_COMMAND_BAR`                                  | Such a selection shows the command bar of its first building instead of the empty multi-select bar; needs `MULTI_BUILDING_SELECT`. Not needed once the buildings' buttons are `OK_FOR_MULTI_SELECT` in the INI.                                                                                                                    |
| `QUEUE_PAST_COMMAND_POINTS`                                   | Human players can queue units and hero revives at the command point limit; they are paid for at once and start building when command points free up. AI players keep the stock limit.                                                                                                                                              |
| `LOBBY_DROPDOWNS_STAY_OPEN`                                   | In LAN and online lobbies an open dropdown no longer closes when another player changes their seat.                                                                                                                                                                                                                                |
| `RANDOM_FACTION_POOL`                                         | A lobby seat on Random can name the factions it draws from (the pool picker in the lobby sets it). Skirmish.ini keeps such a seat as Random; the pools are kept in `game-patcher\random-faction-pools.ini` in the player folder.                                                                                                   |
| `RANDOM_FACTION_POOL_PICKER`                                  | The lobby picker for those pools: a "..." button beside each Random seat's faction box opens a dialog with presets (all, good, evil); needs `RANDOM_FACTION_POOL` and the mod's lobby movies.                                                                                                                                      |
| `TOOLTIP_TIMERS`                                              | Tooltips show cooldowns, build times and upgrade times instead of the times their descriptions state (needs the mod strings `TOOLTIP:Cooldown`, `TOOLTIP:CooldownRemaining`, `TOOLTIP:BuildTime`, `TOOLTIP:ResearchTime` and the label lists `TOOLTIP:CooldownLabels`, `TOOLTIP:BuildTimeLabels`, `TOOLTIP:ResearchTimeLabels`).   |
| `NETWORK_CATCH_UP`                                            | In networked matches, a player who does not host catches up with the host instead of trailing it by about 4 logic frames, which cuts that player's command delay. Changes the pace only: every logic phase still runs once per logic frame.                                                                                        |
| `NETWORK_COMMAND_SEND`                                        | In networked matches, a player who does not host sends their commands every client frame instead of once per logic frame, which cuts about 0.1 s of their command delay on average. The host still assigns every command's frame.                                                                                                  |
| `MATERIAL_PARAMETERS`                                         | Special effects built from 3D models (e.g. the Balrog summon, Cloudbreak) no longer rebuild a model's shader parameters every frame when its colour or opacity has not changed.                                                                                                                                                    |
| `HEAT_HAZE_SQUARES`                                           | Heat haze of fire effects (e.g. the Balrog summon) no longer shows as squares with hard edges.                                                                                                                                                                                                                                     |
| `ANIMATION_CHANNELS`                                          | Animated models evaluate the position and rotation channels of their animations in one step each instead of a chain of calls, with the same poses.                                                                                                                                                                                 |
| `AI_TUNNEL_ROUTING`                                           | The skirmish AI sends units through its tunnel network (mine shafts) when that is much shorter than walking, and has them wait for room when the network is full.                                                                                                                                                                  |
| `OS_NAME_FALLBACK`                                            | The game starts on Windows 10 and 11 without the Windows XP compatibility mode.                                                                                                                                                                                                                                                    |
| `RENDER_THREAD`                                               | The game thread records its Direct3D work and a second thread runs it in the same order, so the game thread can go on with the next frame. Calls whose results the game reads wait until the work before them has run.                                                                                                             |
| `RENDER_THREAD_COUNTS`                                        | Off by default, for measuring builds. With `RENDER_THREAD` and the debug mode: the render thread counts its calls, waits and mirrors and times its worker and the waits for it, for the report (`RENDER THREAD`). Without it the counting code is not built, as it would slow every Direct3D call down.                            |
| `FRAME_PACING_TRACE`                                          | Off by default, for measuring builds. Records 20 s of frame starts, Presents and the display's refreshes a little after the match starts into `%TEMP%\bfme2-frame-trace.csv` (read with `tools/analysis/FramePacing.java`). Not built otherwise.                                                                                   |
| `FPS_COUNTER`                                                 | Shows the frames per second in the top left corner, only when the game is started with `-showfps`.                                                                                                                                                                                                                                 |
| `BORDERLESS_WINDOW`                                           | Only when the game is started with `-borderless`: the game runs in a window without a frame that always covers the whole monitor, whatever resolution is set (the picture is stretched to it). Alt-tab is instant.                                                                                                                 |
| `RESOLUTION_LIST`                                             | The options screen offers every resolution the monitor supports from 800 pixels wide, including widescreen ones, instead of only the 4:3 ones.                                                                                                                                                                                     |

### Debug mode

With `-debugmode` on the game's command line (the updater adds it in debug mode) the dll also applies the measuring tools in
`src/main/cpp/instrumentation` after the patches. Without it none of them is applied, so they cost nothing. Except for the auto
skirmish and the headless mode, they only read the game's state:

| Tool             | What it does                                                                                                                                                |
|------------------|-------------------------------------------------------------------------------------------------------------------------------------------------------------|
| Scope timers     | Time the pathfinder, the collision broad phase, the message dispatch and the logic update phases.                                                           |
| Call timers      | Time the calls a frame is made of (engine, logic, client, render scopes, file reads, Direct3D resource creation, AI state machines).                        |
| D3D call stats   | Only with `-d3dstats` in a build without the render thread: counts every Direct3D 9 and D3DX call per frame (`-d3dsim` adds the render thread simulation).  |
| Network stats    | In networked matches, write the local command delays and how each logic frame started to `.patcher\network-<date>-<time>.csv` in the game folder.           |
| Full memory dump | Only with `GAME_PATCHER_FULL_DUMP=1` in the game's environment: writes a dump with all memory to the temp folder at the first bad write in the game's code. |
| Auto skirmish    | Only with `-autoskirmish` and the stock `-file <map>`: plays the skirmish set up last (`Skirmish.ini`) on that map without the menus.                       |
| Headless         | Only with `-headless`: the game draws nothing and its window starts minimised without taking the focus, so a validation run can play in the background.     |
| Logic CRC log    | Only with `-logcrc`: writes the logic's checksum every 25 logic frames to the temp folder, to check that two builds compute the same match.                 |
| Demand load log  | Only with `-loadlog`: writes every asset the game loads on demand (time, thread, duration, name) to the temp folder.                                        |
| Move order log   | Only with `-movelog`: follows the units of move orders through the pathfinder (destination, path search, result) and writes each step to the temp folder.   |
| Test banner      | Shows the text a measuring run hands it (the harness: its label and phase) in the top left corner; nothing without a run, not applied with `-headless`.     |

The timers record into a file mapping named `Local\GamePatcherStats`, which the measuring tools read while the game runs.

## Credits

- [pySAGE](https://github.com/ClementJ18/pySAGE) by Clement Julia (MIT): many patches are ports of its engine patches, and its
  documents informed others (the 60 fps patch, the uncapped frame rate). Each derived patch names its source in its header.
- [BFME2 Accelerator](https://github.com/OhadBaehr/bfme2-accelerator) by Ohad Baehr (MIT), studied in Clement Julia's
  [fork](https://github.com/ClementJ18/bfme2-accelerator): the render thread is a port of its design, including its table of
  Direct3D methods, and the uncapped frame rate takes its approach.
- [EasyHook](https://easyhook.github.io) by Christoph Husse and Justin Stenning (MIT): the `gethostbyname` hook.

The licences are in [THIRD-PARTY-NOTICES.txt](../THIRD-PARTY-NOTICES.txt).

## References

- https://darkatra.dev/2026/11/06/faster-pathfinding-and-a-different-delay-fix-for-bfme2.html
- https://darkatra.dev/2023/10/28/fixing-online-gameplay-for-bfme2.html
- https://github.com/Aim4kill/Bug_OldProtoSSL
