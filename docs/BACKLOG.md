# Backlog

Ideas outside the scope of the tickets. Nothing here is built until the owner makes it a ticket (`CLAUDE.md`, "Rules"). Add new items at the end.

- A debug overlay for bot beliefs and goals: it shows what each bot believes and which goal it follows. `app` asks `bots` for plain data and hands it to `render` or `ui` (ADR 5, rule 3). Decision 134 moved it here.
- The view of the human at a round start: `app` turns it to the angle of the new spawn point. Today it keeps the old angles, so after the side swap the human looks at the wall. The position belongs to the same item: the round start moves each living player inside one tick, and the drawing blends the last two states. So until the next tick the camera and the player boxes can stand part way across the map, also inside a wall. `Match::tick` can skip the blend on that tick. Decision 242 moved the view here, and the review of T10 added the position.
- A muzzle flash for `WeaponFire`. ADR 6.7 names `render` as a consumer of the event for it, but PLAN 10 and the ticket T14 do not list it. Decision 281 moved it here.
