#pragma once

// Compile time switches for the patches game-patcher applies to the game process. Each one can be turned off on its own
// by setting it to 0 here (e.g. #define GAME_PATCHER_RENDER_LOCK 0). A disabled patch is not applied at all, so the game keeps
// its stock code for it.

#ifndef GAME_PATCHER_CRASH_DUMP
#define GAME_PATCHER_CRASH_DUMP 1
#endif

#ifndef GAME_PATCHER_RENDER_RATE
#define GAME_PATCHER_RENDER_RATE 1
#endif

#ifndef GAME_PATCHER_FRAME_LIMITER_SLEEP
#define GAME_PATCHER_FRAME_LIMITER_SLEEP 1
#endif

#ifndef GAME_PATCHER_FRAME_RATE_UNCAP
#define GAME_PATCHER_FRAME_RATE_UNCAP 1
#endif

#ifndef GAME_PATCHER_SHROUD_FADE
#define GAME_PATCHER_SHROUD_FADE 1
#endif

#ifndef GAME_PATCHER_RENDER_SCOPE_NAMES
#define GAME_PATCHER_RENDER_SCOPE_NAMES 1
#endif

#ifndef GAME_PATCHER_RENDER_LOCK
#define GAME_PATCHER_RENDER_LOCK 1
#endif

#ifndef GAME_PATCHER_SSE_MATH
#define GAME_PATCHER_SSE_MATH 1
#endif

#ifndef GAME_PATCHER_SSE_CONTROL_RESET
#define GAME_PATCHER_SSE_CONTROL_RESET 1
#endif

#ifndef GAME_PATCHER_PATHFINDER_CELL_CENTRE
#define GAME_PATCHER_PATHFINDER_CELL_CENTRE 1
#endif

#ifndef GAME_PATCHER_PATHFINDER_CROWD_COST_MEMO
#define GAME_PATCHER_PATHFINDER_CROWD_COST_MEMO 1
#endif

#ifndef GAME_PATCHER_PATHFINDER_CROWD_COST_REWRITE
#define GAME_PATCHER_PATHFINDER_CROWD_COST_REWRITE 1
#endif

#ifndef GAME_PATCHER_COLLISION_PAIR_TABLE
#define GAME_PATCHER_COLLISION_PAIR_TABLE 1
#endif

#ifndef GAME_PATCHER_COLLISION_CONTACT_HANDLER
#define GAME_PATCHER_COLLISION_CONTACT_HANDLER 1
#endif

#ifndef GAME_PATCHER_HEALTH_BAR_CRASH_FIX
#define GAME_PATCHER_HEALTH_BAR_CRASH_FIX 1
#endif

#ifndef GAME_PATCHER_HEALTH_BAR_CRASH_FIX_FLUSH
#define GAME_PATCHER_HEALTH_BAR_CRASH_FIX_FLUSH 1
#endif

#ifndef GAME_PATCHER_AI_CONSTRUCTION_SITE_PRODUCTION
#define GAME_PATCHER_AI_CONSTRUCTION_SITE_PRODUCTION 1
#endif

#ifndef GAME_PATCHER_AI_ABILITY_CONDITIONS
#define GAME_PATCHER_AI_ABILITY_CONDITIONS 1
#endif

#ifndef GAME_PATCHER_PRODUCTION_IDS
#define GAME_PATCHER_PRODUCTION_IDS 0
#endif

#ifndef GAME_PATCHER_AI_BUILD_QUEUE
#define GAME_PATCHER_AI_BUILD_QUEUE 1
#endif

#ifndef GAME_PATCHER_MOUNT_TOGGLE_CRASH_FIX
#define GAME_PATCHER_MOUNT_TOGGLE_CRASH_FIX 1
#endif

#ifndef GAME_PATCHER_AI_TACTIC_TEARDOWN
#define GAME_PATCHER_AI_TACTIC_TEARDOWN 1
#endif

#ifndef GAME_PATCHER_EVACUATE_ALL_PASSENGERS
#define GAME_PATCHER_EVACUATE_ALL_PASSENGERS 1
#endif

#ifndef GAME_PATCHER_SIEGE_WALL_TELEPORT_FIX
#define GAME_PATCHER_SIEGE_WALL_TELEPORT_FIX 1
#endif

