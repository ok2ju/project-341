#!/usr/bin/env python3
"""Writes the map arena01 and its rules file from the tables of PLAN 7.

    python3 tools/gen_arena01.py [output folder]

The default folder is assets/maps. The two files are arena01.map (TrenchBroom, Valve 220) and
arena01.rules.toml, which only the T18 test reads. The tables are checked before anything is
written. To change the layout, change PLAN 7 and the tables here, then run the script again. Do not
edit the two files by hand.
"""

import sys
from pathlib import Path

# --- The tables of PLAN 7. A box is (name, min, max, material). ----------------------------------

SHELL = [
    ("Floor", (-2064, -1552, -16), (2064, 1552, 0), "floor"),
    ("Ceiling", (-2064, -1552, 640), (2064, 1552, 656), "sky"),
    ("West wall", (-2064, -1552, 0), (-2048, 1552, 640), "wall"),
    ("East wall", (2048, -1552, 0), (2064, 1552, 640), "wall"),
    ("South wall", (-2048, -1552, 0), (2048, -1536, 640), "wall"),
    ("North wall", (-2048, 1536, 0), (2048, 1552, 640), "wall"),
]

FULL_HEIGHT = [
    (name, (x0, y0, 0), (x1, y1, 640), "wall")
    for name, x0, x1, y0, y1 in [
        ("West end wall, north", -2048, -1536, 384, 1536),
        ("West end wall, south", -2048, -1536, -1536, -384),
        ("West door wall, north", -1600, -1536, 160, 384),
        ("West door wall, south", -1600, -1536, -384, -160),
        ("West block", -1344, -768, -896, 896),
        ("East end wall, north", 1536, 2048, 384, 1536),
        ("East end wall, south", 1536, 2048, -1536, -384),
        ("East door wall, north", 1536, 1600, 160, 384),
        ("East door wall, south", 1536, 1600, -384, -160),
        ("East block", 768, 1344, -896, 896),
        ("North mid block", -576, 576, 448, 896),
        ("South mid block", -576, 576, -896, -448),
        ("North baffle A", -320, -192, 896, 1280),
        ("North baffle B", 192, 320, 1152, 1536),
        ("South baffle A", 192, 320, -1280, -896),
        ("South baffle B", -320, -192, -1536, -1152),
        ("Zone wall, north", -288, 128, 256, 288),
        ("Zone wall, east", 256, 288, -128, 288),
        ("Zone wall, south", -128, 288, -288, -256),
        ("Zone wall, west", -288, -256, -288, 128),
        ("Zone cover, east-west arm", -128, 128, -32, 32),
        ("Zone cover, north arm", -32, 32, 32, 128),
        ("Zone cover, south arm", -32, 32, -128, -32),
    ]
]

LOWER = [
    (name, (x0, y0, z0), (x1, y1, z1), "trim")
    for name, x0, x1, y0, y1, z0, z1 in [
        ("North catwalk", -1152, -320, 1408, 1536, 176, 192),
        ("South catwalk", 320, 1152, -1536, -1408, 176, 192),
        ("North shelf", -192, 192, 896, 1280, 304, 320),
        ("South shelf", -192, 192, -1088, -896, 176, 192),
        ("West boost block", -768, -640, -96, 96, 0, 96),
        ("East boost block", 640, 768, -96, 96, 0, 96),
        ("Crate, north lane west", -960, -896, 1088, 1216, 0, 40),
        ("Crate, north lane east", 896, 960, 1216, 1344, 0, 40),
        ("Crate, south lane west", -960, -896, -1344, -1216, 0, 40),
        ("Crate, south lane east", 896, 960, -1216, -1088, 0, 40),
    ]
]

# (name, X at height 0, X at full height, Y min, Y max, height)
RAMPS = [
    ("North ramp", -1536, -1152, 1408, 1536, 192),
    ("South ramp", 1536, 1152, -1536, -1408, 192),
]

# (origin, angle, side), in the order of the spawn index
SPAWNS = [((-1920, y, 24), 0, 0) for y in (0, 64, -64, 128, -128)] + [
    ((1920, y, 24), 180, 1) for y in (0, -64, 64, -128, 128)
]

ZONE = ("Zone", (-128, -128, 0), (128, 128, 128), "zone")
LANES = [(0, 1216, 0), (0, -1216, 0)]  # lane 0, lane 2
PAD = ("Jump pad", (-64, 1408, 0), (64, 1536, 8), "pad")
PAD_TARGET = (0, 1248, 392)

