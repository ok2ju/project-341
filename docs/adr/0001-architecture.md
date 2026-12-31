# ADR 0001: Architecture

- **Status:** Rewritten on 2026-12-25 for the 5v5 round game, then edited from the review before T01 (decisions 37–157 in `docs/DECISIONS.md`). It replaces the version that the owner accepted for the free-for-all design. It is accepted when the owner approves the branch `docs/redesign-5v5`. Changes need the owner's answer.
- **Covers:** the structure of the v1 code: the modules, the contracts between them, the data flow, and the rules that keep them apart.
- **Does not cover:** scope, gameplay values, formulas and tickets. Those are in `docs/PLAN.md`, cited here as "PLAN 6" for section 6.
- **What is binding:** module names, the dependency table, every code block in section 6, and every numbered rule. A list that starts with "holds" describes content only; the ticket that builds it chooses the field names.
- **Drafts:** the choices that this document made as drafts, D71–D78, are approved (decision 153). Section 16 lists them. No draft mark is left: the T09 gate approved D15, the layout of `arena01` in PLAN (decision 232).

Sections 1–3 give the picture. Sections 4–13 are the contracts. Section 14 gives the reasons.

## 1. Summary

Project 341 is a single-player team shooter: one human and nine bots play 5v5 rounds on one map.

The whole design follows from one idea: **the simulation is a closed, deterministic machine. Everything else either feeds it commands or watches it.**

- **Simulation** (`sim`) advances the world in fixed 8 ms ticks. Its only input is one `UserCmd` per player per tick. Its only outputs are a `WorldState` and a list of `GameEvent`. The round rules, the weapons and the skills are all inside it.
- **Humans and bots are the same thing to the simulation.** The keyboard and mouse become a `UserCmd`. Each bot computes a `UserCmd`. Neither can touch the world in any other way.
- **Characters, skills and weapons are rows of data.** Code exists per weapon kind, per skill delivery and per skill effect, never per character.
- **Presentation** (`render`, `audio`, `ui`) reads the state and the events. It never writes back.
- **`app`** owns the main loop and connects the parts.

What this buys:

- The game rules run and are tested with no window, no GPU and no sound device.
- A bot cannot cheat through a back door, because there is none.
- The same match can be replayed from a seed, so bugs and benchmarks are repeatable.
- A test can put the world into any situation in one step, because the whole memory of the simulation is one struct.
- Multiplayer stays possible: only the caller of `World::tick` has to change (section 15).

## 2. What shapes the design

| Requirement | Source | What it demands |
| --- | --- | --- |
| Movement must match exact numbers at any frame rate | PLAN 6 | A fixed simulation step, separate from rendering |
| 240 FPS, tick under 1 ms, with 10 players | PLAN 1 | Flat data, no allocation in the tick, no hidden work |
| Bots must be fair opponents and teammates | PLAN 9 | Bots use the player's input path and see only what they perceive |
| 12 characters, 36 skills and 13 weapons arrive in three steps | PLAN 8, 12, 14 | Data rows, and code only per kind, delivery and effect |
| Tests are written before the code | PLAN 11 | A test must reach any situation in one step: the state can be written back |
| Develop on macOS, ship on Windows | PLAN 1, 2 | One graphics API that both support; platform code only in `app`, in the crash log of `core`, and where a third-party call needs a wide path |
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
                        sim          the rules of the game, the tables, the draft
                         ▼
                        map          the static level
                         ▼
                        core         helpers with no game knowledge
```

**Before a match.**

```
 command line or menu ──► MatchConfig ──► draft (pure functions in sim) ──► MatchConfig.characters ──┐
 loadMap ───────────────► MapData ───────────────────────────────────────────────────────────────────┼──► World::load
 match seed ─────────────────────────────────────────────────────────────────────────────────────────┘
```

**How data moves in one tick.**

```
 keyboard, mouse ──► app ──► UserCmd for slot 0 ──┐
                                                  ├──► World::tick ──► WorldState + GameEvent[]
 bots ─────────────────────► UserCmd for 1..9 ────┘                          │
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
| `core` | Maths helpers, PCG32 generator, logging, the crash log, TOML config reading and writing | nothing | glm, toml++ |
| `map` | Parse the `.map` file. Build brush planes, bevel planes, faces and the collision grid. Hold the entities. Report the map errors | core | glm |
| `sim` | `World`: movement, collision traces, player collision, weapons, skills, rounds, the zone, events, state hash. The character, skill and weapon tables. The draft functions | core, map | glm |
| `bots` | Navigation graph, path follower, perception, team plan, decisions, aiming and gunplay. Output is `UserCmd` | core, map, sim | glm |
| `render` | Everything OpenGL: world, sky, characters, weapon view, effects, 2D quads and text, screenshots. The loaders of images and models, the material rows and the look rows | core, map, sim (read only) | glad, glm, stb_truetype, stb_image_write, stb_image, cgltf |
| `audio` | Load sounds and play them, positional or not | core, map, sim (read only) | miniaudio, glm |
| `ui` | HUD, scoreboards, kill feed, round banner, menus, draft screen, debug panels | core, map, sim (read only), render (2D drawing, the camera, the blended player boxes and the team colours) | Dear ImGui, glm |
| `app` | Window, input, main loop, app states, settings, command line, run modes, spectating | everything | SDL3, Dear ImGui backends |

"Read only" means the module receives `const` references and has no way to change the world.

Other top-level folders: `tests/` (doctest; `tests/acceptance/<ticket>/` and `tests/support/` are described in section 13), `tools/` (Python 3, standard library only; the scripts under `tools/blender/` are the one exception: they use `bpy`, run in Blender on the development Mac only, and their results are committed, decision 673), `assets/` (maps, shaders, sounds, fonts, icons, config, textures, models, sky, and `sources.toml`, the list of the art sources), `art/` (the downloaded art packs, not committed), `docs/`.

## 5. Dependency rules

1. A module uses only what its row in section 4 allows.
2. `sim` knows nothing about `bots`, presentation or `app`. It never calls them and never includes their headers.
3. `bots` and presentation do not know each other. When a bot needs to show something (the navigation graph today; its beliefs and its goal if the backlog item for that overlay is built), `app` asks `bots` for plain data and hands it to `render` or `ui`.
4. SDL appears only in `app`. OpenGL appears only in `render`. miniaudio appears only in `audio`.

**How the rules are enforced**

- **CMake.** Each library links only the libraries in its row, and third-party include paths belong to targets. `#include <SDL3/SDL.h>` in `src/sim` does not compile.
- **`tools/check_includes.py`.** All modules share `src/` as their include root (`#include "sim/world.h"`), so CMake alone cannot stop `sim` from including a `render` header. This script reads every source file under `src/` and runs as a test. It fails on:
  - any `#include` that the table forbids;
  - `<chrono>`, `<ctime>`, `<random>` or `<thread>` in `src/sim` or `src/bots`;
  - any call of `World::restoreState` under `src/` (section 6.5).