#ifndef GAME_PATCHER_AI_REBUILD_TARGETS
#define GAME_PATCHER_AI_REBUILD_TARGETS 1
#endif

#ifndef GAME_PATCHER_GROUP_ABILITY_CONDITIONS
#define GAME_PATCHER_GROUP_ABILITY_CONDITIONS 1
#endif

#ifndef GAME_PATCHER_PATHFINDER_CLOSED_GATES
#define GAME_PATCHER_PATHFINDER_CLOSED_GATES 1
#endif

#ifndef GAME_PATCHER_PATHFINDER_CLOSEST_CELL
#define GAME_PATCHER_PATHFINDER_CLOSEST_CELL 1
#endif

#ifndef GAME_PATCHER_PATHFINDER_CLOSEST_CELL_ALLIES
#define GAME_PATCHER_PATHFINDER_CLOSEST_CELL_ALLIES 1
#endif

#ifndef GAME_PATCHER_MOVE_PARTIAL_PATH
#define GAME_PATCHER_MOVE_PARTIAL_PATH 1
#endif

#ifndef GAME_PATCHER_TOOLTIP_UPGRADE_DESCRIPTION
#define GAME_PATCHER_TOOLTIP_UPGRADE_DESCRIPTION 1
#endif

#ifndef GAME_PATCHER_TOOLTIP_KILL_COUNT
#define GAME_PATCHER_TOOLTIP_KILL_COUNT 1
#endif

#ifndef GAME_PATCHER_MOUNT_HEALTH_RATIO
#define GAME_PATCHER_MOUNT_HEALTH_RATIO 1
#endif

#ifndef GAME_PATCHER_HERO_RECRUIT_QUEUE
#define GAME_PATCHER_HERO_RECRUIT_QUEUE 1
#endif

#ifndef GAME_PATCHER_HERO_BATTALION_ABSORPTION
#define GAME_PATCHER_HERO_BATTALION_ABSORPTION 1
#endif

#ifndef GAME_PATCHER_CONSTRUCTION_INITIAL_HEALTH
#define GAME_PATCHER_CONSTRUCTION_INITIAL_HEALTH 1
#endif

#ifndef GAME_PATCHER_COOLDOWN_MODIFIERS
#define GAME_PATCHER_COOLDOWN_MODIFIERS 1
#endif

#ifndef GAME_PATCHER_GROUP_ABILITY_COOLDOWN
#define GAME_PATCHER_GROUP_ABILITY_COOLDOWN 1
#endif

#ifndef GAME_PATCHER_LIFE_DRAIN
#define GAME_PATCHER_LIFE_DRAIN 1
#endif

#ifndef GAME_PATCHER_MULTI_BUILDING_SELECT
#define GAME_PATCHER_MULTI_BUILDING_SELECT 1
#endif

#ifndef GAME_PATCHER_MULTI_BUILDING_COMMAND_BAR
#define GAME_PATCHER_MULTI_BUILDING_COMMAND_BAR 1
#endif

#ifndef GAME_PATCHER_QUEUE_PAST_COMMAND_POINTS
#define GAME_PATCHER_QUEUE_PAST_COMMAND_POINTS 1
#endif

#ifndef GAME_PATCHER_LOBBY_DROPDOWNS_STAY_OPEN
#define GAME_PATCHER_LOBBY_DROPDOWNS_STAY_OPEN 1
#endif

#ifndef GAME_PATCHER_RANDOM_FACTION_POOL
#define GAME_PATCHER_RANDOM_FACTION_POOL 1
#endif

#ifndef GAME_PATCHER_RANDOM_FACTION_POOL_PICKER
#define GAME_PATCHER_RANDOM_FACTION_POOL_PICKER 1
#endif

#ifndef GAME_PATCHER_TOOLTIP_TIMERS
#define GAME_PATCHER_TOOLTIP_TIMERS 1
#endif

#ifndef GAME_PATCHER_NETWORK_CATCH_UP
#define GAME_PATCHER_NETWORK_CATCH_UP 1
#endif

#ifndef GAME_PATCHER_NETWORK_COMMAND_SEND
#define GAME_PATCHER_NETWORK_COMMAND_SEND 1
#endif

