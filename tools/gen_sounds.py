#!/usr/bin/env python3
"""Writes the sounds of the game (PLAN 10) as mono 16-bit 48 kHz WAV files.

    python3 tools/gen_sounds.py [output folder]

The default folder is assets/sounds. The file names are the rows of `soundTable` in
src/audio/sounds.cpp. Two runs give the same bytes. To change a sound, change its numbers here and
run the script again. Do not edit the files by hand.
"""

import math
import random
import struct
import sys
import wave
from pathlib import Path

RATE = 48000
SEED = 341
FADE_IN = 0.002  # seconds. Both fades keep a sound from starting or ending with a click
FADE_OUT = 0.01

# --- Building blocks. A sound is a list of samples. Frequencies are Hz and times are seconds. -----


def glide(start, end, position):
    """The value between `start` and `end` at `position` 0 to 1, in equal ratios."""
    return start * (end / start) ** position


def tone(seconds, start, end, overtone=0.0):
    """A sine that glides from `start` to `end`. `overtone` is the level of its second harmonic."""
    count = int(seconds * RATE)
    samples = []
    phase = 0.0
    for index in range(count):
        samples.append(math.sin(phase) + overtone * math.sin(2.0 * phase))
        phase += 2.0 * math.pi * glide(start, end, index / count) / RATE
    return samples


def noise(seconds, start, end):
    """White noise through a low-pass filter whose cutoff glides from `start` to `end`."""
    rng = random.Random(SEED)
    count = int(seconds * RATE)
    samples = []
    level = 0.0
    for index in range(count):
        cutoff = glide(start, end, index / count)
        level += (1.0 - math.exp(-2.0 * math.pi * cutoff / RATE)) * (rng.uniform(-1.0, 1.0) - level)
        samples.append(level)
    return samples


def decay(samples, time):
    """Fades `samples` out. After `time` seconds the level is 1/e."""
    return [sample * math.exp(-index / (time * RATE)) for index, sample in enumerate(samples)]


def scaled(samples, peak):
    """`samples` with `peak` as the largest level."""
    factor = peak / max(abs(sample) for sample in samples)
    return [sample * factor for sample in samples]


def mix(*layers):
    """The sum of `layers`, each a pair of a start time and samples."""
    starts = [int(start * RATE) for start, _ in layers]
    total = [0.0] * max(start + len(layer[1]) for start, layer in zip(starts, layers))
    for start, (_, samples) in zip(starts, layers):
        for index, sample in enumerate(samples):
            total[start + index] += sample
    return total


# --- The sounds, one function per family. ---------------------------------------------------------


def fire(pitch, cutoff, seconds):
    """A shot: a crack of noise over a tone that falls to `pitch`."""
    crack = scaled(decay(noise(seconds, cutoff, cutoff / 8.0), seconds / 6.0), 0.7)
    body = scaled(decay(tone(seconds, pitch * 3.0, pitch, 0.3), seconds / 5.0), 0.5)
    return mix((0.0, crack), (0.0, body))


def thud(start, end, cutoff, seconds):
    """A foot or a body on the floor: a low tone and dull noise."""
    body = scaled(decay(tone(seconds, start, end), seconds / 4.0), 0.6)
    scrape = scaled(decay(noise(seconds, cutoff, cutoff / 3.0), seconds / 6.0), 0.5)
    return mix((0.0, body), (0.0, scrape))


def rise(start, end, seconds):
    """A jump: a tone that rises, with a breath of air."""
    body = scaled(decay(tone(seconds, start, end, 0.2), seconds / 2.0), 0.6)
    air = scaled(decay(noise(seconds, 1200.0, 3000.0), seconds / 3.0), 0.2)
    return mix((0.0, body), (0.0, air))


def click(cutoff, pitch):
    """A metal part that snaps in place: a short crack and a high tone."""
    crack = scaled(decay(noise(0.06, cutoff, cutoff / 4.0), 0.01), 0.7)
    ring = scaled(decay(tone(0.06, pitch, pitch * 0.9, 0.5), 0.012), 0.3)
    return mix((0.0, crack), (0.0, ring))