## 6. Contracts

These types are the only things that cross module borders. All code is in namespace `p341`.

### 6.1 Limits

```cpp
inline constexpr int     kTeamCount      = 2;
inline constexpr int     kMaxTeamSize    = 5;
inline constexpr int     kMaxPlayers     = 10;       // kTeamCount × kMaxTeamSize
inline constexpr int     kMaxProjectiles = 128;
inline constexpr int     kMaxAreas       = 32;       // skill areas and placed triggers
inline constexpr int     kMaxEvents      = 256;      // per tick
inline constexpr int     kTickRate       = 125;      // ticks per second
inline constexpr float   kTickSeconds    = 0.008f;
inline constexpr uint8_t kNone           = 255;      // no slot, no character, no skill, no weapon

constexpr int teamOf(int slot) { return slot / kMaxTeamSize; }   // 0 = team A, 1 = team B
```

- Team A is slots 0–4 and team B is slots 5–9 (PLAN 1). A player's team is never stored: it is `teamOf(slot)`.
- `kMaxEvents` holds a heavy tick. All 10 players fire an 8-pellet weapon on one tick and every pellet hits: 10 × (1 `WeaponFire` + 8 `Impact` + 8 `Damage`) = 170 events. One footstep each makes 180. It is not the largest tick that play can produce: skills, jumps, deaths and projectile impacts add to it. Section 6.7 says what happens above the cap.

### 6.2 `MapData`: the static level (module `map`)

```cpp
struct MapData {
    std::vector<Brush>       brushes;        // solid convex brushes
    std::vector<SpawnPoint>  spawns;         // file order, 0 to 5 per side
    std::optional<Brush>     zone;           // the zone volume, not solid
    std::vector<glm::vec3>   lanePoints;     // empty, or lane 0 then lane 2
    std::vector<PushTrigger> pushTriggers;   // jump pad volume and its target position
    std::vector<PointLight>  lights;
    CollisionGrid            grid;           // 128-unit cells that list nearby brushes; larger for an oversized map (PLAN 7)
    glm::vec3                mins, maxs;     // bounds of the world
};

MapResult loadMap(std::string_view path);    // MapData, or an error message with a line number
MapResult parseMap(std::string_view text);   // the same for the text of a file; loadMap calls it
```

- A `Brush` holds its planes (bevel planes included), its faces as polygons, its bounds and one material name per face.
- A `SpawnPoint` holds its origin, its angle and its side. `side` names a map side, not a team. The spawn index of a point is its position among the points of its side, in the order of `spawns`.
- The zone is a brush like any other, but it is not in `brushes`, so no trace hits it. `render` draws it.
- `sim` does not read `lanePoints`. Bots and the balance test do.
- `MapData` is built once and never changes. It is the only data that `sim`, `bots` and `render` share about the level.
- `loadMap` returns an error for every case under "Map errors" in PLAN 7. A map may hold fewer entities than a match needs, so that test maps stay small; `World::load` checks what the match needs (section 6.5).
- Entity classes and keys are listed in PLAN 7.

### 6.3 `UserCmd`: the input (module `sim`)

```cpp
struct UserCmd {            // the only way any player or bot acts
    float    yaw, pitch;    // degrees, absolute view angles
    float    forward, right;   // -1..1
    uint16_t buttons;       // bit 0 fire, 1 jump, 2 crouch, 3 walk, 4 reload, 5 zoom,
                            // 6 Movement skill, 7 Control skill, 8 Protect skill
    uint8_t  weapon;        // requested weapon slot: 1 base, 2 signature, 0 = no change
};
```

- Angles are absolute, not deltas, so a repeated or missing command cannot make the view drift.
- Buttons are levels: 1 while held. `app` makes sure a short press is seen for one tick (PLAN 4). Where a rule needs a new press (jump without autohop, a skill), the simulation compares with the buttons of the last command, which it keeps in `WorldState`.
- `weapon` is a slot, not a weapon ID (PLAN 8).
- The simulation never writes view angles. Recoil is a separate offset in `WorldState` (PLAN 8).
- A dead player's command is ignored. While the human is dead, `app` itself uses the fire key and the jump key (section 7).
- In the freeze phase only the view angles of a command apply (section 8).

### 6.4 `MatchConfig` (module `sim`)

```cpp
struct MatchConfig {
    int        teamSize;                  // players per team, 1 to 5
    int        roundsToWin;
    int        bansPerTeam;               // used by the draft only
    int        freezeTicks;               // 0 = no freeze phase
    int        zoneUnlockTicks;
    int        zoneWinTicks;              // 0 = the zone is off
    int        roundLimitTicks;           // 0 = no limit
    int        roundEndTicks;
    uint8_t    characters[kMaxPlayers];   // character ID per slot, kNone = no character
    bool       skillsOn;                  // false ignores every skill button
    bool       solo;                      // true: only slot 0 is active, no rounds
    MoveTuning move;                      // every value in the PLAN 6 table
};
```

- PLAN 8 gives the default and the meaning of every field. This block gives names and types only, so each value has one source.
- With a smaller `teamSize`, the first `teamSize` slots of each team are active (PLAN 1).
- The simulation accepts any character IDs that have a row, duplicates included. Uniqueness is a rule of the draft (section 6.10).
- A ticket that adds a field also adds its neutral value to the helper in `tests/support/` (section 13).
- The difficulty of each team is not a field, because the simulation does not use it. `app` holds both values and passes them to the bots (section 6.8, decision 118).

### 6.5 `World`: the simulation (module `sim`)

```cpp
struct LoadResult { bool ok; std::string message; };   // message is empty when ok

class World {
public:
    LoadResult load(const MapData&, const MatchConfig&, uint64_t seed);
    void tick(std::span<const UserCmd> cmds);      // exactly one 8 ms step
    void setMoveTuning(const MoveTuning&);         // debug tuning panel only
    void restoreState(const WorldState&);          // tests and tools only

    const WorldState&           state() const;
    std::span<const GameEvent>  events() const;    // events from the last tick
    const MapData&              map() const;
    const MatchConfig&          config() const;
    uint64_t                    hash() const;
};

enum class HitZone : uint8_t { None, Head, Body, Legs };   // None: splash, or no player hit

struct MoveTrace  { Trace trace; uint8_t player; };                 // the slot whose box stopped the move, or kNone
struct ShotTrace  { Trace trace; uint8_t player; HitZone zone; };   // the enemy hit, or kNone
struct HitVolumes { glm::vec3 bodyMins, bodyMaxs, headMins, headMaxs; float legSplitZ; };

Trace      traceBox(const MapData&, glm::vec3 from, glm::vec3 to, glm::vec3 mins, glm::vec3 maxs);
Trace      traceBoxBruteForce(const MapData&, glm::vec3 from, glm::vec3 to,
                              glm::vec3 mins, glm::vec3 maxs);   // no grid; for the grid test only
MoveTrace  traceMove(const MapData&, const WorldState&, int slot,
                     glm::vec3 from, glm::vec3 to, glm::vec3 mins, glm::vec3 maxs);
ShotTrace  traceShot(const MapData&, const WorldState&, int slot, glm::vec3 from, glm::vec3 to);
HitVolumes hitVolumes(bool crouched);              // relative to the origin, PLAN 5
float      currentSpread(const WorldState&, int slot);
bool       isValid(const World&);    // false on NaN, a player in a solid, or a player outside the map
```

