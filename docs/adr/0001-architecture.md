# ADR 0001: Architecture

- **Status:** Accepted by the owner, 2026-12-25. Changes need the owner's answer.
- **Covers:** the structure of the v1 code: the modules, the contracts between them, the data flow, and the rules that keep them apart.
- **Does not cover:** scope, gameplay values, formulas and tickets. Those are in `docs/PLAN.md`, cited here as "PLAN 6" for section 6.
- **What is binding:** module names, the dependency table, every code block in section 6, and every numbered rule. A list that starts with "holds" describes content only; the ticket that builds it chooses the field names.

Sections 1–3 give the picture. Sections 4–13 are the contracts. Section 14 gives the reasons.

## 1. Summary

Project 341 is a single-player arena shooter: one human and up to seven bots in one arena.

The whole design follows from one idea: **the simulation is a closed, deterministic machine. Everything else either feeds it commands or watches it.**

- **Simulation** (`sim`) advances the world in fixed 8 ms ticks. Its only input is one `UserCmd` per player per tick. Its only outputs are a `WorldState` and a list of `GameEvent`.
- **Humans and bots are the same thing to the simulation.** The keyboard and mouse become a `UserCmd`. Each bot computes a `UserCmd`. Neither can touch the world in any other way.
- **Presentation** (`render`, `audio`, `ui`) reads the state and the events. It never writes back.
- **`app`** owns the main loop and connects the parts.

What this buys:

- The game rules run and are tested with no window, no GPU and no sound device.
- A bot cannot cheat through a back door, because there is none.
- The same match can be replayed from a seed, so bugs and benchmarks are repeatable.
- Multiplayer stays possible: only the caller of `World::tick` has to change (section 15).

## 2. What shapes the design

| Requirement | Source | What it demands |
| --- | --- | --- |
| Movement must match exact numbers at any frame rate | PLAN 6 | A fixed simulation step, separate from rendering |
| 240 FPS, tick under 1 ms | PLAN 1 | Flat data, no allocation in the tick, no hidden work |
| Bots must be fair opponents | PLAN 9 | Bots use the player's input path and see only what they perceive |
| Develop on macOS, ship on Windows | PLAN 1, 2 | One graphics API that both support; platform code only in `app` |
| Work is done one ticket at a time | PLAN 12 | Module boundaries that a machine checks, and written contracts |
| Multiplayer may come later | PLAN 1 | State is a copyable snapshot; input is a small command |

## 3. Overview

**Who may use whom.** An arrow means "may include and link". There are no upward or sideways arrows other than `ui → render`.

```
                        app
      ┌──────────┬───────┴───────┬──────────┐
      ▼          ▼               ▼          ▼
     ui ─────► render          audio       bots
      │          │               │          │
      └──────────┴───────┬───────┴──────────┘
                         ▼
                        sim          the rules of the game
                         ▼
                        map          the static level
                         ▼
                        core         helpers with no game knowledge
```

**How data moves in one tick.**

```
 keyboard, mouse ──► app ──► UserCmd for slot 0 ──┐
                                                  ├──► World::tick ──► WorldState + GameEvent[]
 bots ─────────────────────► UserCmd for 1..7 ────┘                          │
   ▲                                                                         │
   │  bots read the result on the next tick                                  │
   └─────────────────────────────────────────────────────────────────────────┤
                                                                             ├──► render ──► screen
                                                                             ├──► ui     ──► screen
                                                                             └──► audio  ──► speakers
```

Data moves in one direction. Nothing on the right side of `World::tick` can reach back into it.

## 4. Modules

Each module is a folder under `src/` and one CMake static library.

