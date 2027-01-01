"""Builds one model file under assets/models/ from one row of tools/blender/models.toml.

The script runs in Blender, on the development Mac only (PLAN 2, decision 673). CI never runs
it, and its results are committed. Usage, from the repository root:

    BLENDER="/Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup"
    $BLENDER --python-exit-code 1 --python tools/blender/export_glb.py -- <row>
    $BLENDER --python-exit-code 1 --python tools/blender/export_glb.py -- --list <file>
    $BLENDER --python-exit-code 1 --python tools/blender/export_glb.py -- --check <file>

<row> is a table name of models.toml. The script reads the source file of the row from art/,
scales it, names its materials, adds the nodes of the row, writes assets/models/<row>.glb and
prints `export_glb: wrote assets/models/<row>.glb`. A source with a skeleton needs the key `clips`:
body_clips.py then builds its clips. A source with no skeleton can have the key `colors`: each
material then gets one flat colour, and no image of the source goes into the file. It can also have
the key `cap`, the name of an output material: a flat face of this material then closes the open side
of a part that was fixed to another part. The game draws no back faces, so an open side is a hole.

--list reads a .glb or .gltf file under art/ or assets/ and prints what it holds: the nodes, the
positions of `muzzle` and `grip`, the triangles, the materials, the images, the bones, the clips
and the size. Positions and sizes are in Blender axes, Z up. The size of a model with bones is
that of its rest pose.

--check prints the lines of --list. It fails when the file has more triangles or bones than PLAN 10
allows, when a file `weapon_*` has no node `muzzle` or `grip`, or when a file `attach_*`, which is an
attachment of a character, holds an image.

Every error is one line `export_glb: <text>` and the exit code 1. A file of a downloaded pack is
not trusted: the script reads .glb and .gltf files only, and never a .blend file, which can
carry Python.
"""

import json
import math
import os.path
import pathlib
import re
import struct
import sys
import tomllib
import urllib.parse

import bmesh
import bpy
from mathutils import Matrix

sys.dont_write_bytecode = True
# Blender does not look for modules in the folder of the script.
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import body_clips  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
ART = ROOT / "art"
ASSETS = ROOT / "assets"
ROWS_FILE = pathlib.Path(__file__).resolve().parent / "models.toml"
EXTENSIONS = (".glb", ".gltf")
MARK_NODES = ("muzzle", "grip")
# PLAN 10, "Models": a model has at most 20,000 triangles [tune].
MAX_TRIANGLES = 20000
# kMaxBones of src/render/model_file.h.
MAX_BONES = 65
# In units. Corners nearer than this are one corner for the cap.
CAP_DISTANCE = 0.001
# No model comes near this value. A number of a row must be below it.
MAX_NUMBER = 1e6
ROW_KEYS = {"source", "scale", "nodes", "materials"}
# A source with no skeleton can have any of them.
PLAIN_KEYS = {"colors", "cap"}
# For a source with a skeleton, all of them.
SKIN_KEYS = {"turn", "offset", "colors", "clips"}
USAGE = "usage: export_glb.py -- <row> | --list <file> | --check <file>"


class Failure(Exception):
    """An error that the script reports as one line."""


