"""Bake CMU motion capture (free to use, mocap.cs.cmu.edu) into assets/dance.bin: a dozen dance steps that loop on the music.

usage: bake_dance.py BVH_DIR BODY_BIN OUT

Each step is a phrase of 4, 8 or 16 beats cut out of a capture where the dancer returns to the same pose. It is played at
one constant speed (never stretched beat by beat: that looks inhuman), its ends are faded into each other, and it is
rotated in time so that the body comes to rest on the beats. Stored as quantised DCT coefficients of the bone rotations.
"""
import struct, sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import numpy as np
from scipy.fft import dct, idct
from scipy.ndimage import gaussian_filter1d
import bvh

BEAT = 60 / 133
FPS = 30                       # of the baked clips
BANDWIDTH = 12.0               # Hz kept
QUANT = .013                   # step of the quaternion coefficients (orthonormal DCT, times sqrt(length))
JOINTS = ['Hips', 'LowerBack', 'Spine', 'Spine1', 'Neck', 'Head'] + \
         ['Left' + n for n in ('Shoulder', 'Arm', 'ForeArm', 'Hand')] + ['Right' + n for n in ('Shoulder', 'Arm', 'ForeArm', 'Hand')] + \
         ['Left' + n for n in ('UpLeg', 'Leg', 'Foot', 'ToeBase')] + ['Right' + n for n in ('UpLeg', 'Leg', 'Foot', 'ToeBase')]
FADE = .35                     # seconds of the end that turn into the start
# file, first second, beats, speed. The order is the clip number in src/show.h
CLIPS = [('15_05', 111.87, 8, .84),    # TWIST
         ('15_05', 134.47, 8, .78),    # STEP     step-touch
         ('61_01', 5.23, 8, .82),      # SALSA
         ('61_02', 10.03, 8, .78),     # SALSA2
         ('61_03', 8.23, 8, .82),      # SPIN     salsa with a turn
         ('60_01', 5.10, 8, .82),      # DROP     down to the floor and up
         ('15_05', 124.30, 4, .78),    # CABBAGE  cabbage patch
         ('120_07', 4.50, 8, .88),     # KICKS
         ('55_01', 6.80, 16, 1.06),    # WHIRL    arms up, three turns
         ('94_08', 19.10, 4, .92),     # HIPS     one arm up
         ('60_08', 5.00, 8, 1.06),     # TURN
         ('55_02', 13.20, 8, 1.04)]    # LAMBADA


def quaternion(r):
    """rotation matrices (n,3,3) to continuous unit quaternions (n,4) wxyz"""
    k = np.empty((len(r), 4, 4))
    m = r
    k[:, 0] = np.stack([1 + m[:, 0, 0] + m[:, 1, 1] + m[:, 2, 2], m[:, 2, 1] - m[:, 1, 2], m[:, 0, 2] - m[:, 2, 0], m[:, 1, 0] - m[:, 0, 1]], 1)
    k[:, 1] = np.stack([m[:, 2, 1] - m[:, 1, 2], 1 + m[:, 0, 0] - m[:, 1, 1] - m[:, 2, 2], m[:, 0, 1] + m[:, 1, 0], m[:, 0, 2] + m[:, 2, 0]], 1)
    k[:, 2] = np.stack([m[:, 0, 2] - m[:, 2, 0], m[:, 0, 1] + m[:, 1, 0], 1 - m[:, 0, 0] + m[:, 1, 1] - m[:, 2, 2], m[:, 1, 2] + m[:, 2, 1]], 1)
    k[:, 3] = np.stack([m[:, 1, 0] - m[:, 0, 1], m[:, 0, 2] + m[:, 2, 0], m[:, 1, 2] + m[:, 2, 1], 1 - m[:, 0, 0] - m[:, 1, 1] + m[:, 2, 2]], 1)
    best = np.argmax(np.stack([k[:, i, i] for i in range(4)], 1), 1)
    q = k[np.arange(len(r)), best]
    q /= np.linalg.norm(q, axis=1, keepdims=True)
    flip = np.cumprod(np.where((q[1:] * q[:-1]).sum(1) < 0, -1, 1))
    q[1:] *= flip[:, None]
    return q if q[:, 0].mean() >= 0 else -q


def about_y(a):
    """angles (n,) to rotation matrices (n,3,3)"""
    return bvh.axis_rotation('Y', np.degrees(a))


def looped(x, n):
    """x holds the phrase and FADE of what came before it; its last frames fade into that, so it ends where it begins"""
    lead = len(x) - n
    k = np.linspace(0, 1, lead + 1)[1:].reshape((-1,) + (1,) * (x.ndim - 1)); k = k * k * (3 - 2 * k)
    x = x.copy(); x[-lead:] = x[-lead:] * (1 - k) + x[:lead] * k
    return x[lead:]


