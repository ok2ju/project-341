"""Builds the clips of a body model. export_glb.py imports this file, and it runs in Blender only.

The model is a mesh on a skeleton that looks along -Y and stands on Z = 0, in source units. A clip of
the output is a clip of the source with the changes that its row in models.toml names. The script
reads the matrices of all bones at each frame, changes them, moves the skeleton and the mesh to the
axes and units of the game, and writes the matrices as the keys of a new clip.

The keys of a clip row, all but `source` optional. Lengths are in source units, angles in degrees:

    source                the clip of the source
    hips                  turns the legs to the left, and the spine back to the front
    side, back, up        moves the hips. The feet stay where they are
    straight, neck        turns the spine up, and the head down again
    reverse               true: plays the clip backwards
    base                  with the next three keys: a hold pose. The arms of the first frame of
                          `source` on the body of the first frame of `base`
    right_hand, left_hand [x, y, z], where the hands go
    left_roll             turns the left hand around Y
"""

import math

import bpy
from mathutils import Matrix, Vector

FRAMES_PER_SECOND = 30  # of the clips of the source
NUMBER_KEYS = {"hips", "side", "back", "up", "straight", "neck"}
HOLD_KEYS = {"base", "right_hand", "left_hand", "left_roll"}
# The bones that bend the spine, and the share of each in `straight`.
SPINE = {"spine_01": 0.4, "spine_02": 0.3, "spine_03": 0.3}
# The bones that the changes of a clip move.
SIDE_BONES = ("clavicle", "upperarm", "lowerarm", "hand", "thigh", "calf", "foot")
NEEDED_BONES = (
    "pelvis",
    *SPINE,
    "neck_01",
    *(f"{bone}_{side}" for bone in SIDE_BONES for side in "lr"),
)
# A limb never stretches to its full length, so that the knee and the elbow keep their direction.
FULL_REACH = 0.999
# Where an elbow goes in the hold pose, from its place in the source: outwards and down.
ELBOW_OUT = 0.05
ELBOW_DOWN = 0.25


def check_rows(clips, is_number):
    """Returns the fault of the value of `clips` in models.toml, or None."""
    if not isinstance(clips, dict) or not clips:
        return "`clips` must be a table with one row for each clip"
    for name, row in clips.items():
        if not isinstance(row, dict) or not isinstance(row.get("source"), str):
            return f"the clip `{name}` has no text `source`"
        is_hold = "base" in row
        allowed = HOLD_KEYS if is_hold else NUMBER_KEYS | {"reverse"}
        unknown = sorted(set(row) - allowed - {"source"})
        if unknown:
            return f"the clip `{name}` has the unknown keys {', '.join(unknown)}"
        if is_hold:
            hands = [row.get("right_hand"), row.get("left_hand")]
            if (
                not isinstance(row["base"], str)
                or not is_number(row.get("left_roll"))
                or not all(
                    isinstance(hand, list) and len(hand) == 3 and all(is_number(v) for v in hand)
                    for hand in hands
                )
            ):
                return f"the clip `{name}` needs {', '.join(sorted(HOLD_KEYS))}"
        elif not all(is_number(row[key]) for key in NUMBER_KEYS & set(row)) or not isinstance(
            row.get("reverse", False), bool
        ):
            return f"the clip `{name}` has a value of the wrong type"
    return None


class Pose:
    """The matrices of all bones in the axes of the skeleton. A change of a bone moves its children."""

    def __init__(self, skeleton, matrices):
        self.skeleton = skeleton
        self.matrices = {name: matrix.copy() for name, matrix in matrices.items()}

    def place(self, bone):
        return self.matrices[bone].translation.copy()

    def change(self, bone, matrix):
        top = self.skeleton.data.bones[bone]
        for item in [top, *top.children_recursive]:
            self.matrices[item.name] = matrix @ self.matrices[item.name]

    def shift(self, bone, way):
        self.change(bone, Matrix.Translation(way))

    def turn(self, bone, axis, degrees, center=None):
        center = self.place(bone) if center is None else center
        turn = Matrix.Rotation(math.radians(degrees), 4, axis)
        self.change(bone, Matrix.Translation(center) @ turn @ Matrix.Translation(-center))

    def aim(self, bone, start, end):
        """Turns a bone so that the point `start` of it comes to lie in the direction of `end`."""
        center = self.place(bone)
        turn = (start - center).rotation_difference(end - center).to_matrix().to_4x4()
        self.change(bone, Matrix.Translation(center) @ turn @ Matrix.Translation(-center))

    def reach(self, upper, lower, last, target, middle):
        """Bends a limb so that the bone `last` is at `target`. `last` keeps its own turn.

        The bone `lower` goes towards the point `middle`.
        """
        kept = self.matrices[last].to_3x3().to_4x4()
        start = self.place(upper)
        first = (self.place(lower) - start).length
        second = (self.place(last) - self.place(lower)).length
        way = target - start
        distance = min(way.length, (first + second) * FULL_REACH)
        way = way.normalized()
        pole = middle - start
        pole = (pole - way * pole.dot(way)).normalized()
        along = (first * first - second * second + distance * distance) / (2 * distance)
        aside = math.sqrt(max(0.0, first * first - along * along))
        self.aim(upper, self.place(lower), start + way * along + pole * aside)
        self.aim(lower, self.place(last), start + way * distance)
        kept.translation = self.place(last)
        self.change(last, kept @ self.matrices[last].inverted())