| Module | Responsibility | May use | Third-party libraries |
| --- | --- | --- | --- |
| `core` | Maths helpers, PCG32 generator, logging, TOML config reading and writing | nothing | glm, toml++ |
| `map` | Parse the `.map` file. Build brush planes, bevel planes, faces and the collision grid. Hold the entities | core | glm |
| `sim` | `World`: movement, collision traces, weapons, items, match rules, events, state hash | core, map | glm |
| `bots` | Navigation graph, perception, decisions, aiming. Output is `UserCmd` | core, map, sim | glm |
| `render` | Everything OpenGL: world, players, effects, 2D quads and text, screenshots | core, map, sim (read only) | glad, glm, stb_truetype, stb_image_write |
| `audio` | Load sounds and play them, positional or not | core, map, sim (read only) | miniaudio, glm |
| `ui` | HUD, scoreboard, kill feed, menus, debug panels | core, map, sim (read only), render (2D drawing only) | Dear ImGui, glm |
| `app` | Window, input, main loop, app states, settings, command line, run modes | everything | SDL3, Dear ImGui backends |

"Read only" means the module receives `const` references and has no way to change the world.

Other top-level folders: `tests/` (doctest), `tools/` (Python 3, standard library only), `assets/` (maps, shaders, sounds, fonts, config), `docs/`.

## 5. Dependency rules

1. A module uses only what its row in section 4 allows.
2. `sim` knows nothing about `bots`, presentation or `app`. It never calls them and never includes their headers.
3. `bots` and presentation do not know each other. When a bot needs to show something (the navigation graph), `app` asks `bots` for line segments and hands them to `render`.
4. SDL appears only in `app`. OpenGL appears only in `render`. miniaudio appears only in `audio`.

**How the rules are enforced**

- **CMake.** Each library links only the libraries in its row, and third-party include paths belong to targets. `#include <SDL3/SDL.h>` in `src/sim` does not compile.
- **`tools/check_includes.py`.** All modules share `src/` as their include root (`#include "sim/world.h"`), so CMake alone cannot stop `sim` from including a `render` header. This script reads every `#include` under `src/` and fails on any that the table forbids. It runs as a test.

## 6. Contracts

These types are the only things that cross module borders. All code is in namespace `p341`.

### 6.1 Limits

```cpp
inline constexpr int   kMaxPlayers     = 8;
inline constexpr int   kMaxProjectiles = 128;
inline constexpr int   kMaxItems       = 64;
inline constexpr int   kMaxEvents      = 256;      // per tick
inline constexpr int   kTickRate       = 125;      // ticks per second
inline constexpr float kTickSeconds    = 0.008f;
```

### 6.2 `MapData`: the static level (module `map`)

```cpp
struct MapData {
    std::vector<Brush>       brushes;        // solid convex brushes
    std::vector<SpawnPoint>  spawns;
    std::vector<ItemSpawn>   items;
    std::vector<PushTrigger> pushTriggers;   // jump pad volume and its target position
    std::vector<PointLight>  lights;
    CollisionGrid            grid;           // 128-unit cells that list nearby brushes
    glm::vec3                mins, maxs;     // bounds of the world
};

MapResult loadMap(std::string_view path);    // MapData, or an error message with a line number
```

- A `Brush` holds its planes (bevel planes included), its faces as polygons, its bounds and one material name per face.
- `MapData` is built once and never changes. It is the only data that `sim`, `bots` and `render` share about the level.
- Entity classes and keys are listed in PLAN 7.

### 6.3 `UserCmd`: the input (module `sim`)

```cpp
struct UserCmd {            // the only way any player or bot acts
    float yaw, pitch;       // degrees, absolute view angles
    float forward, right;   // -1..1
    uint8_t buttons;        // bit 0 fire, bit 1 jump, bit 2 crouch
    uint8_t weapon;         // requested weapon ID, 0 = no change
};
```

- Angles are absolute, not deltas, so a repeated or missing command cannot make the view drift.
- Buttons are levels: 1 while held. `app` makes sure a short press is seen for one tick (PLAN 4).
- A dead player's command is ignored, except that fire asks for a respawn (PLAN 8).

### 6.4 `MatchConfig` (module `sim`)

```cpp
struct MatchConfig {
    int        playerCount;      // active slots 0 .. playerCount-1, 1 to 8
    int        fragLimit;        // 20, 0 = no limit (headless)
    int        timeLimitTicks;   // 75,000 = 10 minutes
    int        warmupTicks;      // 625 = 5 s
    MoveTuning move;             // every value in the PLAN 6 table
};
```

