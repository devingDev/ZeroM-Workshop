"""Mekanism's own machine loops (MIT, MekanismMod/sounds) as 22,050 Hz mono IMA ADPCM, four bits a sample.

python tools/mekanism_sounds.py [folder]   the optional folder gets each loop played twice as WAV, to hear the seam
Writes MekanismMod/src/loops.bin and loops.h. Needs ffmpeg. The order here is the order of the enum.
"""
import subprocess, sys, wave
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parent.parent / 'MekanismMod'
RATE = 22050
LOOPS = ('enrichment_chamber crusher energized_smelter metallurgic_infuser heat bio electrolytic_separator gas_burning '
         'fission_reactor geiger_slow purification_chamber chemical_injection_chamber chemical_dissolution_chamber '
         'chemical_washer chemical_crystallizer pressurized_reaction_chamber resistive_heater').split()
STEPS = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130,
         143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282,
         1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630,
         9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]
MOVE = (-1, -1, -1, -1, 2, 4, 6, 8)


LEVEL = 2900                    # every loop is brought to this loudness, the reactor is ten times louder than the rest in the original
TRIM = {'geiger_slow': 4.0}     # seconds, cut in a pause between two clicks


def step(code, pred, index):
    s = STEPS[index]
    d = (s >> 3) + (s if code & 4 else 0) + (s >> 1 if code & 2 else 0) + (s >> 2 if code & 1 else 0)
    return max(-32768, min(32767, pred - d if code & 8 else pred + d)), max(0, min(88, index + MOVE[code & 7]))


def encode(pcm, pred, index):
    codes, heard = [], []
    for v in pcm:
        s, d = STEPS[index], int(v) - pred
        code = 8 if d < 0 else 0
        d = abs(d)
        for bit, part in ((4, s), (2, s >> 1), (1, s >> 2)):
            if d >= part: code |= bit; d -= part
        pred, index = step(code, pred, index)
        codes.append(code); heard.append(pred)
    return codes, heard, pred, index


def load(name):
    """Three rounds through the resampler, the middle one kept: its ends fit together."""
    f = ROOT / 'sounds' / (name + '.ogg')
    def run(*a): return np.frombuffer(subprocess.run(['ffmpeg', '-v', 'error', *a, '-ac', '1', '-f', 's16le', '-'], capture_output=True, check=True).stdout, '<i2')
    own = run('-i', str(f), '-ar', '44100')
    n = len(own)
    three = subprocess.run(['ffmpeg', '-v', 'error', '-f', 's16le', '-ar', '44100', '-ac', '1', '-i', '-', '-ar', str(RATE), '-f', 's16le', '-'],
                           input=np.tile(own, 3).tobytes(), capture_output=True, check=True).stdout
    long = np.frombuffer(three, '<i2').astype(float)
    size = n // 2
    pcm = long[size:2 * size]
    if name in TRIM:
        want = int(TRIM[name] * RATE)
        calm = [np.abs(pcm[k:k + 400]).max() for k in range(want - 8000, want, 200)]
        pcm = pcm[:want - 8000 + 200 * int(np.argmin(calm)) + 200]
    gain = min(LEVEL / np.sqrt(np.mean(pcm ** 2)), 30000 / np.abs(pcm).max())
    return pcm * gain


def main():
    blob, rows, note = b'', [], []
    for name in LOOPS:
        pcm = load(name)
        if len(pcm) & 1: pcm = pcm[:-1]
        rms, peak = np.sqrt(np.mean(pcm ** 2)), np.abs(pcm).max()
        seam = abs(pcm[0] - pcm[-1]) / max(1, np.abs(np.diff(pcm)).max())
        _, _, pred, index = encode(pcm, 0, 0)             # the second round starts where the first one ended
        codes, heard, _, _ = encode(pcm, pred, index)
        error = np.sqrt(np.mean((np.array(heard) - pcm) ** 2))
        rows.append(f'    {{{len(blob)}, {len(codes)}, {pred}, {index}}},      // {name}, {len(codes) / RATE:.2f} s')
        blob += bytes(codes[i] | codes[i + 1] << 4 for i in range(0, len(codes), 2))
        note.append(f'{name:30} {len(codes) / RATE:5.2f} s  rms {rms:6.0f}  peak {peak:6.0f}  noise {20 * np.log10(error / rms):5.1f} dB  seam {seam:.2f}')
        if len(sys.argv) > 1:
            with wave.open(str(Path(sys.argv[1]) / (name + '.wav')), 'wb') as w:
                w.setparams((1, 2, RATE, 0, 'NONE', '')); w.writeframes(np.array(heard * 2, '<i2').tobytes())
    (ROOT / 'src/loops.bin').write_bytes(blob)
    names = ', '.join('LOOP_' + n.upper() for n in LOOPS)
    (ROOT / 'src/loops.h').write_text(f'''// Written by tools/mekanism_sounds.py. Mekanism's machine sounds, MIT, see MekanismMod/sounds/LICENSE.txt.
#pragma once
#include <stdint.h>
enum {{ {names}, NUM_LOOPS }};
enum {{ LOOP_RATE = {RATE}, LOOP_BYTES = {len(blob)} }};
struct LoopData {{ uint32_t offset, samples; int16_t start, index; }};     // bytes into loops.bin, two samples a byte, decoder at the start
static const LoopData LOOPS[NUM_LOOPS] = {{
''' + '\n'.join(rows) + '\n};\n', encoding='utf8', newline='\n')
    print('\n'.join(note)); print(len(blob), 'bytes')


if __name__ == '__main__': main()