def checked_file(path, folders):
    """Returns the resolved path of a model file, or refuses it.

    The file must be a .glb or .gltf file inside one of the folders. Every file that it refers to
    must exist inside its own folder.
    """
    if path.suffix.lower() not in EXTENSIONS:
        raise Failure(
            f"{path.name}: the extension `{path.suffix}` is not .glb or .gltf, "
            "and no other file type is read"
        )
    path = path.resolve()
    if not any(path.is_relative_to(folder.resolve()) for folder in folders):
        names = " or ".join(f"{folder.name}/" for folder in folders)
        raise Failure(f"{path}: the file is not under {names}")
    if not path.is_file():
        raise Failure(f"{path}: no such file")

    data = path.read_bytes()
    if path.suffix.lower() == ".glb":
        # A .glb file starts with 12 bytes of header, then the length and the type of the JSON
        # part, then the JSON part.
        try:
            magic, _, _, length, kind = struct.unpack_from("<4sIIII", data)
        except struct.error as error:
            raise Failure(f"{path}: no .glb header: {error}") from error
        if magic != b"glTF" or kind != 0x4E4F534A:
            raise Failure(f"{path}: no .glb header")
        data = data[20 : 20 + length]
    document = json.loads(data)
    if not isinstance(document, dict):
        raise Failure(f"{path}: the JSON part is no object")
    for key in ("buffers", "images"):
        entries = document.get(key, [])
        if not isinstance(entries, list) or not all(isinstance(entry, dict) for entry in entries):
            raise Failure(f"{path}: `{key}` is no list of objects")
        for entry in entries:
            if "uri" in entry:
                check_uri(path, entry["uri"])
            elif key == "images" and "bufferView" not in entry:
                # The importer skips such an image without an error.
                raise Failure(f"{path}: an image has no data")
    return path


def check_uri(path, uri):
    """Refuses a uri of the model file `path` that is no file inside the folder of the model."""
    if not isinstance(uri, str):
        raise Failure(f"{path}: a `uri` is no text")
    # The importer reads a `data:` uri without `;base64,` as a file path.
    if uri.startswith("data:") and ";base64," in uri:
        return
    # The same steps in the same order as `uri_to_path` of the importer, so that the check and
    # the importer mean one file: a backslash is a separator there.
    relative = os.path.normpath(urllib.parse.unquote(uri.replace("\\", "/")))
    target = (path.parent / relative).resolve()
    if urllib.parse.urlsplit(uri).scheme or not target.is_relative_to(path.parent):
        raise Failure(f"{path}: `{uri[:200]}` refers to a file outside the folder of the model")
    # The importer only logs a missing image, and the output would lose it.
    if not target.is_file():
        raise Failure(f"{path}: the file `{uri[:200]}` is missing")