#ifndef GAME_PATCHER_MATERIAL_PARAMETERS
#define GAME_PATCHER_MATERIAL_PARAMETERS 1
#endif

#ifndef GAME_PATCHER_HEAT_HAZE_SQUARES
#define GAME_PATCHER_HEAT_HAZE_SQUARES 1
#endif

#ifndef GAME_PATCHER_STEADY_SHADOWS
#define GAME_PATCHER_STEADY_SHADOWS 1
#endif

#ifndef GAME_PATCHER_ANIMATION_CHANNELS
#define GAME_PATCHER_ANIMATION_CHANNELS 1
#endif

#ifndef GAME_PATCHER_AI_TUNNEL_ROUTING
#define GAME_PATCHER_AI_TUNNEL_ROUTING 1
#endif

#ifndef GAME_PATCHER_OS_NAME_FALLBACK
#define GAME_PATCHER_OS_NAME_FALLBACK 1
#endif

#ifndef GAME_PATCHER_RENDER_THREAD
#define GAME_PATCHER_RENDER_THREAD 1
#endif

#ifndef GAME_PATCHER_RENDER_THREAD_COUNTS
#define GAME_PATCHER_RENDER_THREAD_COUNTS 0
#endif

#ifndef GAME_PATCHER_FRAME_PACING_TRACE
#define GAME_PATCHER_FRAME_PACING_TRACE 0
#endif

#ifndef GAME_PATCHER_FPS_COUNTER
#define GAME_PATCHER_FPS_COUNTER 1
#endif

#ifndef GAME_PATCHER_BORDERLESS_WINDOW
#define GAME_PATCHER_BORDERLESS_WINDOW 1
#endif

#ifndef GAME_PATCHER_RESOLUTION_LIST
#define GAME_PATCHER_RESOLUTION_LIST 1
#endif

#ifndef GAME_PATCHER_ANTI_ALIASING
#define GAME_PATCHER_ANTI_ALIASING 1
#endif

#ifndef GAME_PATCHER_SPELLBOOK_BUILDING_PLACEMENT
#define GAME_PATCHER_SPELLBOOK_BUILDING_PLACEMENT 1
#endif

#ifndef GAME_PATCHER_PLACEMENT_ZONES
#define GAME_PATCHER_PLACEMENT_ZONES 1
#endif

#ifndef GAME_PATCHER_FACTION_SPELL_STORE
#define GAME_PATCHER_FACTION_SPELL_STORE 1
#endif

#ifndef GAME_PATCHER_TERRAIN_TEXTURES
#define GAME_PATCHER_TERRAIN_TEXTURES 1
#endif

#ifndef GAME_PATCHER_TERRAIN_TEXTURES_CHECK
#define GAME_PATCHER_TERRAIN_TEXTURES_CHECK 0
#endif

namespace features {

    // Crash dumps: the dump the game writes when it crashes (DUMP_*.dmp in the game folder) also holds the memory around the
    // crashed thread's registers and what its stack points to, the patches' code, and which patches were applied (crash_dump.cpp).
    constexpr bool CRASH_DUMP = GAME_PATCHER_CRASH_DUMP != 0;

    // 60 fps: draws 60 frames per second at the stock game pace and keeps what the client counts in frames (particles, camera
    // scrolling and rotation, the camera reset click) at its speed at 30 fps (render_rate.cpp).
    constexpr bool RENDER_RATE = GAME_PATCHER_RENDER_RATE != 0;

    // Frame limiter sleep: the limiter sleeps through the rest of a frame instead of spinning on Sleep(0), so the main thread
    // no longer pins a core (frame_limiter_sleep.cpp).
    constexpr bool FRAME_LIMITER_SLEEP = GAME_PATCHER_FRAME_LIMITER_SLEEP != 0;

    // Uncapped frame rate: draws as many frames as the machine and the display allow, the logic keeping its pace and its exact
    // steps; needs RENDER_RATE. The frames between sub-frames show the game moved on by the time that passed
    // (frame_rate_uncap.cpp).
    constexpr bool FRAME_RATE_UNCAP = GAME_PATCHER_FRAME_RATE_UNCAP != 0;