def chime(notes, step, ring):
    """A signal: `notes` one after the other, `step` seconds apart. Each rings for `ring` seconds."""
    return mix(*((index * step, decay(tone(ring, note, note, 0.25), ring / 4.0))
                 for index, note in enumerate(notes)))


# The file name, the largest level and the samples. A sound that plays often is quiet.
SOUNDS = [
    ("jump", 0.25, rise(170.0, 280.0, 0.14)),
    ("land", 0.40, thud(130.0, 55.0, 900.0, 0.18)),
    ("footstep", 0.25, thud(120.0, 70.0, 1400.0, 0.09)),
    ("jump_pad", 0.45, rise(180.0, 760.0, 0.45)),
    # The old weapon goes away and the new one snaps in.
    ("weapon_switch", 0.30, mix((0.0, scaled(click(3500.0, 900.0), 0.6)),
                                (0.12, click(5500.0, 1300.0)))),
    # One fire sound per weapon kind, varied by pitch, filter and length.
    ("fire_hitscan", 0.60, fire(130.0, 7000.0, 0.22)),
    ("fire_penetrating", 0.65, fire(80.0, 9000.0, 0.45)),
    ("fire_projectile", 0.60, fire(60.0, 2500.0, 0.35)),
    ("fire_beam", 0.40, fire(330.0, 4000.0, 0.12)),
    ("fire_charge", 0.60, fire(210.0, 5000.0, 0.40)),
    # One effect sound per effect kind of the skills: a low swell, a whoosh, a rising ray and a bell.
    ("effect_area", 0.50, mix((0.0, scaled(decay(tone(0.7, 150.0, 75.0, 0.6), 0.3), 0.6)),
                              (0.0, scaled(decay(noise(0.7, 300.0, 1200.0), 0.25), 0.4)))),
    ("effect_burst", 0.50, mix((0.0, scaled(decay(noise(0.35, 5000.0, 500.0), 0.12), 0.7)),
                               (0.0, scaled(decay(tone(0.35, 420.0, 110.0), 0.1), 0.3)))),
    ("effect_beam", 0.40, mix((0.0, decay(tone(0.5, 440.0, 880.0, 0.3), 0.25)),
                              (0.0, scaled(decay(tone(0.5, 663.0, 1326.0), 0.2), 0.4)))),
    ("effect_tint", 0.40, chime([587.33, 880.0], 0.07, 0.5)),
    ("hit", 0.40, decay(tone(0.08, 1500.0, 1300.0, 0.4), 0.02)),
    ("death", 0.50, mix((0.0, decay(tone(0.5, 340.0, 80.0, 0.4), 0.2)),
                        (0.0, scaled(decay(noise(0.5, 1500.0, 200.0), 0.15), 0.4)))),
    # The hit of a weapon with splash: a deep boom under a long, dull rumble.
    ("explosion", 0.65, mix((0.0, scaled(decay(noise(0.8, 3500.0, 120.0), 0.2), 0.7)),
                            (0.0, scaled(decay(tone(0.8, 110.0, 35.0, 0.3), 0.22), 0.6)))),
    ("zone_unlock", 0.45, chime([523.25, 783.99, 1046.50], 0.14, 0.7)),
    ("round_start", 0.45, chime([440.0, 659.26], 0.16, 0.6)),
    ("round_end", 0.45, chime([659.26, 523.25, 440.0], 0.18, 0.8)),
]


def write(path, samples, peak):
    count = len(samples)
    values = []
    for index, sample in enumerate(scaled(samples, peak)):
        fade = min(1.0, index / (FADE_IN * RATE), (count - 1 - index) / (FADE_OUT * RATE))
        values.append(round(sample * fade * 32767.0))
    with wave.open(str(path), "wb") as file:
        file.setnchannels(1)
        file.setsampwidth(2)
        file.setframerate(RATE)
        file.writeframes(struct.pack(f"<{count}h", *values))


def main():
    if len(sys.argv) > 2:
        sys.exit(__doc__)
    default = Path(__file__).resolve().parent.parent / "assets" / "sounds"
    folder = Path(sys.argv[1]) if len(sys.argv) == 2 else default
    folder.mkdir(parents=True, exist_ok=True)
    for name, peak, samples in SOUNDS:
        write(folder / f"{name}.wav", samples, peak)


if __name__ == "__main__":
    main()