# (place, origin, colour, radius): the `light` entities. Each colour part is 0 to 255. [tune]
# The list is a night design of T39 (docs/tickets/T39-lighting-pass.md) until the owner approves it.
WARM = (255, 232, 200)
PALE = (255, 244, 232)
COOL = (216, 232, 255)
LIGHTS = [
    ("West spawn room", (-1824, 0, 256), WARM, 768),
    ("East spawn room", (1824, 0, 256), WARM, 768),
    ("West lobby, north", (-1440, 448, 224), WARM, 640),
    ("West lobby, south", (-1440, -448, 224), WARM, 640),
    ("East lobby, north", (1440, 448, 224), WARM, 640),
    ("East lobby, south", (1440, -448, 224), WARM, 640),
    ("Connector, north-west", (-672, 672, 224), PALE, 512),
    ("Connector, north-east", (672, 672, 224), PALE, 512),
    ("Connector, south-west", (-672, -672, 224), PALE, 512),
    ("Connector, south-east", (672, -672, 224), PALE, 512),
    ("Zone room, north-east", (160, 160, 192), COOL, 448),
    ("Zone room, north-west", (-160, 160, 192), COOL, 448),
    ("Zone room, south-west", (-160, -160, 192), COOL, 448),
    ("Zone room, south-east", (160, -160, 192), COOL, 448),
]
MAX_LIGHTS = 16  # kMaxLights of src/map/map.h
INTERIOR = ((-2048, -1536, 0), (2048, 1536, 640))  # the space inside the shell

# --- The rules file: what the measured rules of PLAN 7 need and the map does not hold. -----------

SPAWN_ROOMS = [
    (0, (-2048, -384, 0), (-1600, 384, 640)),
    (1, (1600, -384, 0), (2048, 384, 640)),
]
ZONE_DOORS = [(192, 272, 0), (272, -192, 0), (-192, -272, 0), (-272, 192, 0)]

# (name, a, b): one segment on the floor across each main route, from wall to wall.
ROUTES = [
    ("west spawn door", (-1568, -160, 0), (-1568, 160, 0)),
    ("east spawn door", (1568, -160, 0), (1568, 160, 0)),
    ("west lobby", (-1536, 272, 0), (-1344, 272, 0)),
    ("east lobby", (1344, -272, 0), (1536, -272, 0)),
    ("north lane, west", (-800, 896, 0), (-800, 1536, 0)),
    ("north lane, east", (800, 896, 0), (800, 1536, 0)),
    ("south lane, west", (-800, -1536, 0), (-800, -896, 0)),
    ("south lane, east", (800, -1536, 0), (800, -896, 0)),
    ("north baffle A", (-256, 1280, 0), (-256, 1536, 0)),
    ("north baffle B", (256, 896, 0), (256, 1152, 0)),
    ("north lane, between the baffles", (-192, 1216, 0), (192, 1216, 0)),
    ("south baffle A", (256, -1536, 0), (256, -1280, 0)),
    ("south baffle B", (-256, -1152, 0), (-256, -896, 0)),
    ("south lane, between the baffles", (-192, -1216, 0), (192, -1216, 0)),
    ("north-west connector", (-768, 672, 0), (-576, 672, 0)),
    ("north-east connector", (576, 672, 0), (768, 672, 0)),
    ("south-west connector", (-768, -672, 0), (-576, -672, 0)),
    ("south-east connector", (576, -672, 0), (768, -672, 0)),
    ("zone door, north", (128, 272, 0), (256, 272, 0)),
    ("zone door, east", (272, -256, 0), (272, -128, 0)),
    ("zone door, south", (-256, -272, 0), (-128, -272, 0)),
    ("zone door, west", (-272, 128, 0), (-272, 256, 0)),
]

COURT_X = 768  # half the size of the court
COURT_Y = 448
SPAWN_DOOR = (-160, 160)  # the Y range of the one opening of each spawn room
MIN_ROUTE_GAP = 128
PLAYER_HEIGHT = 56  # a box that starts above this does not stand in the way on the floor


# --- The checks ----------------------------------------------------------------------------------


def half_turn(lo, hi):
    """The box after a half turn about the centre of the map."""
    return (-hi[0], -hi[1], lo[2]), (-lo[0], -lo[1], hi[2])


def check_half_turn():
    # The shelves and the jump pad differ between north and south by design.
    boxes = {(lo, hi) for name, lo, hi, _ in FULL_HEIGHT + LOWER if "shelf" not in name}
    for lo, hi in boxes:
        assert half_turn(lo, hi) in boxes, f"no half turn partner: {lo} {hi}"
    ramps = {ramp[1:] for ramp in RAMPS}
    for low_x, high_x, y0, y1, height in ramps:
        assert (-low_x, -high_x, -y1, -y0, height) in ramps, "a ramp has no half turn partner"
    rooms = {side: (lo, hi) for side, lo, hi in SPAWN_ROOMS}
    assert half_turn(*rooms[0]) == rooms[1], "the spawn rooms differ"
    west, east = ([(o, a) for o, a, side in SPAWNS if side == s] for s in (0, 1))
    turned = [((-x, -y, z), angle + 180) for (x, y, z), angle in west]
    assert turned == east, "the spawn points differ"