### 6.5 `World`: the simulation (module `sim`)

```cpp
class World {
public:
    void load(const MapData&, const MatchConfig&, uint64_t seed);
    void tick(std::span<const UserCmd> cmds);      // exactly one 8 ms step
    void setMoveTuning(const MoveTuning&);         // debug tuning panel only

    const WorldState&           state() const;
    std::span<const GameEvent>  events() const;    // events from the last tick
    const MapData&              map() const;
    uint64_t                    hash() const;
};

Trace traceBox(const MapData&, glm::vec3 from, glm::vec3 to, glm::vec3 mins, glm::vec3 maxs);
bool  isValid(const World&);    // false on NaN, a player in a solid, or a player outside the map
```

- `load` resets everything, seeds the generator, places the items and spawns every active player. The `MapData` MUST outlive the `World`; the world keeps a pointer to it.
- `tick` needs `cmds.size() == kMaxPlayers`. `cmds[i]` belongs to slot `i`. Commands for inactive slots are ignored.
- `events()` is valid until the next `tick`, which overwrites it.
- `setMoveTuning` exists for the T06 tuning panel. It is called between ticks. Tests of determinism and headless runs never call it.
- `traceBox` is the collision query (PLAN 7). It tests the map only. With a zero-size box it is a ray; bots use that for line of sight.
- `hash` is FNV-1a 64-bit over the bytes of `WorldState`.

### 6.6 `WorldState`: the snapshot (module `sim`)

`WorldState` is one trivially copyable struct with fixed-size arrays. It contains no pointers and no containers.

| Part | Holds |
| --- | --- |
| Match | tick number, phase (warmup, playing, results), phase timer, the PCG32 generator |
| `players[8]` | active, alive, origin, velocity, view angles, grounded, crouched, jump released, health, armor, weapons owned, current and pending weapon, switch timer, refire timer, ammo per weapon, kills, respawn timer, touching a jump pad |
| `projectiles[128]` | active, owner, origin, velocity, ticks left |
| `items[64]` | type, floor position, present, respawn timer |

Rules for this struct:

1. Every duration is a count of ticks, stored as an integer.
2. It MUST have no padding bytes, because `hash` reads raw bytes. The header turns the padding warning into an error (`-Wpadded`, MSVC `C4820`).
3. Because it is a flat copy, `app` keeps the previous state for interpolation with one assignment, and a later network layer can send it as a snapshot.

### 6.7 `GameEvent`: what happened (module `sim`)

```cpp
struct GameEvent {
    EventType type;
    uint8_t   player;    // slot that the event is about, 255 = none
    uint8_t   other;     // second slot, 255 = none
    uint8_t   param;     // weapon ID, item index or match phase
    float     amount;    // damage
    glm::vec3 pos;       // where it happened
    glm::vec3 pos2;      // end point of a shot
};
```

| `EventType` | Emitted when | Fields | Consumers |
| --- | --- | --- | --- |
| `Spawn` | a player spawns or respawns | `player`, `pos` | audio |
| `Jump` | a player jumps | `player`, `pos` | audio, bot hearing |
| `Land` | a player goes from airborne to grounded | `player`, `pos` | audio, bot hearing |
| `JumpPad` | a player first touches a jump pad | `player`, `pos` | audio, bot hearing |
| `WeaponSwitch` | a weapon switch starts | `player`, `param` = new weapon | audio |
| `WeaponFire` | a shot is fired | `player`, `param` = weapon, `pos` = eye, `pos2` = end of an instant-hit trace, `other` = first player hit | audio, bot hearing, render (tracer, rail beam, sparks at `pos2` when no player was hit) |
| `Explosion` | a rocket explodes | `player` = owner, `pos` | audio, render |
| `Damage` | a player loses health or armor | `player` = victim, `other` = attacker, `amount`, `pos` | render (hit flash), audio (hit sound for the attacker) |
| `Death` | a player dies | `player` = victim, `other` = killer (same slot = suicide), `param` = weapon | ui (kill feed), audio |
| `ItemPickup` | an item is picked up | `player`, `param` = item index, `pos` | audio, bot hearing |
| `ItemRespawn` | an item returns | `param` = item index, `pos` | audio |
| `MatchPhase` | the match phase changes | `param` = new phase | ui, audio |