    // Shroud fade: the fog of war fades keep the fraction of a step a frame rounds away, so they move at their rate at any frame
    // rate (shroud_fade.cpp).
    constexpr bool SHROUD_FADE = GAME_PATCHER_SHROUD_FADE != 0;

    // Render scope names: skips building the profiler event names of the render scopes, which nothing reads
    // (render_scope_names.cpp).
    constexpr bool RENDER_SCOPE_NAMES = GAME_PATCHER_RENDER_SCOPE_NAMES != 0;

    // Render lock: a user mode lock instead of the kernel mutex around every render call (render_lock.cpp).
    constexpr bool RENDER_LOCK = GAME_PATCHER_RENDER_LOCK != 0;

    // SSE math functions: floor, ceil, sqrt and fabs without the x87 control word switches of msvcr71 (sse_math.cpp).
    constexpr bool SSE_MATH = GAME_PATCHER_SSE_MATH != 0;

    // SSE control reset: where the game resets the x87 control word (every logic frame among others), the SSE control
    // register is reset to the Windows default too, so a driver that changed it cannot make this machine compute differently
    // (sse_control_reset.cpp).
    constexpr bool SSE_CONTROL_RESET = GAME_PATCHER_SSE_CONTROL_RESET != 0;

    // Pathfinder cell centre: the crowd cost computes the cell centre once per call instead of once per unit
    // (pathfinder_cell_centre.cpp).
    constexpr bool PATHFINDER_CELL_CENTRE = GAME_PATCHER_PATHFINDER_CELL_CENTRE != 0;

    // Pathfinder crowd cost: remembers the answers about each unit for the duration of one pathfinder search
    // (pathfinder_crowd_cost.cpp).
    constexpr bool PATHFINDER_CROWD_COST_MEMO = GAME_PATCHER_PATHFINDER_CROWD_COST_MEMO != 0;

    // Pathfinder crowd cost, with PATHFINDER_CROWD_COST_MEMO: computes the crowd cost from one cached record per unit and
    // search instead of asking the game about every unit in every cell window (pathfinder_crowd_cost.cpp).
    constexpr bool PATHFINDER_CROWD_COST_REWRITE = GAME_PATCHER_PATHFINDER_CROWD_COST_REWRITE != 0;

    // Collision pair table: the collision broad phase gets a pair table of 262139 buckets instead of 11131, so its lookups no
    // longer walk long chains with a big army on the map (collision_pair_table.cpp). The game behaves exactly as before.
    constexpr bool COLLISION_PAIR_TABLE = GAME_PATCHER_COLLISION_PAIR_TABLE != 0;

    // Collision contact handler: skips the modules whose collide interface getter always returns null instead of calling
    // them (collision_contact_handler.cpp). The game behaves exactly as before.
    constexpr bool COLLISION_CONTACT_HANDLER = GAME_PATCHER_COLLISION_CONTACT_HANDLER != 0;

    // Health bar crash fix: stops the 2D overlay batch (health bars and the like) from taking more indices than its 16 bit
    // counters hold, which crashes the stock game with a big army on screen (health_bar_crash_fix.cpp).
    constexpr bool HEALTH_BAR_CRASH_FIX = GAME_PATCHER_HEALTH_BAR_CRASH_FIX != 0;

    // Health bar crash fix, with HEALTH_BAR_CRASH_FIX: draws the full batch and starts a new one, so every health bar stays
    // visible. Without it the rectangles beyond the limit are not drawn (health_bar_crash_fix.cpp).
    constexpr bool HEALTH_BAR_CRASH_FIX_FLUSH = GAME_PATCHER_HEALTH_BAR_CRASH_FIX_FLUSH != 0;

    // AI production from construction sites: the skirmish AI no longer produces units or revives heroes in buildings that are
    // still under construction, which the player cannot do either (ai_construction_site_production.cpp).
    constexpr bool AI_CONSTRUCTION_SITE_PRODUCTION = GAME_PATCHER_AI_CONSTRUCTION_SITE_PRODUCTION != 0;

    // AI ability conditions: the AI no longer casts abilities whose button the state of the unit disables, which the player
    // cannot press either, e.g. a silenced hero's abilities (ai_ability_conditions.cpp).
    constexpr bool AI_ABILITY_CONDITIONS = GAME_PATCHER_AI_ABILITY_CONDITIONS != 0;