def check_court():
    """Decision 111: the court has no way in from the spawn rooms."""
    boxes = {name: (lo, hi) for name, lo, hi, _ in FULL_HEIGHT}
    for name, edge in (("West block", 1), ("East block", 0)):
        box = boxes[name]
        assert abs(box[edge][0]) == COURT_X, f"{name} is not the side of the court"
        assert box[0][1] <= -COURT_Y and box[1][1] >= COURT_Y, f"{name} leaves the court open"


def ramp_boxes():
    return [((min(a, b), y0, 0), (max(a, b), y1, height)) for _, a, b, y0, y1, height in RAMPS]


def openings(spans, first, last):
    """The parts of the range first to last that no span covers."""
    result = []
    for lo, hi in sorted(spans):
        if lo > first:
            result.append((first, min(lo, last)))
        first = max(first, hi)
        if first >= last:
            return result
    return result + [(first, last)]


def check_spawn_rooms():
    """Each room is empty, and walls close its four sides except for the door to the lobby."""
    walls = [(lo, hi) for _, lo, hi, _ in SHELL + FULL_HEIGHT]
    solids = walls + [(lo, hi) for _, lo, hi, _ in LOWER] + ramp_boxes()
    for side, room_lo, room_hi in SPAWN_ROOMS:
        for lo, hi in solids:
            inside = all(lo[i] < room_hi[i] and hi[i] > room_lo[i] for i in range(3))
            assert not inside, f"spawn room {side}: a solid is in the room: {lo} {hi}"
        for axis, across in ((0, 1), (1, 0)):
            standing = [w for w in walls if w[0][2] < room_hi[2] and w[1][2] > room_lo[2]]
            before = [(lo[across], hi[across]) for lo, hi in standing if hi[axis] == room_lo[axis]]
            behind = [(lo[across], hi[across]) for lo, hi in standing if lo[axis] == room_hi[axis]]
            for is_high, spans in enumerate((before, behind)):
                # The door is in the side toward the centre: high X in the west, low X in the east.
                door = [SPAWN_DOOR] if axis == 0 and is_high != side else []
                found = openings(spans, room_lo[across], room_hi[across])
                assert found == door, f"spawn room {side}: openings {found}, not {door}"


