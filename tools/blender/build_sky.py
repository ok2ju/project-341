"""Builds the six images of the sky under assets/sky/ from one sky image of Poly Haven.

The script runs in Blender, on the development Mac only (PLAN 2, decision 673). CI never runs
it, and its results are committed. Usage, from the repository root:

    BLENDER="/Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup"
    $BLENDER --python-exit-code 1 --python tools/blender/build_sky.py

It takes no argument. It reads SOURCE from art/, turns it around the vertical axis until its sun
has the azimuth of `kSunDirection` in src/render/lighting.h, and writes one image for each face of
an OpenGL cube map. Run it again after a change of `kSunDirection`. docs/BUILDING.md has the
download of the source.

It prints how far the sun of the images is from `kSunDirection`. More than MAX_SUN_DEGREES is an
error, and then no file is written. Every error is one line `build_sky: <text>` and the exit code 1.
"""

import math
import pathlib
import re
import sys

import bpy
import numpy as np

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
SOURCE = ROOT / "art/polyhaven/cape_recife_beach/cape_recife_beach_4k.hdr"
LIGHTING = ROOT / "src/render/lighting.h"
TARGET = ROOT / "assets/sky"
SIZE = 1024  # texels per side (PLAN 10)
# The factor before the brightness curve. A plain clip to 8 bits makes sand and clouds as white as
# the sun. [tune]
EXPOSURE = 3.0
MAX_SUN_DEGREES = 10.0  # `kSkySunMaxDegrees` of src/render/sky.h
BRIGHTEST_SHARE = 0.001  # of all texels: the part that counts as the sun
LUMINANCE = np.array([0.2126, 0.7152, 0.0722])
USAGE = "usage: build_sky.py takes no argument"


class Failure(Exception):
    """An error that the script reports as one line."""


def sun_direction():
    """Returns `kSunDirection` of the renderer as a unit vector."""
    number = r"\s*(-?[0-9.]+)f\s*"
    matches = re.findall(
        rf"glm::vec3 kSunDirection\{{{number},{number},{number}\}}", LIGHTING.read_text("utf-8")
    )
    if len(matches) != 1:
        raise Failure(f"{LIGHTING}: {len(matches)} lines define kSunDirection, not 1")
    sun = np.array([float(value) for value in matches[0]])
    return sun / np.linalg.norm(sun)


def load_source():
    """Returns the linear colours of the source, the bottom row first."""
    if not SOURCE.is_file():
        raise Failure(f"{SOURCE}: no such file, see docs/BUILDING.md")
    image = bpy.data.images.load(str(SOURCE))
    image.colorspace_settings.name = "Non-Color"
    width, height = image.size
    if width == 0 or width != 2 * height:
        raise Failure(f"{SOURCE}: {width} x {height} is no image of a whole sky")
    pixels = np.empty(width * height * 4, np.float32)
    image.pixels.foreach_get(pixels)
    return pixels.reshape(height, width, 4)[:, :, :3]


def face_directions():
    """Returns the unit direction of each texel of each face, the top row first.

    The axes are those of the world, Z up. This is the face table of the OpenGL specification with
    the world direction as the lookup vector, so the renderer converts no axis.
    """
    middles = (np.arange(SIZE) + 0.5) / SIZE * 2 - 1
    a, b = np.meshgrid(middles, middles)  # a grows to the right, b grows downward
    one = np.ones_like(a)
    faces = {
        "px": (one, -b, -a),
        "nx": (-one, -b, a),
        "py": (a, one, b),
        "ny": (a, -one, -b),
        "pz": (a, -b, one),
        "nz": (-a, -b, -one),
    }
    for name, parts in faces.items():
        direction = np.stack(parts, -1)
        faces[name] = direction / np.linalg.norm(direction, axis=-1, keepdims=True)
    return faces