def read_clip(skeleton, name):
    """Returns the matrices of all bones at each frame of a clip of the source."""
    action = bpy.data.actions.get(name)
    if action is None or not action.slots:
        raise ValueError(f"the source has no clip `{name}`")
    skeleton.animation_data.action = action
    skeleton.animation_data.action_slot = action.slots[0]
    first, last = (round(frame) for frame in action.frame_range)
    frames = []
    for frame in range(first, last + 1):
        bpy.context.scene.frame_set(frame)
        bpy.context.view_layer.update()
        frames.append({bone.name: bone.matrix.copy() for bone in skeleton.pose.bones})
    return frames


def turn_hips(pose, degrees):
    pose.turn("pelvis", "Z", degrees, Vector((0, 0, 0)))
    for bone in SPINE:
        pose.turn(bone, "Z", -degrees / len(SPINE))


def move_body(pose, row):
    """Moves the hips and turns the spine. The legs bend so that the feet stay."""
    feet = {side: pose.place(f"foot_{side}") for side in "lr"}
    knees = {side: pose.place(f"calf_{side}") for side in "lr"}
    pose.shift("pelvis", Vector((row.get("side", 0), row.get("back", 0), row.get("up", 0))))
    for bone, share in SPINE.items():
        pose.turn(bone, "X", -row.get("straight", 0) * share)
    pose.turn("neck_01", "X", row.get("neck", 0))
    for side in "lr":
        pose.reach(f"thigh_{side}", f"calf_{side}", f"foot_{side}", feet[side], knees[side])


def changed_clip(skeleton, row):
    frames = []
    for matrices in read_clip(skeleton, row["source"]):
        pose = Pose(skeleton, matrices)
        if "hips" in row:
            turn_hips(pose, row["hips"])
        if set(row) & (NUMBER_KEYS - {"hips"}):
            move_body(pose, row)
        frames.append(pose.matrices)
    return frames[::-1] if row.get("reverse", False) else frames


def hold_clip(skeleton, row):
    """Returns one frame: the arms of `source` on the body of `base`, with the hands moved."""
    arms = read_clip(skeleton, row["source"])[0]
    body = read_clip(skeleton, row["base"])[0]
    pose = Pose(skeleton, body)
    chest = body["spine_03"] @ arms["spine_03"].inverted()
    for side in "lr":
        top = skeleton.data.bones[f"clavicle_{side}"]
        for bone in [top, *top.children_recursive]:
            pose.matrices[bone.name] = arms[bone.name].copy()
        # The arm keeps its turn, and the shoulder goes to its place on this chest.
        shoulder = (chest @ arms[top.name]).translation
        pose.shift(top.name, shoulder - pose.place(top.name))
    elbows = {
        side: pose.place(f"lowerarm_{side}") + Vector((out, 0, -ELBOW_DOWN))
        for side, out in (("l", ELBOW_OUT), ("r", -ELBOW_OUT))
    }
    pose.turn("hand_l", "Y", row["left_roll"])
    for side, hand in (("r", row["right_hand"]), ("l", row["left_hand"])):
        pose.reach(
            f"upperarm_{side}", f"lowerarm_{side}", f"hand_{side}", Vector(hand), elbows[side]
        )
    return [pose.matrices]


def write_clip(skeleton, name, frames, place):
    """Writes the matrices of the source as the clip `name` of the moved skeleton."""
    action = bpy.data.actions.new(name)
    skeleton.animation_data.action = action
    turn = place.to_3x3().normalized()
    last = {}
    for frame, matrices in enumerate(frames):
        moved = {}
        for bone, matrix in matrices.items():
            moved[bone] = (turn @ matrix.to_3x3()).normalized().to_4x4()
            moved[bone].translation = place @ matrix.translation
        for bone in skeleton.pose.bones:
            rest, local = bone.bone.matrix_local, moved[bone.name]
            if bone.parent is not None:
                rest = bone.parent.bone.matrix_local.inverted() @ rest
                local = moved[bone.parent.name].inverted() @ local
            change = rest.inverted() @ local
            rotation = change.to_quaternion()
            # A quaternion and its negative are one turn. The shorter way has no jump.
            if bone.name in last and rotation.dot(last[bone.name]) < 0:
                rotation.negate()
            last[bone.name] = rotation
            bone.rotation_mode = "QUATERNION"
            bone.location = change.translation
            bone.rotation_quaternion = rotation
            bone.scale = (1, 1, 1)
            bone.keyframe_insert("location", frame=frame)
            bone.keyframe_insert("rotation_quaternion", frame=frame)


def build(skeleton, mesh, clips, place):
    """Replaces the clips of the scene by the rows `clips` and moves the model by `place`."""
    for item in (skeleton, mesh):
        if item.matrix_world != Matrix.Identity(4):
            raise ValueError(f"the node `{item.name}` of the source has a transform")
    missing = [bone for bone in NEEDED_BONES if bone not in skeleton.data.bones]
    if missing:
        raise ValueError(f"the skeleton of the source has no bone {', '.join(missing)}")
    skeleton.animation_data_create()
    for track in list(skeleton.animation_data.nla_tracks):
        skeleton.animation_data.nla_tracks.remove(track)
    built = {
        name: (hold_clip if "base" in row else changed_clip)(skeleton, row)
        for name, row in clips.items()
    }
    for action in list(bpy.data.actions):
        bpy.data.actions.remove(action)
    skeleton.data.transform(place)
    mesh.data.transform(place)
    bpy.context.view_layer.update()
    for name, frames in built.items():
        write_clip(skeleton, name, frames, place)
