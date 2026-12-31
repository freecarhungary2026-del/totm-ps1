#!/usr/bin/env python3
"""Generate src/audio_data.c: original iOS WAVs encoded as PSX SPU ADPCM.

The music stream already in src/audio_data.c is preserved.  Each effect is
trimmed, resampled, peak-normalised, encoded in 28-sample blocks, and given a
loop-end flag on its final block so the SPU stops instead of reading into the
next clip in sound RAM.
"""
import argparse
import re
from fractions import Fraction
from pathlib import Path

import numpy as np
from scipy.io import wavfile
from scipy.signal import resample_poly

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src" / "audio_data.c"
DEFAULT_AUDIO = Path("/home/freecarhungary2026/totm_re/ipa/Payload/FromCore.app/Audio")

AUDIO_START = 0x1010
SPU_RAM = 0x80000
MUSIC_RATE = 22050
MUSIC_LEN = 352800

COEFS = ((0, 0), (60, 0), (115, -52), (98, -55), (122, -60))


CLIPS = [
    ("button", "Button_2.wav", 22050, 3052),
    ("popup", "PopUp.wav", 22050, 1988),
    ("jump", "Jump_3.wav", 22050, 1876),
    ("dot", "Coin_3.wav", 22050, 1876),
    ("coin", "Coin_1.wav", 22050, 3276),
    ("shield", "Shield.wav", 22050, 40040),
    ("power_off", "Power_up_off.wav", 22050, 11956),
    ("freeze", "Freeze_1.wav", 22050, 30716),
    ("death", "Death.wav", 22050, 45332),
    ("revive", "Revive_2.wav", 22050, 20692),
    ("tick", "Wheel.wav", 22050, 1652),
    ("land", "Landing.wav", 22050, 2772),
    ("spike_attack", "Spikesinwalls_attack.wav", 22050, 7560),
    ("spike_off", "Spikesinwalls_on_off.wav", 22050, 8064),
    ("magnet", "Magnet.wav", 16000, 14400),
    ("addict", "Coin_addict.wav", 16000, 19200),
    ("upgrade", "Upgrade.wav", 16000, 6400),
    ("unlock", "Unlock.wav", 16000, 17920),
    ("wheel_start", "Wheel_start.wav", 16000, 7200),
    ("wheel_stop", "Wheel_stop.wav", 16000, 42560),
    ("start", "Start.wav", 22050, 105840),
    ("bat", "Bat_2.wav", 22050, 11025),
    ("cannon", "Cannon.wav", 22050, 11025),
    ("fish_attack", "Hedgehogfish_attack.wav", 22050, 37800),
    ("fish_off", "Hedgehogfish_off.wav", 22050, 37800),
    ("monkey_in", "Monkey_in.wav", 22050, 21263),
    ("monkey_out", "Monkey_out.wav", 22050, 21263),
    ("monkey_rock", "Monkey_stone_drop.wav", 22050, 23625),
    ("snake_move", "Snake_move.wav", 22050, 23625),
    ("snake_prestart", "Snake_prestart.wav", 22050, 61425),
    ("snake_start", "Snake_start.wav", 22050, 28350),
    ("platform", "Platform.wav", 22050, 11025),
    ("trampolin", "Tramplin.wav", 22050, 9450),
    ("zone", "New_zone.wav", 16000, 41600),
    ("zone_landing", "New_zone_landing.wav", 16000, 32000),
]


TABLE = [
    ("MOVE", "button"),
    ("OK", "button"),
    ("POPUP", "popup"),
    ("JUMP", "jump"),
    ("DOT", "dot"),
    ("COIN", "coin"),
    ("SHIELD", "shield"),
    ("FREEZE", "freeze"),
    ("MAGNET", "magnet"),
    ("ADDICT", "addict"),
    ("POWER_OFF", "power_off"),
    ("DEATH", "death"),
    ("REVIVE", "revive"),
    ("TICK", "tick"),
    ("LAND", "land"),
    ("SPIKE_ATTACK", "spike_attack"),
    ("SPIKE_OFF", "spike_off"),
    ("UPGRADE", "upgrade"),
    ("UNLOCK", "unlock"),
    ("WHEEL_START", "wheel_start"),
    ("WHEEL_STOP", "wheel_stop"),
    ("ZONE", "zone"),
    ("ZONE_LAND", "zone_landing"),
    ("START", "start"),
    ("BAT", "bat"),
    ("CANNON", "cannon"),
    ("FISH_ATTACK", "fish_attack"),
    ("FISH_OFF", "fish_off"),
    ("MONKEY_IN", "monkey_in"),
    ("MONKEY_OUT", "monkey_out"),
    ("MONKEY_ROCK", "monkey_rock"),
    ("SNAKE_MOVE", "snake_move"),
    ("SNAKE_PRESTART", "snake_prestart"),
    ("SNAKE_START", "snake_start"),
    ("PLATFORM", "platform"),
    ("TRAMPOLIN", "trampolin"),
]

RUN_CLIPS = ["zone", "zone_landing", "start", "bat", "cannon", "fish_attack", "fish_off",
             "monkey_in", "monkey_out", "monkey_rock", "snake_move", "snake_prestart",
             "snake_start", "platform", "trampolin"]


def read_wav(path: Path):
    sr, data = wavfile.read(path)
    if np.issubdtype(data.dtype, np.floating):
        x = data.astype(np.float64) * 32767.0
    elif data.dtype == np.int32:
        x = data.astype(np.float64) / 65536.0
    elif data.dtype == np.uint8:
        x = (data.astype(np.float64) - 128.0) * 256.0
    else:
        x = data.astype(np.float64)
    if x.ndim > 1:
        x = x.mean(axis=1)
    return sr, x