def sample(source, across, up):
    """Blends the four nearest texels. Both places are 0 to 1, and `across` wraps around."""
    height, width = source.shape[:2]
    x = across * width - 0.5
    y = np.clip(up * height - 0.5, 0, height - 1)
    left = np.floor(x).astype(int)
    low = np.floor(y).astype(int)
    right_share = (x - left)[..., None]
    high_share = (y - low)[..., None]
    right = (left + 1) % width
    left = left % width
    high = np.minimum(low + 1, height - 1)
    lower = source[low, left] * (1 - right_share) + source[low, right] * right_share
    upper = source[high, left] * (1 - right_share) + source[high, right] * right_share
    return lower * (1 - high_share) + upper * high_share


def to_bytes(colour):
    """Applies the brightness curve and the sRGB transfer function, then rounds to 8 bits."""
    linear = 1 - np.exp(-EXPOSURE * colour)
    srgb = np.where(
        linear <= 0.0031308, linear * 12.92, 1.055 * np.maximum(linear, 1e-9) ** (1 / 2.4) - 0.055
    )
    return np.floor(srgb * 255 + 0.5).astype(np.uint8)


def build_faces(source, sun, directions):
    """Returns the texels of each face, with the sun of the source at the azimuth of `sun`."""
    _, sun_column = np.unravel_index((source @ LUMINANCE).argmax(), source.shape[:2])
    sun_across = (sun_column + 0.5) / source.shape[1]
    sun_azimuth = math.atan2(sun[1], sun[0])
    faces = {}
    for name, direction in directions.items():
        azimuth = np.arctan2(direction[..., 1], direction[..., 0])
        # A step to the right in the source is a step from +Y toward +X, seen from inside. The
        # other sign would mirror the sky, and no test would find it.
        across = sun_across - (azimuth - sun_azimuth) / (2 * math.pi)
        up = np.arcsin(np.clip(direction[..., 2], -1, 1)) / math.pi + 0.5
        faces[name] = to_bytes(sample(source, across, up))
    return faces


def brightest_direction(faces, directions):
    """Returns the mean direction of the brightest texels, equal ones included."""
    brightness = np.concatenate([(faces[name] @ LUMINANCE).ravel() for name in faces])
    places = np.concatenate([directions[name].reshape(-1, 3) for name in faces])
    limit = np.sort(brightness)[-int(len(brightness) * BRIGHTEST_SHARE)]
    mean = places[brightness >= limit].mean(0)
    return mean / np.linalg.norm(mean)


def write_face(name, texels):
    image = bpy.data.images.new(name, SIZE, SIZE, alpha=False)
    image.colorspace_settings.name = "Non-Color"
    pixels = np.ones((SIZE, SIZE, 4), np.float32)
    pixels[:, :, :3] = texels[::-1] / 255.0  # Blender takes the bottom row first
    image.pixels.foreach_set(pixels.ravel())
    target = TARGET / f"{name}.png"
    image.file_format = "PNG"
    image.filepath_raw = str(target)
    image.save()
    print(f"build_sky: wrote {target.relative_to(ROOT).as_posix()}")


def main():
    try:
        if "--" in sys.argv and sys.argv[sys.argv.index("--") + 1 :]:
            raise Failure(USAGE)
        sun = sun_direction()
        directions = face_directions()
        faces = build_faces(load_source(), sun, directions)
        found = brightest_direction(faces, directions)
        height = math.degrees(math.asin(found[2]))
        degrees = math.degrees(math.acos(min(1.0, float(found @ sun))))
        print(
            f"build_sky: sun height {height:.1f} degrees, "
            f"{degrees:.1f} degrees from the sun direction"
        )
        if degrees > MAX_SUN_DEGREES:
            raise Failure(f"the sun is more than {MAX_SUN_DEGREES:.0f} degrees off")
        TARGET.mkdir(parents=True, exist_ok=True)
        for name, texels in faces.items():
            write_face(name, texels)
    except (Failure, RuntimeError, OSError, ValueError) as error:
        print(f"build_sky: {' '.join(str(error).split())}")
        sys.exit(1)


if __name__ == "__main__":
    main()