    // Game-wide production ids: production ids are counted for the whole game instead of per building, so recruiting a hero
    // at a second building while another hero is coming no longer takes the money and starts nothing (production_ids.cpp).
    // Off: in 2.02 heroes come only from fortress-type buildings, so it matters only when a player also owns a hero building
    // a map places.
    constexpr bool PRODUCTION_IDS = GAME_PATCHER_PRODUCTION_IDS != 0;

    // AI build queue: a skirmish AI build order that cannot get a builder is skipped instead of stopping every order behind it,
    // so the AI no longer banks money with idle production buildings (ai_build_queue.cpp).
    constexpr bool AI_BUILD_QUEUE = GAME_PATCHER_AI_BUILD_QUEUE != 0;

    // Mount toggle crash fix: mounting, dismounting or changing form no longer crashes when the unit's last order was to move to
    // an object that is gone, e.g. the One Ring after it was picked up (mount_toggle_crash_fix.cpp).
    constexpr bool MOUNT_TOGGLE_CRASH_FIX = GAME_PATCHER_MOUNT_TOGGLE_CRASH_FIX != 0;

    // AI tactic teardown crash fix: leaving a match with AI players no longer crashes when the AI's tactics, destroyed one after
    // the other, read the ones already freed (ai_tactic_teardown.cpp).
    constexpr bool AI_TACTIC_TEARDOWN = GAME_PATCHER_AI_TACTIC_TEARDOWN != 0;

    // Evacuate all passengers: the EVACUATE button of a tunnel, garrison or transport also sends out passengers with a contain of
    // their own, e.g. a Dwarven battle wagon, which it left inside (evacuate_all_passengers.cpp).
    constexpr bool EVACUATE_ALL_PASSENGERS = GAME_PATCHER_EVACUATE_ALL_PASSENGERS != 0;

    // Siege wall teleport fix: a siege engine pushed against a wall is no longer lifted onto it; climbing a ramp onto the wall
    // still works (siege_wall_teleport_fix.cpp).
    constexpr bool SIEGE_WALL_TELEPORT_FIX = GAME_PATCHER_SIEGE_WALL_TELEPORT_FIX != 0;

    // AI rebuild targets: the skirmish AI no longer casts Rebuild (and Snowbind and Untamed Allegiance, which use the same
    // targeting) on buildings that are still under construction (ai_rebuild_targets.cpp).
    constexpr bool AI_REBUILD_TARGETS = GAME_PATCHER_AI_REBUILD_TARGETS != 0;

    // Group ability conditions: when a group casts an ability (OK_FOR_MULTI_EXECUTE), units whose own button is disabled by
    // their state are skipped instead of casting too (group_ability_conditions.cpp).
    constexpr bool GROUP_ABILITY_CONDITIONS = GAME_PATCHER_GROUP_ABILITY_CONDITIONS != 0;

    // Paths through closed gates: when a gate closes, units whose path runs through it plan a new one instead of walking
    // through the closed gate (pathfinder_closed_gates.cpp).
    constexpr bool PATHFINDER_CLOSED_GATES = GAME_PATCHER_PATHFINDER_CLOSED_GATES != 0;

    // Pathfinder closest cell: a path search that cannot reach its goal falls back to the closest cell it reached where the unit
    // fits, so units ordered into a crowd move as far as they can instead of dropping the order (pathfinder_closest_cell.cpp).
    constexpr bool PATHFINDER_CLOSEST_CELL = GAME_PATCHER_PATHFINDER_CLOSEST_CELL != 0;

    // Pathfinder closest cell, with PATHFINDER_CLOSEST_CELL: when no cell the search reached has room for the unit, it falls back to
    // the closest one where only allied units are in the way, so units ordered into their own army's crowd move as far as they can
    // (pathfinder_closest_cell.cpp).
    constexpr bool PATHFINDER_CLOSEST_CELL_ALLIES = GAME_PATCHER_PATHFINDER_CLOSEST_CELL_ALLIES != 0;

    // Partial paths continue: a unit on a move order that reaches the end of a path to the closest reachable cell plans again
    // towards its goal, as long as it keeps getting closer, instead of stopping there (move_partial_path.cpp).
    constexpr bool MOVE_PARTIAL_PATH = GAME_PATCHER_MOVE_PARTIAL_PATH != 0;