- `load` resets everything, seeds the generator and places every active player on its spawn point, with team A on side 0. It returns an error when a side has fewer spawn points than `teamSize`, or when the zone is on and the map has no zone (PLAN 7). With `solo` it needs one spawn point on side 0 only and ignores `teamSize`. It also returns an error when an active slot has a character ID with no row. The `MapData` MUST outlive the `World`; the world keeps a pointer to it.
- `tick` needs `cmds.size() == kMaxPlayers`. `cmds[i]` belongs to slot `i`. Commands for inactive slots are ignored.
- `events()` is valid until the next `tick`, which overwrites it.
- `setMoveTuning` exists for the T08 tuning panel. It is called between ticks. Tests of determinism and headless runs never call it.
- `restoreState` copies the given state into the world and clears the event list. It is the test seam: a test loads a map, reads `state()`, edits a copy, restores it, then ticks (PLAN 11). Only tests and tools call it; `tools/check_includes.py` fails on any call under `src/`.
- **No memory outside the state.** A `World` holds four things: the pointer to the `MapData`, a copy of the `MatchConfig`, the `WorldState` and the event list. The first two are inputs that a tick never changes. Nothing that a tick computes is kept anywhere but in the `WorldState`. So a restored state continues exactly as the run it came from, with the same map and config.
- `traceBox` is the collision query against the map only. PLAN 7 gives `Trace` and its values. With a zero-size box it is a ray; bots use that for line of sight.
- `traceMove` adds the boxes of the other living players, as movement sees them: a player that already overlaps the box at `from` does not block (PLAN 7).
- `traceShot` is a ray against the map and the hit volumes of the living enemies of `slot`. It tests the head box before the body box and reports the zone (PLAN 8).
- `hitVolumes` is the one source of the head box, the body box and the leg split. `sim`, the head aim of bots and the character models in `render` all use it.
- `currentSpread` is the spread formula of PLAN 8 for the weapon in hand. The simulation and the crosshair both use it.
- `hash` is FNV-1a 64-bit over the bytes of `WorldState`.

`LoadResult`, `config()`, the two player traces, `hitVolumes` and `currentSpread` are new in this version.

### 6.6 `WorldState`: the snapshot (module `sim`)

`WorldState` is one trivially copyable struct with fixed-size arrays. It contains no pointers and no containers.

| Part | Holds |
| --- | --- |
| Match | tick number; phase (`Freeze`, `Playing`, `RoundEnd`, `MatchEnd`) and phase timer; round timer; rounds won per team; the result of the last round (a team, or a draw); the map side of team A; the zone: unlocked or not, the team whose counter gained on this tick, the counter of each team; the PCG32 generator |
| `players[10]` | active, alive, character; origin, velocity, view angles, grounded, crouched, touching a jump pad, the buttons of the last command, the ground distance since the last footstep; health, shield and its timer; the weapon slot in hand and the pending one, switch timer, refire timer, reload timer, zoom timer and zoomed or not, magazine and reserve per weapon slot, `recoilOffset`; the cooldown of each skill, one fixed field per timed effect (PLAN 14), `tetherEffect`, `speedEffect`, `reductionEffect` and `slowEffect` among them; `tetherPoint`, `beamShots`, `airEffect`, `chargeTimer`; kills, deaths |
| `projectiles[128]` | `Projectile`: active, owner, weapon, origin, velocity, ticks left |
| `areas[32]` | owner, skill, origin, `Area::way`, ticks left (0 = free) |

Rules for this struct:

1. Every duration is a count of ticks, stored as an integer.
2. It MUST have no padding bytes, because `hash` reads raw bytes. The header turns the padding warning into an error (`-Wpadded`, MSVC `C4820`).
3. Because it is a flat copy, `app` keeps the previous state for interpolation with one assignment, a test restores it with one call, and a later network layer can send it as a snapshot.
4. It is the whole memory of the simulation (section 8, rule 7).

What this table adds beyond PLAN: the result of the last round and the zone holder are state, because the HUD shows them for longer than one tick. The buttons of the last command and the footstep distance are state, because rule 7 allows no other place. The "in a fight" state of PLAN 9 is not here: bots derive it from `Damage` events.

### 6.7 `GameEvent`: what happened (module `sim`)

```cpp
struct GameEvent {
    EventType type;
    uint8_t   player;    // slot that the event is about, kNone = none
    uint8_t   other;     // second slot, kNone = none
    uint8_t   param;     // weapon ID, skill ID or match phase
    HitZone   zone;      // Damage and Death only
    float     amount;    // damage
    glm::vec3 pos;       // where it happened
    glm::vec3 pos2;      // end point of a shot, target point of a skill
};
```