def load_scene(path):
    """Empties the scene and imports one model file."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    # The importer turns seconds into frames with it, and the exporter turns them back.
    bpy.context.scene.render.fps = body_clips.FRAMES_PER_SECOND
    # Without `disable_bone_shape` the importer adds a mesh object for the look of the bones,
    # which would count as triangles and as size.
    bpy.ops.import_scene.gltf(
        filepath=str(path),
        import_shading="NORMALS",
        merge_vertices=False,
        import_unused_materials=False,
        disable_bone_shape=True,
    )
    # The importer gives an image that it cannot read the size 0, and the export drops it.
    broken = sorted(image.name for image in bpy.data.images if 0 in image.size)
    if broken:
        raise Failure(f"{path}: Blender cannot read the images {', '.join(broken)}")


def mesh_objects():
    return [item for item in bpy.data.objects if item.type == "MESH"]


def numbers(vector):
    return " ".join(f"{value:.4f}" for value in vector)


def scene_lines():
    """Returns the lines of --list for the scene, and the numbers of triangles and of bones."""
    names = sorted(item.name for item in bpy.data.objects)
    lines = [f"nodes {' '.join(names)}"]
    for name in MARK_NODES:
        if name in bpy.data.objects:
            lines.append(f"node {name} {numbers(bpy.data.objects[name].matrix_world.translation)}")

    triangles = 0
    corners = []
    for item in mesh_objects():
        item.data.calc_loop_triangles()
        triangles += len(item.data.loop_triangles)
        corners.extend(item.matrix_world @ vertex.co for vertex in item.data.vertices)
    lines.append(f"triangles {triangles}")

    lines.append(f"materials {' '.join(sorted(item.name for item in bpy.data.materials))}")
    lines.append(f"images {len(bpy.data.images)}")
    bones = sorted(bone.name for armature in bpy.data.armatures for bone in armature.bones)
    lines.append(f"bones {len(bones)}")
    lines.append(f"bone names {' '.join(bones)}")
    clips = sorted(item.name for item in bpy.data.actions)
    lines.append(f"clips {len(clips)}")
    lines.append(f"clip names {' '.join(clips)}")
    size = [
        max(corner[axis] for corner in corners) - min(corner[axis] for corner in corners)
        for axis in range(3)
    ] if corners else [0.0, 0.0, 0.0]
    lines.append(f"size {numbers(size)}")
    return lines, triangles, len(bones)


def list_file(name, is_check):
    load_scene(checked_file(pathlib.Path(name), (ART, ASSETS)))
    lines, triangles, bones = scene_lines()
    for line in lines:
        print(line.rstrip())
    if not is_check:
        return
    stem = pathlib.Path(name).name
    marks = MARK_NODES if stem.startswith("weapon_") else ()
    faults = [f"the node `{node}` is missing" for node in marks if node not in bpy.data.objects]
    if stem.startswith("attach_") and len(bpy.data.images) > 0:
        faults.append(f"an attachment has {len(bpy.data.images)} images")
    if triangles > MAX_TRIANGLES:
        faults.append(f"{triangles} triangles are more than {MAX_TRIANGLES}")
    if bones > MAX_BONES:
        faults.append(f"{bones} bones are more than {MAX_BONES}")
    if faults:
        raise Failure(f"{name}: {', '.join(faults)}")


def load_row(name):
    """Returns the row of models.toml with this name, or refuses it."""
    with ROWS_FILE.open("rb") as file:
        rows = tomllib.load(file)
    if not re.fullmatch(r"[a-z0-9_]+", name) or name not in rows:
        raise Failure(f"`{name}` is no row of {ROWS_FILE.relative_to(ROOT)}")
    row = rows[name]

    def is_number(value):
        # The limit also refuses `nan` and `inf`, which TOML has.
        is_real = isinstance(value, (int, float)) and not isinstance(value, bool)
        return is_real and abs(value) < MAX_NUMBER

    def is_place(value):
        return isinstance(value, list) and len(value) == 3 and all(is_number(v) for v in value)

    is_known = isinstance(row, dict) and (
        ROW_KEYS <= set(row) <= ROW_KEYS | PLAIN_KEYS or set(row) == ROW_KEYS | SKIN_KEYS
    )
    if not is_known:
        raise Failure(
            f"row `{name}`: the keys must be {', '.join(sorted(ROW_KEYS))}, with no skeleton "
            f"also `colors` or `cap`, and for a skeleton also {', '.join(sorted(SKIN_KEYS))}"
        )
    if not isinstance(row["source"], str):
        raise Failure(f"row `{name}`: `source` is no text")
    if not is_number(row["scale"]) or row["scale"] <= 0:
        raise Failure(f"row `{name}`: `scale` is no number above 0 and below {MAX_NUMBER:.0f}")
    nodes, materials = row["nodes"], row["materials"]
    if not isinstance(nodes, dict) or not all(is_place(place) for place in nodes.values()):
        raise Failure(
            f"row `{name}`: `nodes` must give [x, y, z] for each node name, "
            f"each below {MAX_NUMBER:.0f}"
        )
    if not isinstance(materials, dict) or not all(
        isinstance(value, str) and value for value in materials.values()
    ):
        raise Failure(f"row `{name}`: `materials` must give an output name for each source name")
    if len(set(materials.values())) != len(materials):
        raise Failure(f"row `{name}`: two materials have one output name")
    if "colors" in row:
        colors = row["colors"]
        if (
            not isinstance(colors, dict)
            or set(colors) != set(materials.values())
            or not all(is_place(color) for color in colors.values())
        ):
            raise Failure(f"row `{name}`: `colors` must give [r, g, b] for each output material")
    if "cap" in row and row["cap"] not in materials.values():
        raise Failure(f"row `{name}`: `cap` must be an output material")
    if "clips" in row:
        if not is_number(row["turn"]) or not is_place(row["offset"]):
            raise Failure(f"row `{name}`: `turn` must be a number and `offset` [x, y, z]")
        fault = body_clips.check_rows(row["clips"], is_number)
        if fault:
            raise Failure(f"row `{name}`: {fault}")
    return row


def set_colors(colors):
    """Gives each output material its linear base colour. It must have no image there."""
    for name, color in colors.items():
        nodes = bpy.data.materials[name].node_tree.nodes
        shaders = [node for node in nodes if node.type == "BSDF_PRINCIPLED"]
        if len(shaders) != 1 or shaders[0].inputs["Base Color"].is_linked:
            raise Failure(f"the material `{name}` of the source has no plain base colour")
        shaders[0].inputs["Base Color"].default_value = (*color, 1.0)


def remove_images():
    """Takes every image out of the materials: colour, normal, roughness and metallic."""
    for material in bpy.data.materials:
        nodes = material.node_tree.nodes
        for node in [node for node in nodes if node.type == "TEX_IMAGE"]:
            nodes.remove(node)
        # What stood between an image and the shader would give a fixed value without the image.
        for shader in [node for node in nodes if node.type == "BSDF_PRINCIPLED"]:
            for value in shader.inputs:
                for link in list(value.links):
                    material.node_tree.links.remove(link)


def scale_meshes(name, scale):
    # Scale about the origin, then move every transform into the mesh data. The nodes of the
    # output then hold no scale, no rotation and no offset.
    for item in bpy.data.objects:
        if item.parent is None:
            item.matrix_world = Matrix.Scale(scale, 4) @ item.matrix_world
    bpy.context.view_layer.update()
    placed = [(item, item.matrix_world.copy()) for item in mesh_objects()]
    for item, matrix in placed:
        # ponytail: a mirrored node would get wrong normals. No pack has one. Mirror the custom
        # normals here when a source needs it.
        if matrix.determinant() <= 0:
            raise Failure(f"row `{name}`: the node `{item.name}` is mirrored or flat")
        if item.data.users > 1:
            item.data = item.data.copy()
        item.data.transform(matrix)
    for item, _ in placed:
        item.parent = None
        item.matrix_world = Matrix.Identity(4)


def add_cap(name, material):
    """Closes the one open side of the part with a flat face of this material, in its own mesh."""
    joined = bmesh.new()
    for item in mesh_objects():
        joined.from_mesh(item.data)
    # The file has one vertex for each normal, so the faces share no edge before this.
    bmesh.ops.remove_doubles(joined, verts=joined.verts, dist=CAP_DISTANCE)
    edges = [edge for edge in joined.edges if edge.is_boundary]
    faces = bmesh.ops.holes_fill(joined, edges=edges, sides=0)["faces"]
    if len(faces) != 1 or any(edge.is_boundary for edge in joined.edges):
        raise Failure(f"row `{name}`: `cap` needs a part with one open side")
    face = faces[0]
    # An edge of two faces that look to the same side runs once in each direction.
    if not all(edge.is_contiguous for edge in face.edges):
        face.normal_flip()
    face.normal_update()
    corners = [vertex.co.copy() for vertex in face.verts]
    if any(abs((corner - corners[0]).dot(face.normal)) > CAP_DISTANCE for corner in corners):
        raise Failure(f"row `{name}`: the open side is not flat")
    joined.free()

    mesh = bpy.data.meshes.new("cap")
    mesh.from_pydata(corners, [], [range(len(corners))])
    mesh.materials.append(bpy.data.materials[material])
    bpy.context.scene.collection.objects.link(bpy.data.objects.new("cap", mesh))


def export_row(name):
    row = load_row(name)
    has_skin = "clips" in row
    load_scene(checked_file(ART / row["source"], (ART,)))

    others = [item for item in bpy.data.objects if item.type != "MESH"]
    if has_skin:
        if [item.type for item in others] != ["ARMATURE"] or len(mesh_objects()) != 1:
            raise Failure(f"row `{name}`: the source is not one skeleton with one mesh")
    elif others:
        names = ", ".join(sorted(f"{item.name} ({item.type})" for item in others))
        raise Failure(f"row `{name}`: the source has objects that are no mesh: {names}")
    taken = sorted(set(row["nodes"]) & {item.name for item in bpy.data.objects})
    if taken:
        raise Failure(f"row `{name}`: the source already has the nodes {', '.join(taken)}")

    # The row names every material of the source, and no other.
    found = {item.name for item in bpy.data.materials}
    if found != set(row["materials"]):
        raise Failure(
            f"row `{name}`: the source has the materials {', '.join(sorted(found)) or 'none'}, "
            f"the row names {', '.join(sorted(row['materials'])) or 'none'}"
        )
    # Two steps, so that a row can swap two names.
    renamed = [(bpy.data.materials[old], new) for old, new in row["materials"].items()]
    for number, (material, _) in enumerate(renamed):
        material.name = f"export_glb_{number}"
    for material, new in renamed:
        material.name = new

    if has_skin:
        set_colors(row["colors"])
        place = (
            Matrix.Translation(row["offset"])
            @ Matrix.Scale(row["scale"], 4)
            @ Matrix.Rotation(math.radians(row["turn"]), 4, "Z")
        )
        body_clips.build(others[0], mesh_objects()[0], row["clips"], place)
    else:
        if "colors" in row:
            remove_images()
            set_colors(row["colors"])
        scale_meshes(name, row["scale"])
        if "cap" in row:
            add_cap(name, row["cap"])

    # A row gives a node in the glTF axes and units of the source file: (x, y, z) there is
    # (x, -z, y) in the Z-up axes of Blender.
    for node, (x, y, z) in row["nodes"].items():
        empty = bpy.data.objects.new(node, None)
        empty.location = (x * row["scale"], -z * row["scale"], y * row["scale"])
        bpy.context.scene.collection.objects.link(empty)

    target = ASSETS / "models" / f"{name}.glb"
    target.parent.mkdir(parents=True, exist_ok=True)
    # Every option that the result depends on is set by name (Blender 5.3.1).
    bpy.ops.export_scene.gltf(
        filepath=str(target),
        check_existing=False,
        export_format="GLB",
        export_yup=True,
        export_apply=not has_skin,  # with a skeleton it would write the mesh in its pose
        use_selection=False,
        export_materials="EXPORT",
        export_normals=True,
        export_texcoords="colors" not in row,  # a row with colours has no image
        export_tangents=False,
        export_vertex_color="NONE",
        export_animations=has_skin,
        export_animation_mode="ACTIONS",
        export_force_sampling=True,
        export_optimize_animation_size=True,
        export_rest_position_armature=True,
        export_skins=has_skin,
        export_influence_nb=4,
        export_all_influences=False,
        export_morph=False,
        export_extras=False,
        export_cameras=False,
        export_lights=False,
        export_draco_mesh_compression_enable=False,
        export_meshopt_compression_enable=False,
        export_use_gltfpack=False,
        will_save_settings=False,
    )
    print(f"export_glb: wrote {target.relative_to(ROOT).as_posix()}")


def main():
    arguments = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    try:
        if len(arguments) == 2 and arguments[0] in ("--list", "--check"):
            list_file(arguments[1], arguments[0] == "--check")
        elif len(arguments) == 1 and not arguments[0].startswith("-"):
            export_row(arguments[0])
        else:
            raise Failure(USAGE)
    except (Failure, RuntimeError, OSError, ValueError) as error:
        print(f"export_glb: {' '.join(str(error).split())}")
        sys.exit(1)


if __name__ == "__main__":
    main()