    // Tooltip upgrade description: a researched upgrade's tooltip keeps its description, with "already researched" added below
    // it instead of replacing it (tooltip_upgrade_description.cpp).
    constexpr bool TOOLTIP_UPGRADE_DESCRIPTION = GAME_PATCHER_TOOLTIP_UPGRADE_DESCRIPTION != 0;

    // Tooltip kill count: a unit's hover tooltip shows its kills (a battalion member its battalion's), formatted from the mod's
    // TOOLTIP:Kills string; without that string nothing changes (tooltip_kill_count.cpp).
    constexpr bool TOOLTIP_KILL_COUNT = GAME_PATCHER_TOOLTIP_KILL_COUNT != 0;

    // Mount health ratio: mounting and dismounting hand the health to the other form as a fraction of the maximum health
    // instead of as hit points, so toggling no longer heals or hurts the unit (mount_health_ratio.cpp).
    constexpr bool MOUNT_HEALTH_RATIO = GAME_PATCHER_MOUNT_HEALTH_RATIO != 0;

    // Hero recruits and the queue: a hero being recruited no longer holds up the units and upgrades queued behind it; its
    // recruit time is unchanged (hero_recruit_queue.cpp).
    constexpr bool HERO_RECRUIT_QUEUE = GAME_PATCHER_HERO_RECRUIT_QUEUE != 0;

    // Heroes joining battalions: a hero who leaves a building while a battalion (e.g. Mordor's Black Riders) is walking out of
    // it no longer joins that battalion; only objects that fit one of its free slots do (hero_battalion_absorption.cpp).
    constexpr bool HERO_BATTALION_ABSORPTION = GAME_PATCHER_HERO_BATTALION_ABSORPTION != 0;

    // Construction initial health: a structure starts its construction at 10 % of its maximum health instead of 1 hit point;
    // health still reaches the maximum when construction completes (construction_initial_health.cpp).
    constexpr bool CONSTRUCTION_INITIAL_HEALTH = GAME_PATCHER_CONSTRUCTION_INITIAL_HEALTH != 0;

    // Cooldowns follow recharge modifiers: a recharge modifier gained or lost while an ability recharges changes the rest of
    // that cooldown instead of only the next one (cooldown_modifiers.cpp).
    constexpr bool COOLDOWN_MODIFIERS = GAME_PATCHER_COOLDOWN_MODIFIERS != 0;

    // Group ability cooldown: with several units selected, an ability the whole group may use (OK_FOR_MULTI_EXECUTE) stays
    // ready and clickable while any of them has it ready, and fires on the ready ones only (group_ability_cooldown.cpp).
    constexpr bool GROUP_ABILITY_COOLDOWN = GAME_PATCHER_GROUP_ABILITY_COOLDOWN != 0;

    // Life drain on every hit: a DrainLife weapon heals its owner when each hit lands, so delayed hits (DelayTime) and every tick
    // of damage over time drain too, not only the first tick (life_drain.cpp).
    constexpr bool LIFE_DRAIN = GAME_PATCHER_LIFE_DRAIN != 0;

    // Multi-building selection: with only buildings of one kind selected, the key that selects the units of the selected kind (E)
    // also selects the other buildings of that kind, and a unit queued or cancelled is queued or cancelled in each of them; heroes and
    // revives stay with the first. Fortresses, camps, walls, gates, build plots and expansion pads are left out (multi_building_select.cpp).
    constexpr bool MULTI_BUILDING_SELECT = GAME_PATCHER_MULTI_BUILDING_SELECT != 0;

    // Multi-building command bar, with MULTI_BUILDING_SELECT: such a selection shows the command bar of its first building instead of
    // the multi-select bar, which has none of their buttons. Not needed once the buildings' buttons are OK_FOR_MULTI_SELECT in the INI
    // (multi_building_command_bar.cpp).
    constexpr bool MULTI_BUILDING_COMMAND_BAR = GAME_PATCHER_MULTI_BUILDING_COMMAND_BAR != 0;