- Events are one-way notices. Dropping all of them MUST NOT change the simulation.
- The list holds at most `kMaxEvents` per tick. Extra events are dropped and counted in the log.
- Lasting things are state, not events. The rocket trail is drawn from `projectiles`, not from an event.

### 6.8 Bots (module `bots`)

```cpp
NavGraph buildNavGraph(const MapData&);                  // once, after the map loads

class Bot {
public:
    void    reset(int slot, int skill, uint64_t seed);
    UserCmd think(const World&, const NavGraph&);        // once per tick, before World::tick
    int     stuckEvents() const;
};
```

## 7. One frame, step by step

`app` runs this loop. The values are in PLAN 4.

1. **Input.** Poll SDL events. Add mouse movement to the view angles at once. Record which keys are held and latch every new press.
2. **Time.** Add the elapsed time to an accumulator kept in integer nanoseconds. The number of due ticks is the accumulator divided by 8 ms, at most 10. Time beyond 10 ticks is dropped.
3. **For each due tick:**
   1. Build the `UserCmd` for slot 0 from the current view angles, the held keys and the latched presses. Clear the latches.
   2. Each bot fills its slot: `cmds[i] = bot.think(world, nav)`. The bot sees the state and events of the previous tick.
   3. Copy `world.state()` into `previous`.
   4. Call `world.tick(cmds)`.
   5. Pass `world.events()` to `render`, `audio` and `ui`. This MUST happen before the next tick, which overwrites the list.
4. **Draw.** `alpha` is the accumulator remainder divided by 8 ms. `render` draws every position blended from `previous` to the current state by `alpha`. The local camera uses the view angles from step 1 with no blending. `ui` draws on top. `audio` gets the listener position.
5. **Swap**, then wait for the frame limit.

Why positions are blended but angles are not: blending hides the 8 ms steps at high frame rates and costs at most one tick of delay on positions. The player would feel the same delay on the mouse, so the camera angles skip it.

While the app is in a menu or paused, steps 2 and 3 do not run.

## 8. Simulation rules

1. **One way in.** The world changes only inside `World::tick`. The single exception is `setMoveTuning` (section 6.5).
2. **Deterministic.** The same binary, map, config, seed and commands MUST give the same `hash`. To keep this true: no clock, no global random functions, no fast-math, no uninitialised memory, and players always handled in slot order. Results are not required to match between different builds or platforms.
3. **No allocation.** `World::tick` MUST NOT allocate heap memory. All storage is in `WorldState` and the event array.
4. **Ticks, not seconds.** Every duration is converted to ticks, rounding up, when the match loads.
5. **One generator.** All randomness in `sim` comes from the PCG32 generator inside `WorldState`.
6. **No exceptions** are thrown from `sim` or `bots`.

**Order inside `World::tick`**

1. Clear the event list. Advance the tick number and the phase timer.
2. For each active slot, in slot order: respawn if due; otherwise move (PLAN 6), test jump pads, then switch or fire the weapon (PLAN 8). Damage applies at once.
3. Move the projectiles and resolve explosions.
4. Resolve item pickups and item respawns. Apply health and armor decay.
5. Check the frag limit and the time limit.

In the results phase, only step 1 runs.

A known cost of step 2: if two players kill each other in the same tick, the lower slot fires first and survives. This is accepted for v1.

## 9. Bots

A bot is a function from what it has perceived to a `UserCmd`. It runs in four stages:

```
 WorldState, GameEvent[], MapData
              │
              ▼
   ┌─ perception ─┐   the only code that may read other players from WorldState.
   │              │   Output: the bot's beliefs (enemies seen or heard, with their age).
   ├─ decisions ──┤   every 31 ticks: score the goals, pick one.
   ├─ navigation ─┤   path over the NavGraph to the goal; gives the next waypoint.
   └─ aiming ─────┘   turn limits, aim error, strafing, weapon choice.
              │
              ▼
           UserCmd
```