| `EventType` | Emitted when | Fields | Consumers |
| --- | --- | --- | --- |
| `Jump` | a player jumps | `player`, `pos` | audio, bot hearing |
| `Land` | a player goes from airborne to grounded | `player`, `pos` | audio, bot hearing |
| `Footstep` | a player has run the footstep distance of PLAN 6 | `player`, `pos` | audio, bot hearing |
| `JumpPad` | a player first touches a jump pad | `player`, `pos` | audio, bot hearing |
| `WeaponSwitch` | a weapon switch starts | `player`, `param` = new weapon, `pos` | audio |
| `WeaponFire` | a shot is fired | `player`, `param` = weapon, `pos` = eye | audio, bot hearing, render (muzzle flash) |
| `Impact` | one trace of a shot ends, or a projectile ends | `player` = shooter, `param` = weapon, `pos` = start of the trace, `pos2` = end point, `other` = the player hit there. For a projectile `pos` equals `pos2` | render (tracer, sparks at `pos2` when no player was hit, explosion when the weapon has splash), audio (explosion) |
| `Damage` | a player loses health or shield | `player` = victim, `other` = attacker, `zone`, `amount`, `pos` | render (hit flash), ui (hit marker), audio (hit sound for the attacker), bots ("in a fight") |
| `Death` | a player dies | `player` = victim, `other` = killer (same slot = own splash), `param` = weapon, `zone` | ui (kill feed), audio, render (death burst at the victim's origin) |
| `SkillUse` | a skill is used | `player`, `param` = skill, `pos` = the user's origin, `pos2`: for `self` and `view` the origin of the user; for `aim_point` the point; for `aim_ally` the origin of the teammate; for `cone` the eye plus the view direction times `range` | audio, bot hearing, render (burst and beam effects) |
| `ZoneUnlock` | the zone unlocks | none | ui, audio |
| `MatchPhase` | the match phase changes, and on the first tick of every round | `param` = the phase | ui, audio, bots (round start) |

- `Damage.amount` is the damage after the reduction.
- Events are one-way notices. Dropping all of them MUST NOT change the simulation.
- The list holds at most `kMaxEvents` per tick. Extra events are dropped and counted in the log.
- The list is the class `EventList` in `sim/game_event.h`. Its `dropped()` gives the number of events that the last tick dropped.
- The first tick of every round, the first tick after `load` included, emits `MatchPhase` with the first phase of the round: `Freeze`, or `Playing` when `freezeTicks` is 0. For bots, that event is the round start (section 9, rule 8).
- Lasting things are state, not events. Projectile trails are drawn from `projectiles`, area volumes from `areas`, the tint of a timed effect from the player's effect fields, and the round-end banner from the result of the last round.
- A shot with several pellets emits one `WeaponFire` and one `Impact` per pellet. A penetrating shot emits one `Impact`, at the map hit, and one `Damage` per enemy.
- The events of the `Beam` kind are in PLAN 8.
- `Charge`: no event while it charges. The release of a full charge has the events of `Hitscan`.
- For a teleport, `pos` and `pos2` of `SkillUse` are the origins before and after it.

Changes from the first version: `Impact` replaces `Explosion` and the end point that `WeaponFire` carried. `Damage` and `Death` carry the zone in a field of its own. `Spawn` is gone: a round start is one `MatchPhase` event. The item events are gone. There is no reload event, because PLAN names no reload sound.

### 6.8 Bots (module `bots`)

```cpp
NavGraph buildNavGraph(const MapData&);                     // once, after the map loads

class BotTeam {                                             // what the bots of one team share
public:
    void reset(int team, int difficulty, uint64_t seed, int humanSlot);   // humanSlot -1 = no human in this team
    void update(const World&, const NavGraph&);             // once per tick, before the bots of the team think
    int  lane(int slot) const;                              // 0 to 2; -1: the escort, or not a bot of this team
    int  claim(int slot) const;                             // index of the claimed navigation node, -1 = none
    bool inFight(int slot) const;                           // any slot of the team, the human included
    int  escortSlot() const;                                // -1 = this team has no escort
};

class Bot {
public:
    void    reset(int slot, uint64_t seed);
    UserCmd think(const World&, const NavGraph&, BotTeam&); // once per tick, before World::tick
    std::span<const Belief> beliefs() const;
    BotGoal goal() const;
    int     stuckEvents() const;
};

class PathFollower {
public:
    void    reset(int slot, int humanSlot);
    UserCmd step(const World&, const NavGraph&, glm::vec3 destination, float yaw);
    UserCmd stand(const World&, const NavGraph&, float yaw); // in the place of step, for a player that stays where it is
    std::span<const glm::vec3> path() const;                // the waypoints still ahead
    int     stuckEvents() const;
};
```

- `seed` is the match seed. A `BotTeam` seeds its generator from the seed and the team; a `Bot` from the seed and its slot (PLAN 9).
- `difficulty` is 1–5 and belongs to the team. `app` gets it from the menu or the command line.
- A `BotTeam` holds the round plan, the claimed positions and the "in a fight" state of its members. `update` draws the plan at the start of each round (section 9, rule 8). `lane`, `claim`, `inFight` and `escortSlot` let tests read that data. A slot is in a fight for 2 s after it deals or takes damage (PLAN 9).
- A `Belief` holds an enemy's slot, the believed position, its age in ticks and whether the enemy was seen or heard. A `Belief` also holds whether the enemy was crouched when the bot last saw it. A `BotGoal` holds the goal kind and its target. Tests read both.
- `PathFollower::step` returns a command with only the movement part set: `forward`, `right`, jump and crouch, for a player that looks along `yaw`. It contains the avoidance and the stuck rule. Every `Bot` uses one; tests of bot movement drive it directly. `path()` shows the current path, so a test can see that a stuck event picked a new one.
- `PathFollower::stand` returns a command that only yields to the human. A caller calls `step` or `stand` once per tick, so the follower also sees a jump pad flight and a landing of a player that stands (decision 395). The next `step` searches again when the player has moved more than `kPathArriveDistance` on the ground since the last `step`.

`BotTeam` with its four accessors, the accessors of `Bot` and `PathFollower` are new in this version.

`Gunner` is the aiming stage. `bots/gunner.h` holds `Gunner`, `DifficultyRow`, `difficultyRow`, `drawAimError`, `drawHeadAim`, `viewToPoint` and `Footwork`. There are also `Bot::gunner`, `BotTeam::difficulty`, `BotTeam::laneTarget` and `moveCommand`, and `Match::botTeam`, `HeadlessResult` and `runHeadlessMatch` in `app/match.h`.

### 6.9 Characters, skills and weapons: the tables (module `sim`)

```cpp
std::span<const WeaponRow>    weaponTable();      // row 0 is the base weapon
std::span<const SkillRow>     skillTable();
std::span<const CharacterRow> characterTable();   // the roster
```

- A `WeaponRow` holds the columns of PLAN 8. A `SkillRow` and a `CharacterRow` hold the columns of PLAN 14.
- The tables are constants compiled into `sim`. No file is read at run time.
- An ID is the index of a row in its table, as `uint8_t`. `kNone` means no row. A slot whose character is `kNone` has the base weapon only and no skills: this is how matches run until T26, and it is the neutral value for tests.
- One table serves every module. `sim` reads the gameplay columns. `bots` reads `botRangeMin`, `botRangeMax`, `botTrigger`, `t1` and `t2`, and of the gameplay columns `category`, `delivery`, `range`, `spreadMove`, `zoomFov`, `magazine`, `projectileSpeed` and `splashRadius`. Presentation reads `codeName`, `effectKind` and `colour`. Presentation also reads `radius`. `bots` also reads `kind` and `gravity` of a weapon and `radius` of a skill. `render` also reads `kind` and `splashRadius` of a weapon and `effect` of a skill. `audio` also reads `splashRadius`. `bots` also reads `fireInterval` and `chargeTicks` of a weapon. A row holds plain data only: no OpenGL type, no file name. The look of a character or a weapon is not a column: `render` holds one look row for each character row and each weapon row, by ID, with the names of its model files (PLAN 10). A look row is a constant compiled into `render`, and no other module reads it.
- No character, skill or weapon has code of its own. Code exists per weapon kind, per delivery and per effect. A new character is new rows.

### 6.10 The draft (module `sim`)

```cpp
enum class DraftAction : uint8_t { Ban, Pick, Done };
struct DraftTurn { uint8_t team; DraftAction action; };    // team 0 = A, 1 = B

DraftState draftStart(uint64_t seed, int teamSize, int bansPerTeam);
DraftTurn  draftTurn(const DraftState&);
uint8_t    draftBotChoice(const DraftState&, std::span<const CharacterRow> roster);
std::optional<DraftState> draftApply(const DraftState&, std::span<const CharacterRow> roster,
                                     uint8_t character);   // empty: banned, taken or unknown
DraftState autoDraft(uint64_t seed, int teamSize, int bansPerTeam,
                     std::span<const CharacterRow> roster);
std::array<uint8_t, kMaxPlayers> draftCharacters(const DraftState&,
                                                 uint8_t humanCharacter);   // kNone = no human
```

- These are the six steps of PLAN 15. They are pure functions: equal arguments give equal results, and they read no clock, no global random function and no `World`.
- A `DraftState` holds the seed, the list of turns, the number of turns done, and the bans and picks of each team in pick order. It is a plain value with no pointers.
- `draftApply` is also empty for a finished draft. Turn k uses draw k + 1 of the generator of the seed; draw 0 is the coin.
- The roster is an argument, so a test can pass a small roster or other weights. The game passes `characterTable()`.
- The bot captain is `draftBotChoice`. It is not part of the `bots` module.
- `draftCharacters` needs a finished draft. It gives the character of each slot in the order of PLAN 15. `humanCharacter` is one of the picks of team A and goes to slot 0; the other picks of team A fill the next slots in pick order. The picks of team B fill slots 5–9 in pick order. A `humanCharacter` that is not a pick of team A acts like `kNone`. With `kNone`, the picks of team A fill slots 0–4 in pick order. An inactive slot gets `kNone`.
- `autoDraft` uses the small-roster rule of PLAN 15 when the roster is too small for a full draft: no bans, and each pick is a weighted random character. T26 builds it with that rule only, and T36 adds the full draft. With only one of `--chars-a` and `--chars-b`, `app` still runs `autoDraft` for both teams and uses the picks of the missing team.
- `app` runs the turns, and `ui` shows the state and collects the human's choices. When the draft is done, `app` copies the result of `draftCharacters` into `MatchConfig.characters`. Until T36 builds that function, `app` copies the picks of `autoDraft` in pick order.

The module and these signatures are this document's answer to PLAN 15.

### 6.11 The settings file (module `core`)

```cpp
// A table with nothing in it. It has the name of the table, such as "keys".
struct ConfigEmptyTable {
    bool operator==(const ConfigEmptyTable &) const = default;
};

// monostate: a value of a type that the game does not use, such as an array or a date.
using ConfigValue =
    std::variant<std::monostate, bool, int64_t, double, std::string, ConfigEmptyTable>;
// The value `jump` of the table `keys` has the name "keys.jump".
using ConfigValues = std::map<std::string, ConfigValue>;

enum class ConfigStatus : uint8_t { Ok, Missing, Broken };

struct ConfigFile {
    ConfigStatus status = ConfigStatus::Missing;
    std::string message; // why the file is Broken. Else empty
    ConfigValues values; // empty unless Ok
};

// `path` is UTF-8, as SDL returns it. Broken is also a file that cannot be read.
ConfigFile readConfig(const std::string &path);

// Writes a second file beside `path` and renames it, so a failed write leaves the old file as it
// was. Returns false on a failure. The part of a name before the first dot is its table. A
// monostate and an empty table are left out.
bool writeConfig(const std::string &path, const ConfigValues &values);
```

`app` owns the names, the ranges and the defaults of the settings. An empty table comes as a value with the name of the table, so that `app` can log it.

## 7. One frame, step by step

`app` runs this loop. The values are in PLAN 4.

1. **Input.** Poll SDL events. Add mouse movement to the view angles at once. Record which keys are held and latch every new press.
2. **Time.** Add the elapsed time to an accumulator kept in integer nanoseconds; while fast-forward is on, add four times the elapsed time. The number of due ticks is the accumulator divided by 8 ms, at most 10. Time beyond 10 ticks is dropped.
3. **For each due tick:**
   1. Build the `UserCmd` for slot 0 from the current view angles, the held keys and the latched presses. Clear the latches. In a run with no human, slot 0 belongs to a bot.
   2. Update both `BotTeam` objects. Then each bot fills its slot, in slot order: `cmds[i] = bot.think(world, nav, team)`. The bot sees the state and events of the previous tick.
   3. Copy `world.state()` into `previous`.
   4. Call `world.tick(cmds)`.
   5. Pass `world.events()` to `render`, `audio` and `ui`. This MUST happen before the next tick, which overwrites the list.
4. **Draw.** `alpha` is the accumulator remainder divided by 8 ms. `render` draws every position blended from `previous` to the current state by `alpha`. The camera sits on the view slot (below). `ui` draws on top. `audio` gets the listener position.
5. **Swap**, then wait for the frame limit.

**The view slot** is slot 0 while the human is alive.

- The camera of a living human uses the view angles from step 1 plus the `recoilOffset` of the current state, with no blending.
- While the human is dead, `app` chooses a living teammate as the view slot: first the escort bot, or the next living teammate in slot order when the escort is dead. Each new press of the fire key, and the death of the watched player, moves it to the next living teammate in slot order (PLAN 10). The camera uses that player's view angles plus its `recoilOffset`, blended like positions. With no living teammate the view slot does not change.
- The field of view is the `zoomFov` of the weapon in hand while the view slot is zoomed, and `app` scales the mouse sensitivity with it (PLAN 10). The zoom state itself is in `WorldState`. At `MatchEnd` the zoom is ignored.
- The jump key fast-forwards, and only while the human is dead. Fast-forward ends by itself when the round ends: when the phase becomes `RoundEnd`.

Why positions are blended but angles are not: blending hides the 8 ms steps at high frame rates and costs at most one tick of delay on positions. The player would feel the same delay on the mouse, so the camera angles skip it.

While the app is in a menu, in the draft or paused, step 3 does not run. Step 2 only counts the time that passes, for `--ticks`.

## 8. Simulation rules

1. **One way in.** The world changes only inside `World::tick`. There are two named exceptions: `setMoveTuning`, for the tuning panel, and `restoreState`, for tests and tools (section 6.5).
2. **Deterministic.** The same binary, map, config, seed and commands MUST give the same `hash`. To keep this true: no clock, no global random functions, no fast-math, no uninitialised memory, and players always handled in slot order. Results are not required to match between different builds or platforms.
3. **No allocation.** `World::tick` MUST NOT allocate heap memory. All storage is in `WorldState` and the event list.
4. **Ticks, not seconds.** Every duration is a count of ticks. `MatchConfig` fields and table rows give ticks directly. A value that PLAN gives in seconds is converted to ticks, rounding up.
5. **One generator.** All randomness in `World` comes from the PCG32 generator inside `WorldState`. The draft functions carry their own seed in `DraftState`.
6. **No exceptions** are thrown from `sim` or `bots`.
7. **No memory outside the state.** `World` keeps no cache and no history outside `WorldState` (section 6.5). Whatever one tick must remember for the next is a field of the state.

**Order inside `World::tick`**

1. Clear the event list. Advance the tick number, the phase timer and, in `Playing`, the round timer. Change the phase when its time is over: a duration of N ticks covers exactly N calls of `tick`, and the round timer is 1 on the first `Playing` tick (PLAN 8). A new round first resets everything that PLAN 8 lists under "Round start". The first tick of every round emits `MatchPhase` (section 6.7).
2. Count down the timers of every player and area: cooldowns, refire, switch, reload, zoom and timed effects. Apply heal over time. End the effects and areas whose time is over.
3. For each active living player, in slot order: use skills (PLAN 14); move, with the factors of the player's effects and against the other players (PLAN 6, 7); test jump pads; then switch, reload, zoom or fire (PLAN 8). Damage and knockback apply at once.
4. Move the projectiles and resolve their hits and their splash.
5. Update the zone: the unlock and the two counters. A counter can gain from the tick after the unlock tick.
6. Decide the round result, in the order of PLAN 8.

What each phase runs:

| Phase | Steps |
| --- | --- |
| `Freeze` | 1 and 2. Step 3 only stores the view angles |
| `Playing` | all |
| `RoundEnd` | 1 to 4. In step 2 heal over time is not applied: it stopped when the round ended. In step 3 players move, but fire and skills are ignored. No damage is applied. Players can switch, reload and zoom. |
| `MatchEnd` | 1 only |

With `solo`, the phase stays `Playing`, step 5 does nothing and step 6 never ends the round.

Known costs of slot order in step 3:

- If two players would kill each other with instant-hit weapons in the same tick, the lower slot fires first and survives. Team A holds the lower slots, so team A wins every such trade. PLAN 8 accepts this for v1, and T25 measures it.
- Players move in slot order, each against the current positions of the others, so the lower slot gets a contested spot.
- An area slows a player of a lower slot for one tick less.

Projectiles and splash are resolved in step 4 and can kill both teams in one tick. That is the draw of PLAN 8.

## 9. Bots

A bot is a function from what it has perceived to a `UserCmd`. It runs in four stages:

```
 WorldState, GameEvent[], MapData
              │
              ▼
   ┌─ perception ─┐   the only code that may read enemies from WorldState.
   │              │   Output: the bot's beliefs (enemies seen or heard, with their age).
   ├─ decisions ──┤   every 31 ticks: score the goals, pick one, test the skill triggers.
   ├─ navigation ─┤   the path follower: path over the NavGraph, avoidance, stuck rule.
   └─ aiming ─────┘   turn limits, aim error, weapon choice, bursts, reload, zoom.
                      skill use beside aiming.
              │
              ▼
           UserCmd
```

1. **Fair by structure.** Only perception reads an enemy from `WorldState` or calls `traceMove` and `traceShot`, and it applies the view, line-of-sight and hearing rules of PLAN 9. The other stages read the bot's beliefs. They may also read what every player knows: the bot's own player, its living teammates, and the match part of the state (phase, timers, score, zone). Avoidance tests the boxes of teammates only.
2. **Same powers as a human.** A bot acts only through its `UserCmd`: it presses the skill, reload, zoom and walk buttons like a player. Turn-speed limits apply to the angles it writes.
3. **Repeatable.** A bot MUST NOT read the clock or use global random functions. It counts ticks. The bot generators and the team generators are seeded from the match seed.
4. **Spread the cost.** Bots decide on different ticks (offset by slot), and one path search per decision gives the travel time to every target.
5. **Skill and weapon use is data.** One routine reads the trigger and the thresholds from the skill row, and the range from the weapon row (PLAN 9). There is no code per character.
6. **Team data, no commander.** A `BotTeam` holds what the bots of one team share. It gives no orders: each bot scores its own goals. The bots of a team think in slot order, so the claims are repeatable.
7. **Ownership.** `app` owns the `NavGraph`, the two `BotTeam` objects and the `Bot` objects. Bot memory is not part of `WorldState`, and `restoreState` does not touch it. Bots may allocate; the tick budget of PLAN 1 still includes their time.
8. **Round start.** The first tick of every round emits a `MatchPhase` event with the first phase of the round: `Freeze`, or `Playing` when `freezeTicks` is 0 (section 6.7). On that event every bot clears its beliefs and every `BotTeam` draws a new plan. So round 1 and a config with no freeze phase have a round start too.

## 10. Presentation

| Module | Gets | Does |
| --- | --- | --- |
| `render` | `MapData` once for each match; the tables; events after each tick; `previous`, current state, `alpha`, the view slot and the camera each frame; debug lines; the quality each frame | Builds brush meshes grouped by material at load. Loads the images of the texture sets and of the sky, and the model files of the look rows, at startup. Poses the character models from the state of each player, the tick number and `alpha`. Turns events into pooled particles. Draws the sky, the world with the zone, the characters in team colours, the weapon view and the effects. Offers 2D quads and text to `ui`. Writes screenshots |
| `audio` | the tables; events after each tick; listener position and direction each frame | Plays one sound per event at its position, chosen by weapon kind or effect kind, but at most one hit sound per tick. Does nothing when there is no sound device |
| `ui` | the tables; `MatchConfig`; events after each tick; current state and the view slot each frame; the `DraftState` in the draft; the previous state, `alpha` and the camera for the teammate markers, the slot of the human, and whether Tab is held; `MapData`, for the line of sight of the name tags | Draws the HUD, the scoreboards, the kill feed, the round banner, the menus and the draft screen through `render`'s 2D functions. Draws debug panels with Dear ImGui |

1. Presentation never changes the world and the simulation never calls presentation.
2. Anything presentation needs MUST be in `WorldState`, in a `GameEvent` or in a table row. If it is missing, add it there; do not add a way to ask the `World`.
3. Presentation never copies a formula. It calls the pure functions of `sim`: `currentSpread` for the crosshair gap, `hitVolumes` for the head part of a model.
4. The HUD and the camera show the view slot, which is not always slot 0 (section 7).
5. The world is Z-up (PLAN 5). `render` converts to OpenGL's axes in the view matrix and nowhere else.
6. OpenGL 4.1 has no debug callback. Debug builds call `glGetError` after every OpenGL call and treat an error as a failure. Each error is logged as a line that contains `GL error` (PLAN 2).

## 11. App

`app` owns the window, the OpenGL context, the settings, the `MapData`, the `MatchConfig`, the `DraftState`, the `World`, the `NavGraph`, the bot teams, the bots and the three presentation modules. It is a static library plus a thin `main.cpp`, so tests can link the loop logic and drive it with a fake clock.

**App states**

| State | Leaves to |
| --- | --- |
| Menu | Draft (start), Settings, the end of the program (quit) |
| Settings | the state it was opened from: Menu or Paused |
| Draft | Playing (done), Menu (back) |
| Playing | Paused (Esc), Results (the match ends) |
| Paused | Playing (resume), Settings, Menu (leave the match) |
| Results | Menu |

In the state `Results`: The world does not tick.

The match phases (`Freeze`, `Playing`, `RoundEnd`, `MatchEnd`) belong to `sim`. The app states belong to `app` and decide whether ticks run and which screen is drawn. The screens inside a state, and every move between screens, are the menu state model of PLAN 10: a function with no window. Until T38 adds the menu and the draft screen, the app starts in Playing with a match set by the command line (PLAN 11). From T38 on, any match flag still starts in Playing, and with no match flag the app starts in Menu. A benchmark starts in Playing.

**Starting a match.** `app` fills a `MatchConfig` from the menu or the command line, gets the characters from the draft, from `--chars-a` and `--chars-b`, or from `autoDraft`, loads the map, calls `World::load`, builds the `NavGraph` and resets the bot teams and the bots. In the game, slot 0 is the human and bots fill the other active slots. An error from `loadMap` or `World::load` is a startup failure (section 12).

**Run modes.** All four use the same `World` and the same bots. The flags are in PLAN 11.

| Mode | Loop | Purpose |
| --- | --- | --- |
| Game | section 7 | Playing. `--bots 0` sets `MatchConfig.solo`: the same loop with no bots. `--ticks N` ends the run after N ticks with exit code 0 |
| Headless | steps 3.2 to 3.4 of section 7, plus `isValid`, as fast as possible. Every active slot is a bot. When a match ends, the next one starts with the seed raised by 1 | Tests, CI matches, tick timing, the report of PLAN 11 |
| Benchmark | section 7 with a fixed seed, a fixed tick count and bots in every slot. The camera is on slot 0 and moves to the next living teammate when that bot dies. | Frame-time measurement (T40). Prints `frame_ms_p99` |
| Screenshot | one frame drawn off-screen at a given size | HUD layout checks (T15) |

## 12. Cross-cutting rules

- **Threads.** The game runs on one thread. miniaudio runs its own device thread; `audio` talks to it only through miniaudio's functions. There is no job system.
- **Time.** Only `app` reads the clock. `sim` and `bots` count ticks. The draft functions read no clock.
- **Seeds.** A match has one seed, from `--seed` or from the clock when the match starts. The world generator, the bot generators, the team generators and the auto-draft are all seeded from it.
- **Errors.** Loaders return an error value with a message: `loadMap`, `World::load`, and `loadImage` and `loadModel` of `render`. A missing or broken image or model is a startup failure. A startup failure (no OpenGL context, bad map, a map that does not fit the match) is logged, shown in a message box, and ends with a non-zero exit code. A headless run shows no message box. Assertions guard programmer errors in debug builds.
- **Logging.** `core` writes log lines to stderr and to a file in the settings folder. On a crash `core` appends one `[crash]` block to that file and exits with code 3 (decision 652). At the start `app` keeps the log of the run before as `<executable>.previous.log`.
- **Settings.** `core` reads and writes TOML. `app` owns the settings values. An invalid value falls back to its default with a log line. PLAN 10 lists the settings.
- **Files.** Assets load from the `assets` folder in the folder that `SDL_GetBasePath` returns: next to the executable, or `Contents/Resources` in the macOS app. Settings and logs go to `SDL_GetPrefPath`. Tests get the asset folder through a compile definition from CMake.
- **Names.** The display name, executable name, settings folder and version come from one CMake-generated header (PLAN 1).
- **Terms.** "Skill" is a character ability. The level of a bot is "difficulty" in every name in the code (PLAN 1).

## 13. Build and tests

| Target | Contains | Needs a window |
| --- | --- | --- |
| one library per module | `src/<module>/` | no |
| `project341` | `src/app/main.cpp` and every module | yes, except in headless mode |
| support library | `tests/support/`: the neutral `MatchConfig` helper, the shared fixture maps in `tests/support/maps/` and what else tests share | no |
| test program | `tests/` except `tests/acceptance/` and `tests/support/`, and every module | no |
| one acceptance test program per ticket | `tests/acceptance/<ticket>/`, the support library and every module | no |

Each acceptance folder builds its own program, so a test for code that does not exist yet breaks only that program (PLAN 11).

| Preset | Runs |
| --- | --- |
| `debug` | every test except the labels `slow` and `timing`; ASan and UBSan on |
| `release` | every test except the label `timing` |
| `timing` | the label `timing` only, in release, on the development Mac. CI never runs it |

| What | How it is tested |
| --- | --- |
| `core`, `map`, `sim`, `bots` | Unit tests on the public contracts. Whole matches through the headless loop, labelled `slow` |
| Rounds, weapons, skills | A fixture map with only the entities the test needs, the neutral `MatchConfig`, players placed through `restoreState`, results read from `state()` and `events()` |
| The test seam | `restoreState` then `tick` gives the same hash as the run the state came from. `tools/check_includes.py` fails on a call of `restoreState` under `src/` |
| Determinism | Two runs with equal input give equal hashes |
| No allocation in `tick` | The test program replaces global `operator new` with a counting version; the count MUST NOT change across ticks |
| The tables | Table-driven tests over every row: each skill row has a bot trigger, an effect kind, a colour and a sound; each model's head part equals the head box |
| The draft | The pure functions with fixed seeds and small rosters |
| Bots | Beliefs and goal read from `Bot`; lane, claim, escort and "in a fight" read from `BotTeam`; the path follower driven as a unit, with its path read back; whole matches for the rest |
| Main loop | Loop logic driven by a fake clock |
| HUD layout | A pure layout function checked at each target resolution |
| Other logic of `app`, `render`, `audio` and `ui` that a `[test]` check names | A function with no window, GPU or audio device, named in `plan.md`: interpolation (T08), effects from events (T14), the table from event to sound (T16), the view slot and fast-forward (T24), the model table (T29), and the area volumes, the skill particles and the name tags, and the projectiles, the clouds and the explosions (T32), the settings file, the key bindings and the zoom mode (T37), the menu state model (T38), quality to render passes, the shadow matrix and the light uniforms (T39), the report, the percentile and the exit code of a headless run (T23), the CSV and the report of a benchmark (T40) |
| Random draws | The spread sampler (T13) and the skill-use draw (T30) are functions that a test calls 10,000 times with a seed |
| Timing | Test programs labelled `timing`. The result is recorded in the ticket and never asserted in CI |
| `render`, `audio`, feel | Debug-build `glGetError` checks in a `--ticks` run, screenshots, and the owner's play checks at the gate tickets |
| Module borders | CMake links plus `tools/check_includes.py` |

The neutral `MatchConfig` switches off every rule that a test does not ask for: no freeze, the zone off, no round limit, skills off, one player per team (PLAN 11) and, from T26 on, no characters. All other fields keep their defaults, and a fixture map holds at least one spawn point per side. A test reads a `[tune]` value from its table row, from the default `MatchConfig` or from a named constant (PLAN 11). One smoke test per milestone runs the real map and the default config.

## 14. Decisions and reasons

| # | Decision | Reason | Price |
| --- | --- | --- | --- |
| 1 | Fixed 125 Hz simulation, separate from rendering | Movement depends on step size. A fixed step gives the same feel and the same test numbers at any frame rate | Positions are drawn up to 8 ms late; the camera angles are exempt |
| 2 | `UserCmd` is the only input | Humans, bots, tests and a future network all use one path | A bot cannot take shortcuts; everything it does must be expressible as input |
| 3 | `WorldState` is one flat, fixed-size struct | Copy for interpolation, hash for determinism, no allocation, a ready snapshot format | Hard limits: 10 players, 128 projectiles, 32 areas |
| 4 | Events flow one way | The simulation runs with no window, and presentation cannot change the outcome | Presentation cannot ask questions; what it needs must be in the state, an event or a table |
| 5 | One static library per module, plus an include check | The dependency rules are checked by a machine, not by review | A little more CMake and one script |
| 6 | Bots perceive through one gate | Fairness becomes a property of the structure and can be tested | Bots need their own memory of what they saw |
| 7 | The `.map` file is loaded directly; brushes are both the render and the collision geometry | No compile step, no extra tool, one map | No visibility culling; the frame target must hold without it |
| 8 | OpenGL 4.1 core | The newest version macOS offers, so one renderer serves both platforms | No debug callback, no compute shaders, and the API is deprecated on macOS |
| 9 | One thread | Determinism and simple code; the budgets allow it | No use of extra cores |
| 10 | Determinism only within one binary | Matching floating-point results across compilers is costly and nothing in v1 needs it | Lockstep networking across platforms is ruled out (section 15 uses a server instead) |
| 11 | Living players block each other (decision 70) | In a team game a body matters: it holds a door, and it lifts a teammate onto a ledge | Movement depends on slot order; bots need avoidance; overlap needs its own rules |
| 12 | Characters, skills and weapons are data rows; code exists only per kind, delivery and effect | 12 characters do not become 12 code paths. Bots and presentation read the same rows as the simulation | A design that the kinds cannot express needs new code and an owner answer |
| 13 | The tables are compiled in | No loader, no file errors, no allocation, and tests see the same data as the game | A tuning change needs a rebuild |
| 14 | The round rules live in `sim` | Headless matches and tests cover whole rounds and matches. `app` only draws what the phase says | `MatchConfig` and `WorldState` grow with every rule |
| 15 | `restoreState`, and no memory outside `WorldState` | A test reaches any situation in one step, with no long setup run | A second door into the world. A script keeps it shut under `src/` |
| 16 | The draft is pure functions outside `World` | It is tested with seeds and no window. The simulation accepts duplicates, so small rosters can play | `app` carries the draft state between turns |
| 17 | Bots share team data and have no commander (decision 79) | A team that spreads over the lanes and does not stack, with little code | No plan beyond the lane split; no shared enemy information |

## 15. Path to multiplayer

Nothing here is built in v1. It shows why the rules above exist.

- A server owns the `World` and calls `tick`. Clients send `UserCmd` and receive `WorldState` snapshots and events.
- `UserCmd` is already small and self-contained, and `WorldState` is already a flat snapshot.
- A client can predict its own movement by running the same movement code on its own commands.
- Presentation already works from state and events alone, so it does not care where they come from.
- Bots run on the server through the same `think` call.
- The draft functions need only the choices of each captain, so a server can run them too.

## 16. Choices outside the owner's answers

**Accepted with the first version of this document.** The review before T01 chose these, and the owner accepted them.

1. **`ui` may use `render`'s 2D drawing.** The plan's table gave `ui` no way to draw.
2. **`setMoveTuning` is a second way to change the world**, for the tuning panel only.
3. **Players are handled in slot order**, so the lower slot wins a same-tick trade (section 8).
4. **The 1 ms tick budget includes bot thinking** (section 9, rule 7).
5. **The sim never switches weapons by itself** (PLAN 8).

Two former choices are gone. "Players do not block each other" is replaced by decision 70. "Warmup allows movement only" has no subject: the freeze phase of decision 42 replaces the warmup.

**Decided by the owner for this version.** `restoreState` is the second named exception to rule 8.1, and the include check guards it (decision 100). The difficulty of each team stays outside `MatchConfig` (decision 118).

**Made in this version, approved in the review before T01.** These were the drafts D71–D78 of this document. Decision 153 approves them in the form the review left them in.

| ID | Section | Choice | Changed by decision |
| --- | --- | --- | --- |
| D71 | 6.1, 6.9 | The tables are constants compiled into `sim`. An ID is a row index; `kNone` = 255 means no row; a slot with no character has the base weapon only and no skills | – |
| D72 | 6.5 | `load` returns `LoadResult`. New: `config()`, `traceMove`, `traceShot`, `hitVolumes`, `currentSpread` | – |
| D73 | 6.1, 6.6 | A player's team is `teamOf(slot)`, not a field. State holds the result of the last round, the zone holder, the buttons of the last command and the footstep distance. "In a fight" is not state | – |
| D74 | 6.7 | `Impact` per trace and per projectile end; the zone as its own field; no `Spawn`, `Explosion` or reload event; `ZoneUnlock`; `MatchPhase` on the first tick of every round | 129 |
| D75 | 6.8 | `BotTeam` carries the difficulty, the plan, the claims and "in a fight", with four accessors. `PathFollower` is a public class that shows its path | 133, 134 |
| D76 | 6.10 | The draft is in `sim`, with six signatures and the roster as an argument | 139, 141 |
| D77 | 7 | The spectator camera blends the watched player's view angles | – |
| D78 | 8 | The tick order: timers, then per player skills, movement, weapon; then projectiles, zone, result. The phase table: in `Freeze` only the view angles apply, so reload, switch and zoom wait too | 129 |

**Made in this version, waiting for the owner.** Nothing. The T09 gate closed the last draft, D15 in PLAN, the layout of `arena01` (decision 232). No contract of this document depends on it.