def check_routes():
    solids = [(lo, hi) for _, lo, hi, _ in SHELL + FULL_HEIGHT + LOWER if 0 <= lo[2] < PLAYER_HEIGHT]
    solids += ramp_boxes()
    for name, a, b in ROUTES:
        along = 0 if a[1] == b[1] else 1
        across = 1 - along
        assert a[across] == b[across] and a[along] < b[along], f"{name}: not along an axis"
        beside = [s for s in solids if s[0][across] < a[across] < s[1][across]]
        assert any(hi[along] == a[along] for _, hi in beside), f"{name}: no wall at {a}"
        assert any(lo[along] == b[along] for lo, _ in beside), f"{name}: no wall at {b}"
        for lo, hi in beside:
            assert hi[along] <= a[along] or lo[along] >= b[along], f"{name}: a solid is in the way"
        assert b[along] - a[along] >= MIN_ROUTE_GAP, f"{name}: too narrow"
    middles = {tuple((p + q) // 2 for p, q in zip(a, b)) for _, a, b in ROUTES}
    assert set(ZONE_DOORS) <= middles, "a zone door point is not the middle of a route"


def check_lights():
    """Each light is in open space inside the shell, and each side of the map has the same lights."""
    assert len(LIGHTS) <= MAX_LIGHTS, f"more than {MAX_LIGHTS} lights"
    solids = [(lo, hi) for _, lo, hi, _ in SHELL + FULL_HEIGHT + LOWER]
    for name, origin, color, radius in LIGHTS:
        assert radius > 0, f"{name}: no radius"
        assert all(0 <= part <= 255 for part in color), f"{name}: a colour part is not 0 to 255"
        lo, hi = INTERIOR
        assert all(lo[i] < origin[i] < hi[i] for i in range(3)), f"{name}: outside the map"
        for lo, hi in solids:
            inside = all(lo[i] <= origin[i] <= hi[i] for i in range(3))
            assert not inside, f"{name}: inside the solid {lo} {hi}"
    # A list and not a set: a light that stands twice on one side needs two partners.
    rows = sorted(light[1:] for light in LIGHTS)
    turned = sorted(((-x, -y, z), color, radius) for (x, y, z), color, radius in rows)
    assert rows == turned, "the lights of the two sides differ"


# --- The .map text -------------------------------------------------------------------------------


def face(p1, p2, p3, material, axis):
    """One face line. The normal cross(p3 - p1, p2 - p1) points out of the brush."""
    u = "[ 0 1 0 0 ]" if axis == 0 else "[ 1 0 0 0 ]"
    v = "[ 0 -1 0 0 ]" if axis == 2 else "[ 0 0 -1 0 ]"
    points = " ".join("( {} {} {} )".format(*p) for p in (p1, p2, p3))
    return f"{points} {material} {u} {v} 0 1 1"


def brush(name, faces):
    return [f"// {name}", "{", *faces, "}"]


def box(name, lo, hi, material):
    (x0, y0, z0), (x1, y1, z1) = lo, hi
    return brush(name, [
        face((x0, y0, z0), (x0, y1, z0), (x0, y0, z1), material, 0),
        face((x1, y1, z1), (x1, y1, z0), (x1, y0, z1), material, 0),
        face((x0, y0, z0), (x0, y0, z1), (x1, y0, z0), material, 1),
        face((x1, y1, z1), (x0, y1, z1), (x1, y1, z0), material, 1),
        face((x0, y0, z0), (x1, y0, z0), (x0, y1, z0), material, 2),
        face((x1, y1, z1), (x1, y0, z1), (x0, y1, z1), material, 2),
    ])


def ramp(name, low_x, high_x, y0, y1, height, material="trim"):
    faces = [
        ((low_x, y0, 0), (high_x, y0, 0), (low_x, y1, 0), 2),  # bottom
        ((high_x, y0, 0), (high_x, y0, height), (high_x, y1, 0), 0),  # high end
        ((low_x, y0, 0), (high_x, y0, height), (high_x, y0, 0), 1),  # south
        ((low_x, y1, 0), (high_x, y1, 0), (high_x, y1, height), 1),  # north
        ((low_x, y0, 0), (low_x, y1, 0), (high_x, y0, height), 2),  # slope
    ]
    # A ramp that rises toward -X is the mirror image, which turns each face around.
    if high_x < low_x:
        faces = [(p1, p3, p2, axis) for p1, p2, p3, axis in faces]
    return brush(name, [face(p1, p2, p3, material, axis) for p1, p2, p3, axis in faces])


def entity(classname, keys=(), brushes=()):
    lines = ["{", f'"classname" "{classname}"']
    lines += [f'"{key}" "{value}"' for key, value in keys]
    return lines + [line for part in brushes for line in part] + ["}"]


def numbers(values):
    return " ".join(str(value) for value in values)


def map_text():
    world = [box(*part) for part in SHELL + FULL_HEIGHT + LOWER] + [ramp(*part) for part in RAMPS]
    lines = ["// Game: Generic", "// Format: Valve"]
    lines += entity("worldspawn", [("mapversion", "220")], world)
    for origin, angle, side in SPAWNS:
        lines += entity("spawn", [("origin", numbers(origin)), ("angle", angle), ("side", side)])
    lines += entity("zone", brushes=[box(*ZONE)])
    for origin in LANES:
        lines += entity("lane", [("origin", numbers(origin))])
    lines += entity("trigger_push", [("target", "pad_north")], [box(*PAD)])
    lines += entity(
        "target_position", [("origin", numbers(PAD_TARGET)), ("targetname", "pad_north")]
    )
    for _, origin, color, radius in LIGHTS:
        lines += entity(
            "light", [("origin", numbers(origin)), ("color", numbers(color)), ("radius", radius)]
        )
    return "\n".join(lines) + "\n"


def rules_text():
    lines = ["# Written by tools/gen_arena01.py. Only the T18 test reads this file."]
    for side, lo, hi in SPAWN_ROOMS:
        lines += ["", "[[spawn_room]]", f"side = {side}", f"min = {list(lo)}", f"max = {list(hi)}"]
    for point in ZONE_DOORS:
        lines += ["", "[[zone_door]]", f"point = {list(point)}"]
    for name, a, b in ROUTES:
        gap = max(b[0] - a[0], b[1] - a[1])
        lines += ["", "[[route]]", f'name = "{name}"', f"a = {list(a)}", f"b = {list(b)}"]
        lines += [f"gap = {gap}"]
    return "\n".join(lines) + "\n"


def main():
    default = Path(__file__).resolve().parent.parent / "assets" / "maps"
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else default
    check_half_turn()
    check_court()
    check_spawn_rooms()
    check_routes()
    check_lights()
    folder.mkdir(parents=True, exist_ok=True)
    for name, text in (("arena01.map", map_text()), ("arena01.rules.toml", rules_text())):
        with open(folder / name, "w", encoding="ascii", newline="\n") as file:
            file.write(text)


if __name__ == "__main__":
    main()