1. **Fair by structure.** Decisions, navigation and aiming read the bot's beliefs, never another player's state. Only perception reads `WorldState` for other players, and it applies the view, line-of-sight and hearing rules of PLAN 9.
2. **Same powers as a human.** A bot acts only through its `UserCmd`. Turn-speed limits apply to the angles it writes.
3. **Repeatable.** A bot MUST NOT read the clock or use global random functions. It counts ticks. Its generator is seeded from the match seed and its slot.
4. **Spread the cost.** Bots decide on different ticks (offset by slot), and one path search per decision gives the travel time to every item.
5. **Ownership.** `app` owns the `NavGraph` and the `Bot` objects. Bot memory is not part of `WorldState`. Bots may allocate; the tick budget of PLAN 1 still includes their time.

## 10. Presentation

| Module | Gets | Does |
| --- | --- | --- |
| `render` | `MapData` once; events after each tick; `previous`, current state, `alpha` and camera angles each frame; debug lines | Builds brush meshes grouped by material at load. Turns events into pooled particles. Draws the world, players, effects. Offers 2D quads and text to `ui`. Writes screenshots |
| `audio` | events after each tick; listener position and direction each frame | Plays one sound per event at its position. Does nothing when there is no sound device |
| `ui` | events after each tick; current state each frame | Draws the HUD, scoreboard, kill feed and menus through `render`'s 2D functions. Draws debug panels with Dear ImGui |

1. Presentation never changes the world and the simulation never calls presentation.
2. Anything presentation needs MUST be in `WorldState` or in a `GameEvent`. If it is missing, add it there; do not add a call into `sim`.
3. The world is Z-up (PLAN 5). `render` converts to OpenGL's axes in the view matrix and nowhere else.
4. OpenGL 4.1 has no debug callback. Debug builds call `glGetError` after every OpenGL call and treat an error as a failure.

## 11. App

`app` owns the window, the OpenGL context, the `MapData`, the `World`, the `NavGraph`, the bots and the three presentation modules. It is a static library plus a thin `main.cpp`, so tests can link the loop logic and drive it with a fake clock.

**App states**

```
 Menu ──start──► Playing ──Esc──► Paused
   ▲               │  ▲              │
   │               │  └────resume────┘
   │               ▼ match ends
   └──────────── Results
```

The match phases (warmup, playing, results) belong to `sim`. The app states belong to `app` and decide whether ticks run and which screen is drawn. Until T17 adds the menu, the app starts in Playing.

**Run modes.** All four use the same `World` and the same bots. The flags are in PLAN 11.

| Mode | Loop | Purpose |
| --- | --- | --- |
| Game | section 7 | Playing |
| Headless | steps 3.2 and 3.4 of section 7, plus `isValid`, as fast as possible | Tests, CI matches, tick timing |
| Benchmark | section 7 with a fixed seed and bots in every slot | Frame-time measurement (T19) |
| Screenshot | one frame drawn off-screen at a given size | HUD layout checks (T11) |

## 12. Cross-cutting rules

- **Threads.** The game runs on one thread. miniaudio runs its own device thread; `audio` talks to it only through miniaudio's functions. There is no job system.
- **Time.** Only `app` reads the clock. `sim` and `bots` count ticks.
- **Errors.** Loaders return an error value with a message. A startup failure (no OpenGL context, bad map) is logged, shown in a message box, and ends with a non-zero exit code. Assertions guard programmer errors in debug builds.
- **Logging.** `core` writes log lines to stderr and to a file in the settings folder.
- **Settings.** `core` reads and writes TOML. `app` owns the settings values. An invalid value falls back to its default with a log line.
- **Files.** Assets load from the `assets` folder next to the executable (`SDL_GetBasePath`). Settings and logs go to `SDL_GetPrefPath`. Tests get the asset folder through a compile definition from CMake.
- **Names.** The display name, executable name and settings folder come from one CMake-generated header (PLAN 1).