def bake(args):
    folder, joints, (name, first, beats, speed) = args
    names, _, world, position, dt = bvh.load(f'{folder}/{name}.bvh')
    index = [names.index(n) for n in JOINTS]
    parent = [-1, 0, 1, 2, 3, 4, 3, 6, 7, 8, 3, 10, 11, 12, 0, 14, 15, 16, 0, 18, 19, 20]
    t_pose = position[0]
    scale = (joints[14, 1] - joints[16, 1]) / (t_pose[names.index('LeftUpLeg'), 1] - t_pose[names.index('LeftFoot'), 1])
    fine = 4                                                    # work at four times the final rate
    n = round(beats * BEAT * FPS) * fine; tick = beats * BEAT * speed / n; lead = round(FADE / tick)
    at = 1 + (first + np.arange(-lead, n) * tick) / dt
    pick = lambda track: np.stack([np.interp(at, np.arange(len(track)), c) for c in track.reshape(len(track), -1).T], 1).reshape((len(at),) + track.shape[1:])
    delta = world[:, index] @ np.swapaxes(world[0][index], 1, 2)                 # rotation away from the T-pose
    hips = pick(position[:, 0] - [0, t_pose[:, 1].min(), 0]) * scale

    # a phrase that ends a little turned or a step away is turned and moved back evenly along its length
    root = pick(delta[:, 0]); heading = np.unwrap(np.arctan2(root[:, 0, 2], root[:, 2, 2])); along = np.arange(-lead, n) / n
    extra = heading[-1] - heading[lead]; extra -= 2 * np.pi * round(extra / 2 / np.pi)
    facing = np.angle(np.exp(1j * heading[lead:]).mean()) if abs(np.exp(1j * heading[lead:]).mean()) > .5 else heading[lead]
    back = about_y(-facing - extra * along)
    hips = np.einsum('nij,nj->ni', back, hips - hips[lead:].mean(0) * [1, 0, 1])
    hips -= (hips[-1] - hips[lead]) * [1, 0, 1] * along[:, None]
    tracks = [looped(hips, n)]
    for j in range(22):
        local = delta[:, 0] if parent[j] < 0 else np.swapaxes(delta[:, parent[j]], 1, 2) @ delta[:, j]
        q = pick(quaternion(local))
        if j == 0: q = quaternion(back @ pick(local))
        q[:lead] *= np.where((q[:lead] * q[-lead:]).sum(1) < 0, -1, 1)[:, None]
        q = looped(q, n); tracks.append(q / np.linalg.norm(q, axis=1, keepdims=True))

    # rotate the loop so that the limbs rest on the beats
    limbs = [names.index(j) for j in ('LeftHand', 'RightHand', 'LeftFoot', 'RightFoot', 'Hips', 'Head')]
    moving = np.linalg.norm(np.gradient(pick(position[:, limbs]), axis=0), axis=2).sum(1)[lead:]
    moving = gaussian_filter1d(moving, .05 / tick, mode='wrap'); on = np.arange(beats) * n / beats
    cost = [sum(moving[int(o + s) % n] * (1 if b % 2 == 0 else .6) for b, o in enumerate(on)) for s in range(0, 2 * n // beats, fine)]
    shift = int(np.argmin(cost)) * fine
    out = [np.roll(tracks[0], -shift, 0)]
    for q in tracks[1:]:
        q = np.roll(q, -shift, 0); q[1:] *= np.cumprod(np.where((q[1:] * q[:-1]).sum(1) < 0, -1, 1))[:, None]; out.append(q)
    tracks = np.concatenate(out, 1).T[:, ::fine]; n //= fine                     # (91, n)

    keep = min(n, int(np.ceil(n / FPS * 2 * BANDWIDTH)))
    freq = dct(tracks, norm='ortho', axis=1)[:, :keep] / np.sqrt(n)
    step = QUANT / 16
    coef = np.round(freq / step).astype(int)
    err = np.abs(idct(np.pad(coef * step * np.sqrt(n), ((0, 0), (0, n - keep))), norm='ortho', axis=1) - tracks)
    print(f'{name}: {beats} beats, {n} frames, turned {np.degrees(extra):.0f} degrees back, mean error {err[3:].mean():.4f}, worst {err[3:].max():.3f}, hips {err[:3].max() * 100:.1f} cm', flush=True)
    return n, keep, beats, coef


def main(folder, body, out):
    raw = Path(body).read_bytes()
    joints = np.frombuffer(raw, '<f4', 52 * 3, 4 + 52).reshape(52, 3)
    with ProcessPoolExecutor(6) as pool: baked = list(pool.map(bake, [(folder, joints, c) for c in CLIPS]))
    blob = struct.pack('<If', len(baked), QUANT / 16) + b''.join(struct.pack('<III', n, keep, beats) for n, keep, beats, _ in baked)
    for *_, coef in baked:
        z = np.where(coef < 0, -2 * coef - 1, 2 * coef).T.ravel()                  # zigzag, all tracks of one frequency together
        assert z.max() < 65536
        blob += (z & 255).astype('u1').tobytes() + (z >> 8).astype('u1').tobytes()
    Path(out).write_bytes(blob)
    print(out, len(blob), 'bytes,', '%.0f s of dance' % sum(b[0] / FPS for b in baked))


if __name__ == '__main__': main(*sys.argv[1:4])