    // Queue past the command point limit: human players may queue units and hero revives at the command point limit; they are paid
    // for at once and start building once there are command points for them. AI players keep the stock refusal
    // (queue_past_command_points.cpp).
    constexpr bool QUEUE_PAST_COMMAND_POINTS = GAME_PATCHER_QUEUE_PAST_COMMAND_POINTS != 0;

    // Lobby dropdowns stay open: in a LAN or online lobby an open dropdown no longer closes when another player changes their seat; the
    // lobby's refresh of every row reselects each box's row without closing it (lobby_dropdowns_stay_open.cpp).
    constexpr bool LOBBY_DROPDOWNS_STAY_OPEN = GAME_PATCHER_LOBBY_DROPDOWNS_STAY_OPEN != 0;

    // Random faction pool: a lobby seat on Random may name the factions it draws from; the draw at the match's start keeps to them.
    // Skirmish.ini keeps such a seat as Random, the pools go into the patcher's own file (random_faction_pool.cpp).
    constexpr bool RANDOM_FACTION_POOL = GAME_PATCHER_RANDOM_FACTION_POOL != 0;

    // Random faction pool picker, with RANDOM_FACTION_POOL: the lobby's commands and values for the movie's pool picker, and the
    // lobby's windows held off the mouse and Escape while the picker is open (random_faction_pool_picker.cpp).
    constexpr bool RANDOM_FACTION_POOL_PICKER = GAME_PATCHER_RANDOM_FACTION_POOL_PICKER != 0;

    // Tooltip timers: a button's tooltip ends with its ability's cooldown (or the time left), its unit's build time or its upgrade's
    // research time, formatted from the mod's TOOLTIP:Cooldown, TOOLTIP:CooldownRemaining, TOOLTIP:BuildTime and
    // TOOLTIP:ResearchTime strings; without them nothing changes (tooltip_timers.cpp).
    constexpr bool TOOLTIP_TIMERS = GAME_PATCHER_TOOLTIP_TIMERS != 0;

    // Network catch-up: a player who does not host a networked match catches up with the host (pairs of phases share a client
    // frame each, more pairs the further behind it is) and the network slowdown no longer holds that player back, which cuts their
    // command delay. Changes the pace only; every phase runs once per logic frame (network_catch_up.cpp).
    constexpr bool NETWORK_CATCH_UP = GAME_PATCHER_NETWORK_CATCH_UP != 0;

    // Network command send: a player who does not host a networked match sends their commands every client frame instead of
    // once per logic frame, which cuts about 0.1 s of their command delay on average. The host assigns every command's frame
    // as before (network_command_send.cpp).
    constexpr bool NETWORK_COMMAND_SEND = GAME_PATCHER_NETWORK_COMMAND_SEND != 0;

    // Material parameters: setting a model's colour or opacity to the value it already has no longer re-records the shader
    // material's parameters, which made special effects built from W3D models (Type = DRAWABLE particles) slow
    // (material_parameters.cpp). The picture is the same as before.
    constexpr bool MATERIAL_PARAMETERS = GAME_PATCHER_MATERIAL_PARAMETERS != 0;

    // Heat haze squares: the heat haze of fire effects (SMUDGE.tga particles) no longer shows as squares; it samples a copy of the
    // frame instead of the texture it draws into, and half a texel closer to where it is drawn (heat_haze_squares.cpp).
    constexpr bool HEAT_HAZE_SQUARES = GAME_PATCHER_HEAT_HAZE_SQUARES != 0;

    // Steady shadows: the shadow map moves by whole texels and changes its size in steps, so that the edges of shadows stay still
    // while the camera moves (steady_shadows.cpp).
    constexpr bool STEADY_SHADOWS = GAME_PATCHER_STEADY_SHADOWS != 0;

    // Animation channels: the rotation and position channels of animated models are evaluated in one step each instead of a
    // chain of calls, with the same poses (animation_channels.cpp).
    constexpr bool ANIMATION_CHANNELS = GAME_PATCHER_ANIMATION_CHANNELS != 0;

    // AI tunnel routing: a skirmish AI unit ordered across the map goes through its player's tunnel network (mine shafts) when
    // that is clearly shorter than walking, in at the shaft nearest to it and out at the shaft nearest its goal; when the network
    // is full it waits for room (ai_tunnel_routing.cpp).
    constexpr bool AI_TUNNEL_ROUTING = GAME_PATCHER_AI_TUNNEL_ROUTING != 0;