## 13. Build and tests

| Target | Contains | Needs a window |
| --- | --- | --- |
| one library per module | `src/<module>/` | no |
| `project341` | `src/app/main.cpp` and every module | yes, except in headless mode |
| test program | `tests/` except `tests/acceptance/`, and every module | no |
| one acceptance test program per ticket | `tests/acceptance/<ticket>/` and every module | no |

| What | How it is tested |
| --- | --- |
| `core`, `map`, `sim`, `bots` | Unit tests on the public contracts. Whole matches through the headless loop |
| Determinism | Two runs with equal input give equal hashes |
| No allocation in `tick` | The test program replaces global `operator new` with a counting version; the count MUST NOT change across ticks |
| Main loop | Loop logic driven by a fake clock |
| HUD layout | A pure layout function checked at each target resolution |
| `render`, `audio`, feel | Debug-build `glGetError` checks, screenshots, and the owner's play checks |
| Module borders | CMake links plus `tools/check_includes.py` |

## 14. Decisions and reasons

| # | Decision | Reason | Price |
| --- | --- | --- | --- |
| 1 | Fixed 125 Hz simulation, separate from rendering | Movement depends on step size. A fixed step gives the same feel and the same test numbers at any frame rate | Positions are drawn up to 8 ms late; the camera angles are exempt |
| 2 | `UserCmd` is the only input | Humans, bots, tests and a future network all use one path | A bot cannot take shortcuts; everything it does must be expressible as input |
| 3 | `WorldState` is one flat, fixed-size struct | Copy for interpolation, hash for determinism, no allocation, a ready snapshot format | Hard limits: 8 players, 128 projectiles, 64 items |
| 4 | Events flow one way | The simulation runs with no window, and presentation cannot change the outcome | Presentation cannot ask questions; what it needs must be in the state or an event |
| 5 | One static library per module, plus an include check | The dependency rules are checked by a machine, not by review | A little more CMake and one script |
| 6 | Bots perceive through one gate | Fairness becomes a property of the structure and can be tested | Bots need their own memory of what they saw |
| 7 | The `.map` file is loaded directly; brushes are both the render and the collision geometry | No compile step, no extra tool, one small map | No visibility culling; fine for one arena |
| 8 | OpenGL 4.1 core | The newest version macOS offers, so one renderer serves both platforms | No debug callback, no compute shaders, and the API is deprecated on macOS |
| 9 | One thread | Determinism and simple code; the budgets allow it | No use of extra cores |
| 10 | Determinism only within one binary | Matching floating-point results across compilers is costly and nothing in v1 needs it | Lockstep networking across platforms is ruled out (section 15 uses a server instead) |
| 11 | Players do not block each other | Movement traces stay map-only and do not depend on player order; bots cannot body-block each other in narrow places | Players can walk through each other |

## 15. Path to multiplayer

Nothing here is built in v1. It shows why the rules above exist.

- A server owns the `World` and calls `tick`. Clients send `UserCmd` and receive `WorldState` snapshots and events.
- `UserCmd` is already small and self-contained, and `WorldState` is already a flat snapshot.
- A client can predict its own movement by running the same movement code on its own commands.
- Presentation already works from state and events alone, so it does not care where they come from.
- Bots run on the server through the same `think` call.

## 16. Choices made in review

The plan did not decide these. The review chose a default for each, and the owner accepted them with this ADR.

1. **Players do not block each other** (decision 11). The alternative is solid players, which needs player boxes in movement traces and a rule for who moves first.
2. **`ui` may use `render`'s 2D drawing.** The plan's table gave `ui` no way to draw.
3. **`setMoveTuning` is a second way to change the world**, for the T06 tuning panel only.
4. **Players are handled in slot order**, so the lower slot wins a same-tick trade (section 8).
5. **The 1 ms tick budget includes bot thinking** (section 9, rule 5).
6. **The sim never switches weapons by itself**, and warmup allows movement only (PLAN 8).
