#!/usr/bin/env python3
"""KISpec tests for demo-512KB: size, original music, every shot, hands, and the real exe.

usage: test_demo.py [test name ...]     needs numpy, and ffmpeg with libopenmpt and ddagrab
"""
import ctypes
import os
import shutil
import struct
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from ctypes import wintypes
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parent.parent
EXE, HARNESS = ROOT / 'build' / 'sota512.exe', ROOT / 'build' / 'test_harness.exe'     # own copies: the demo may be running
RATE, MAIN_AT = 44100, 25.0
W, H = 320, 180
user32 = ctypes.WinDLL('user32')


def harness(*args):
    run = subprocess.run([str(HARNESS), *map(str, args)], capture_output=True, timeout=120)
    assert run.returncode == 0 and b'GL error' not in run.stderr, run.stderr.decode(errors='replace')
    return run.stdout


def frames(*times):
    raw = harness('frames', W, H, W, *times)
    return np.frombuffer(raw, 'u1').reshape(len(times), H, W, 3)[:, ::-1].astype(int)


def smooth(x, n=16):
    """Low-pass and thin out: compares notes, not how each player filters the treble."""
    x = np.convolve(x[:len(x) // n * n].reshape(-1, n).mean(1), np.hanning(9) / 4, 'same')
    return x - x.mean()


def match(a, b, slack):
    """Best correlation of b inside a, and at which shift (a is longer than b by 2 * slack)."""
    scores = [np.dot(a[i:i + len(b)], b) / (np.linalg.norm(a[i:i + len(b)]) * np.linalg.norm(b) + 1e-9) for i in range(2 * slack)]
    return max(scores), int(np.argmax(scores)) - slack


# ---- helpers and data ----

def test_music_is_the_original():
    """Both modules, note by note, against libopenmpt; never clipped."""
    ours = np.frombuffer(harness('audio'), '<i2').reshape(-1, 2)
    assert np.abs(ours.astype(int)).max() < 32767, 'clipped'
    ours = ours.astype(float).mean(1)
    for module, start, spots in ('state_loader.mod', 0, (3, 9)), ('condom_corruption.mod', MAIN_AT, (10, 60, 110, 160, 195)):
        raw = subprocess.run(['ffmpeg', '-nostdin', '-v', 'error', '-i', str(ROOT / 'assets' / module), '-ac', '1', '-ar', str(RATE),
                              '-f', 's16le', '-'], capture_output=True, check=True).stdout
        theirs = np.frombuffer(raw, '<i2').astype(float)
        for t in spots:
            slack, n = 200, 2 * RATE // 16                 # libopenmpt rounds every tick to whole samples: it drifts 55 ms
            a = smooth(ours[int((start + t) * RATE) - slack * 16:][:(n + 2 * slack) * 16 + 256])
            b = smooth(theirs[int(t * RATE):][:n * 16 + 256])
            score, shift = match(a, b[:n], slack)
            assert score > .85, f'{module} at {t} s: correlation {score:.2f}'
            assert abs(shift) * 16 / RATE < .065, f'{module} at {t} s: {shift * 16 / RATE * 1000:.0f} ms off'


def test_every_shot_draws_and_moves():
    cuts = [line.split() for line in harness('shots').decode().splitlines()]
    starts = [float(c[0]) for c in cuts]
    assert len({c[1] for c in cuts}) == 16, 'a scene of the script is never shown'     # 15 and the end
    picked = {}
    for (t, scene, variant), end in zip(cuts, starts[1:]):      # the longest shot of each variant
        t = float(t)
        if end - t > picked.get((scene, variant), (0, 0))[1]: picked[scene, variant] = (t, end - t)
    keys = [k for k in picked if k[0] != 'title.glsl']           # titles start and end in black
    shots = frames(*[round(picked[k][0] + picked[k][1] * .45 + dt, 3) for k in keys for dt in (0, .15)])
    for k, a, b in zip(keys, shots[::2], shots[1::2]):
        assert 4 < a.mean() < 250, f'{k}: mean brightness {a.mean():.0f}'
        assert a.std() > 8, f'{k}: flat picture'
        assert np.abs(a - b).mean() > .4, f'{k} does not move'


def test_a_picture_depends_only_on_its_time():
    """No scene may show leftovers of the one before: drawn in another order, every shot is the same picture."""
    cuts = [float(line.split()[0]) for line in harness('shots').decode().splitlines()]
    times = [round((a + b) / 2, 3) for a, b in zip(cuts, cuts[1:])]
    there, back = frames(*times), frames(*times[::-1])[::-1]
    changed = [t for t, a, b in zip(times, there, back) if np.abs(a - b).max() > 3]
    assert not changed, f'different at {changed}'


def test_the_hand_opens_into_five_fingers():
    """In the first seconds a fist opens: afterwards some row of the picture crosses four fingers, and the thumb is out."""
    fist, hand = [hand_mask(t) for t in (.3, 3.2)]
    assert fingers(fist) <= 2, f'{fingers(fist)} fingers in the fist'
    assert fingers(hand) == 4, f'{fingers(hand)} fingers in the open hand'
    assert width(hand) > 1.25 * width(fist), 'the thumb is not out'


def test_the_two_hands_never_touch_through_each_other():
    gaps = [tuple(map(float, line.split())) for line in harness('hands').decode().splitlines()]
    for t, gap in gaps:
        assert gap > -.5, f'at {t} s one hand is {-gap} cm inside the other'
    assert min(gap for _, gap in gaps) < 3, 'the thumbs never meet: that is not a bird'


def test_the_skin_never_stretches():
    """Thighs or arms that were baked together would pull a web of skin between them when they part."""
    for line in harness('skin').decode().splitlines():
        dance, cm = line.split()[:2]
        assert float(cm) < 11, f'dance {dance}: a triangle of the skin is stretched to {cm} cm ({line})'


def test_the_hair_swings_with_the_head():
    """Seen from the head, hair moves like hair: no lock whips about on its own, and none jumps where a dance loops."""
    hair, first = np.frombuffer(harness('hair'), '<f4').reshape(-1, 64, 9, 3), 0
    raw = (ROOT / 'assets' / 'dance.bin').read_bytes()
    for clip in range(struct.unpack_from('<I', raw)[0]):
        frames = struct.unpack_from('<III', raw, 8 + 12 * clip)[0]
        speed = np.linalg.norm(np.diff(hair[first:first + frames + 1], axis=0), axis=-1) * 30       # m/s; the last one is the seam
        first += frames + 1
        for part, limit in (slice(1, 5), 4), (slice(5, 9), 9):
            fast = speed[:, :, part].max((1, 2))
            assert fast.max() < limit, f'dance {clip}, frame {fast.argmax()} of {frames}: hair at {fast.max():.1f} m/s'


def test_the_dance_is_human():
    """Every step loops without a jump, keeps a body's speed, and returns to the beat with the music."""
    raw = (ROOT / 'assets' / 'dance.bin').read_bytes()
    clips = [struct.unpack_from('<III', raw, 8 + 12 * i) for i in range(struct.unpack_from('<I', raw)[0])]
    bones, first = np.frombuffer(harness('bones'), '<f4').reshape(-1, 22, 3), 0
    for number, (n, _, beats) in enumerate(clips):
        step = np.linalg.norm(np.diff(bones[first:first + n + 1], axis=0), axis=2) * 30          # m/s; the last one closes the loop
        assert beats in (4, 6, 8, 16) and abs(n / 30 - beats * 60 / 133) < .02, f'clip {number} is off the tempo'
        assert step.max() < 9, f'clip {number}: {step.max():.1f} m/s'
        assert (step[-1] <= step[:-1].max(0) + .3).all(), f'clip {number} jumps where it loops'
        assert step[:, [16, 20]].mean() < 1.5, f'clip {number} is rushed: feet at {step[:, [16, 20]].mean():.2f} m/s on average'
        assert bones[first:first + n, 0, 1].min() > .68, f'clip {number} squats: hips at {bones[first:first + n, 0, 1].min():.2f} m'
        first += n + 1


def test_feet_stand_on_the_floor():
    """The foot that carries the body stays where it was put: no skating, no floating."""
    raw = (ROOT / 'assets' / 'dance.bin').read_bytes()
    bones, first = np.frombuffer(harness('bones'), '<f4').reshape(-1, 22, 3), 0
    for clip in range(struct.unpack_from('<I', raw)[0]):
        n = struct.unpack_from('<III', raw, 8 + 12 * clip)[0]
        toes = bones[first:first + n + 1, [17, 21]]; first += n + 1
        slide = (np.linalg.norm(np.diff(toes[:, :, [0, 2]], axis=0), axis=2) * 30).min(1)
        height = toes[:, :, 1].min(1)
        assert np.median(slide) < .12, f'clip {clip} skates at {np.median(slide):.2f} m/s'
        assert np.percentile(height, 80) < .05, f'clip {clip} floats {np.percentile(height, 80) * 100 - 2:.0f} cm above the floor'


def notch(mask):
    """How deep, in pixels, the outline of the head dips between two higher points."""
    top = np.where(mask.any(0), mask.argmax(0), len(mask))
    peak = top.argmin(); head = top[max(peak - 25, 0):peak + 25]        # no wider than the head: hands come close
    return int((head - np.maximum(np.minimum.accumulate(head), np.minimum.accumulate(head[::-1])[::-1])).max())


def test_the_hair_covers_the_crown():
    """No furrow of bare skin along the middle of the head."""
    times = [48.6 + .2 * i for i in range(26)]          # the whole figure from the front, the side and the back
    pictures = np.frombuffer(harness('mask', 1280, 720, 1280, *times), 'u1').reshape(-1, 720, 1280)[:, ::-1] > 127
    depths = [notch(p) for p in pictures]
    assert max(depths) < 6, f'at {times[int(np.argmax(depths))]:.1f} s the hair has a furrow of {max(depths)} pixels'


def test_no_scalp_shows_through_the_hair():
    """From above, the front, the sides and behind: her head is covered from the hairline to the neck, whatever she dances."""
    w, h = 240, 240
    pictures = np.frombuffer(harness('heads', w, h), '<f4').reshape(-1, 8, h, w, 4)
    x, y, z = np.moveaxis(pictures[..., :3] - (0, 1.506, .056), -1, 0) / np.linalg.norm(pictures[..., :3] - (0, 1.506, .056), axis=-1)
    hair = (pictures[..., 3] > 0) & (pictures[..., 1] <= 1)
    bare = (pictures[..., 1] > 1.4) & (y > .30 + .60 * np.maximum(z, 0))
    share = bare.sum((2, 3)) / hair.sum((2, 3))
    dance, side = np.unravel_index(share.argmax(), share.shape)
    assert share.max() < .01, f'dance {dance}, side {side}: {share.max():.0%} of her hair is bald'


def hand_mask(t):
    """The hand alone (above the wrist): the harness can show which pixels belong to a dancer."""
    raw = np.frombuffer(harness('mask', 640, 360, 640, t), 'u1').reshape(360, 640)[::-1] > 127
    top = np.nonzero(raw.any(1))[0][0]
    return raw[top:top + 150]


def width(mask): return max(np.ptp(np.nonzero(row)[0]) for row in mask[:110] if row.any())


def fingers(mask):
    edges = np.diff(np.pad(mask, ((0, 0), (1, 1))).astype(int), axis=1)
    runs = (edges > 0).sum(1)
    return max(n for n in range(9) if (runs >= n).sum() > 15)       # knuckles only part a few rows


# ---- the product ----

def test_size_and_no_other_files():
    size = EXE.stat().st_size
    assert size <= 524288, f'{size} bytes'
    text = subprocess.run(['objdump', '-p', str(EXE)], capture_output=True, text=True, check=True).stdout
    system = Path(os.environ['SystemRoot']) / 'System32'
    for dll in [line.split()[-1] for line in text.splitlines() if 'DLL Name' in line]:
        assert (system / dll).exists() or dll.lower().startswith('api-ms'), f'needs {dll}'


def window_of(pid, timeout):
    found, proto = [], ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def look(hwnd, _):
        owner = wintypes.DWORD(); user32.GetWindowThreadProcessId(hwnd, ctypes.byref(owner))
        if owner.value == pid and user32.IsWindowVisible(hwnd): found.append(hwnd)
        return True
    end = time.time() + timeout
    while not found and time.time() < end:
        user32.EnumWindows(proto(look), 0); time.sleep(.1)
    assert found, 'no window'
    return found[0]


def monitor(seconds):
    """What the monitor shows: Windows sends a fullscreen picture straight to the display, so GDI captures are stale."""
    raw = subprocess.run(['ffmpeg', '-nostdin', '-v', 'error', '-f', 'lavfi', '-i', 'ddagrab=framerate=30:video_size=640x480:offset_x=640:offset_y=300',
                          '-vf', 'hwdownload,format=bgra,format=gray,scale=160:120', '-t', str(seconds), '-f', 'rawvideo', '-'],
                         capture_output=True, check=True, timeout=60).stdout
    return np.frombuffer(raw, 'u1').reshape(-1, 120 * 160).astype(int)


def test_exe_plays_and_escape_ends_it():
    """Takes over the screen and the speakers for some ten seconds."""
    proc = subprocess.Popen([str(EXE)])
    try:
        hwnd = window_of(proc.pid, 15)
        time.sleep(8)
        assert user32.GetForegroundWindow() == hwnd, 'another window covers the demo'
        shown = monitor(2)
        assert shown.max() > 40, 'black screen'
        moved = (np.abs(np.diff(shown, axis=0)).max(1) > 0).mean()
        assert moved > .8, f'only {moved:.0%} of the frames move'
        user32.PostMessageW(hwnd, 0x0100, 0x1B, 0)              # WM_KEYDOWN, Escape
        assert proc.wait(timeout=3) == 0
    finally:
        proc.kill()


def main(names):
    tests = {n: f for n, f in globals().items() if n.startswith('test_') and (not names or n in names)}
    for args in (['build/sota512.exe'], ['build/test_harness.exe', 'tests/harness.c', '-mconsole']):
        subprocess.run([shutil.which('bash'), str(ROOT / 'build.sh'), *args], cwd=ROOT, check=True, capture_output=True)
    def run(name):
        start = time.time()
        try: tests[name]()
        except (AssertionError, OSError, subprocess.SubprocessError) as e: return False, f'FAIL {name}: {e!r}'
        return True, f'PASS {name} ({time.time() - start:.0f} s)'
    alone = [n for n in tests if 'exe_plays' in n]              # wants the GPU for itself
    with ThreadPoolExecutor(3) as pool: results = list(pool.map(run, [n for n in tests if n not in alone]))
    results += [run(n) for n in alone]
    print('\n'.join(line for _, line in results))
    sys.exit(0 if all(ok for ok, _ in results) else 1)


if __name__ == '__main__': main(sys.argv[1:])