    // OS name fallback: the game no longer crashes at start on Windows 10 and 11 without the Windows XP compatibility mode; the
    // startup hardware report names an unknown Windows version "WINXX" instead of printing an unset pointer (os_name_fallback.cpp).
    constexpr bool OS_NAME_FALLBACK = GAME_PATCHER_OS_NAME_FALLBACK != 0;

    // Render thread: the game thread records its Direct3D 9 / D3DX calls and a second thread runs them in the same order, so
    // the game thread goes on with the next frame; a call whose result the game reads waits until the calls before it have run
    // (render_thread.cpp, render_recorder.cpp, render_queue.cpp).
    constexpr bool RENDER_THREAD = GAME_PATCHER_RENDER_THREAD != 0;

    // Render thread counts (off, for measuring builds): the render thread counts its calls, waits (by method and caller) and mirrors
    // and times its worker and the game thread's waits for it, for the debug mode's report (RENDER THREAD); without it the counting
    // code is not built at all (even unused, its checks cost the game thread ~5 ns a call).
    constexpr bool RENDER_THREAD_COUNTS = GAME_PATCHER_RENDER_THREAD_COUNTS != 0;

    // Frame pacing trace (off, for measuring builds): records 20 s of pass starts, the worker's Presents and the display's vertical
    // blanks a little after the match starts, into %TEMP%\bfme2-frame-trace.csv (instrumentation/frame_trace.cpp). Not built
    // otherwise.
    constexpr bool FRAME_PACING_TRACE = GAME_PATCHER_FRAME_PACING_TRACE != 0;

    // FPS counter: with -showfps on the game's command line, the frames per second are shown in the top left corner
    // (fps_counter.cpp).
    constexpr bool FPS_COUNTER = GAME_PATCHER_FPS_COUNTER != 0;

    // Borderless window: with -borderless on the game's command line, the game runs in a window without a frame that covers its
    // whole monitor at any resolution; the picture is stretched to it (borderless_window.cpp).
    constexpr bool BORDERLESS_WINDOW = GAME_PATCHER_BORDERLESS_WINDOW != 0;

    // Resolution list: the options screen offers every resolution of the monitor from 800 pixels wide, not only the 4:3 ones
    // (resolution_list.cpp).
    constexpr bool RESOLUTION_LIST = GAME_PATCHER_RESOLUTION_LIST != 0;

    // Anti-aliasing: the edges of the 3D view are smoothed before the control bar and the menus are drawn, unless the game is started
    // with -noantialiasing (anti_aliasing.cpp).
    constexpr bool ANTI_ALIASING = GAME_PATCHER_ANTI_ALIASING != 0;

    // Spellbook building placement: a spell button with an Object in the INI places that building like a porter does, for its normal
    // price; it builds itself (spellbook_building_placement.cpp).
    constexpr bool SPELLBOOK_BUILDING_PLACEMENT = GAME_PATCHER_SPELLBOOK_BUILDING_PLACEMENT != 0;

    // Placement zones: the INI properties CreatesPlacementZone and RequiresPlacementZone keep a building of a porter or the
    // spellbook within the range of an aura, e.g. a fog (placement_zones.cpp).
    constexpr bool PLACEMENT_ZONES = GAME_PATCHER_PLACEMENT_ZONES != 0;

    // Faction spell store: a faction's spell store is read from SpellStore_<Side>.apt when that file exists
    // (faction_spell_store.cpp).
    constexpr bool FACTION_SPELL_STORE = GAME_PATCHER_FACTION_SPELL_STORE != 0;

    // Terrain textures: while a map loads, the ground's textures are compressed on several cores instead of one after another, with
    // the same bytes (terrain_textures.cpp).
    constexpr bool TERRAIN_TEXTURES = GAME_PATCHER_TERRAIN_TEXTURES != 0;

    // Terrain textures check (off, for test builds): every ground texture is made again the game's way and compared; the result is
    // added to %TEMP%\bfme2-terrain-textures.txt. Loading then takes longer than without the patch.
    constexpr bool TERRAIN_TEXTURES_CHECK = GAME_PATCHER_TERRAIN_TEXTURES_CHECK != 0;
}