def prepare(path: Path, rate: int, samples: int):
    sr, x = read_wav(path)
    ratio = Fraction(rate, sr)
    x = resample_poly(x, ratio.numerator, ratio.denominator)
    if len(x) < samples:
        raise ValueError(f"{path.name}: need {samples} samples at {rate} Hz, source has {len(x)}")
    x = x[:samples].copy()
    fade = min(int(rate * 0.003), len(x) // 10)
    if fade > 1:
        x[-fade:] *= np.linspace(1.0, 0.0, fade)
    peak = float(np.max(np.abs(x)))
    if peak > 0:
        x *= 30000.0 / peak
    x = np.clip(np.rint(x), -32768, 32767).astype(np.int64)
    return x


def encode_block(target, s1, s2):
    best = None
    for filt, (f0, f1) in enumerate(COEFS):
        for shift in range(13):
            step = 1 << (12 - shift)
            a, b = s1, s2
            nibbles = []
            error = 0
            for value in target:
                value = int(value)
                pred = (a * f0 + b * f1 + 32) >> 6
                residual = value - pred
                if residual >= 0:
                    nibble = (residual + step // 2) // step
                else:
                    nibble = -((-residual + step // 2) // step)
                if nibble > 7:
                    nibble = 7
                elif nibble < -8:
                    nibble = -8
                decoded = pred + nibble * step
                if decoded > 32767:
                    decoded = 32767
                elif decoded < -32768:
                    decoded = -32768
                nibbles.append(nibble & 15)
                diff = value - decoded
                error += diff * diff
                b, a = a, decoded
            candidate = (error, filt, shift, nibbles, a, b)
            if best is None or candidate[:3] < best[:3]:
                best = candidate
    error, filt, shift, nibbles, s1, s2 = best
    header = (filt << 4) | shift
    payload = bytes(nibbles[i] | (nibbles[i + 1] << 4) for i in range(0, 28, 2))
    return bytes((header, 0)) + payload, s1, s2


def encode(samples):
    pad = (-len(samples)) % 28
    if pad:
        samples = np.concatenate([samples, np.zeros(pad, dtype=samples.dtype)])
    blocks = len(samples) // 28
    data = bytearray()
    s1 = s2 = 0
    for block in range(blocks):
        raw, s1, s2 = encode_block(samples[block * 28:(block + 1) * 28], s1, s2)
        data.extend(raw)
    data[-15] = 1
    return bytes(data), blocks * 16


def array_bytes(data: bytes):
    out = []
    for i in range(0, len(data), 16):
        out.append("  " + ",".join(f"0x{b:02x}" for b in data[i:i + 16]) + ",")
    return "\n".join(out)


def align64(n: int) -> int:
    return (n + 63) & ~63


def extract_music():
    text = SRC.read_text()
    match = re.search(r"const uint8_t audio_music\[\].*?=\s*\{(.*?)\};", text, re.S)
    if not match:
        raise RuntimeError(f"cannot find audio_music in {SRC}")
    data = bytes(int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{2})", match.group(1)))
    if len(data) < MUSIC_LEN or len(data) % 64:
        raise RuntimeError(f"unexpected music array size {len(data)}")
    return data


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--audio-dir", type=Path, default=DEFAULT_AUDIO)
    args = ap.parse_args()

    music = extract_music()
    encoded = {}
    for name, filename, rate, samples in CLIPS:
        pcm = prepare(args.audio_dir / filename, rate, samples)
        data, length = encode(pcm)
        encoded[name] = (filename, rate, length, data.ljust(align64(length), b"\0"))
        print(f"{name:12} {filename:22} {samples:6} samples @ {rate:5} Hz -> {length:6} bytes")

    unique_names = [name for name, _, _, _ in CLIPS]
    resident = [name for name in unique_names if name not in RUN_CLIPS]
    run_cap = align64(MUSIC_LEN)
    run_need = sum(align64(encoded[name][2]) for name in RUN_CLIPS)
    if run_need > run_cap:
        raise SystemExit(f"run bank overflow: {run_need} > {run_cap}")
    used = AUDIO_START + run_cap + 64
    for name in resident:
        used += align64(encoded[name][2])
    free = SPU_RAM - used
    if free < 0:
        raise SystemExit(f"sound RAM overflow: {-free} bytes")
    print(f"sound RAM: {used} bytes used, {free} bytes free")
    print(f"run bank: {run_need} bytes used, {run_cap - run_need} bytes free (music shares these addresses)")

    lines = [
        '#include "audio.h"',
        "",
        f"const uint32_t audio_music_rate = {MUSIC_RATE};",
        f"const uint32_t audio_music_len = {MUSIC_LEN};",
        "const uint8_t audio_music[] __attribute__((aligned(4))) = {",
        array_bytes(music),
        "};",
        "",
    ]
    for name, _, rate, _ in CLIPS:
        filename, _, length, data = encoded[name]
        lines += [
            f"const uint32_t audio_sfx_{name}_len = {length};",
            f"const uint8_t audio_sfx_{name}[] __attribute__((aligned(4))) = {{",
            array_bytes(data),
            "};",
            "",
        ]
    lines.append("const AudioClip audio_sfx_table[] = {")
    for _, clip in TABLE:
        _, rate, length, _ = encoded[clip]
        lines.append(f"  {{audio_sfx_{clip}, audio_sfx_{clip}_len, {rate}}},")
    lines.append("};")
    lines.append(f"const uint32_t audio_sfx_count = {len(TABLE)};")
    lines.append("")
    SRC.write_text("\n".join(lines))
    print(f"wrote {SRC}")


if __name__ == "__main__":
    main()
