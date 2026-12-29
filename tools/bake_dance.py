"""Bake CMU motion capture (free to use, mocap.cs.cmu.edu) into assets/dance.bin: thirteen dance steps that loop on the music.

usage: bake_dance.py BVH_DIR BODY_BIN OUT

Each step is a phrase of 4 to 16 beats cut out of a capture where the dancer returns to the same pose. It is played at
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
FINE = 4                       # the hips and legs are stored this much finer: a tremble there makes standing feet skate
JOINTS = ['Hips', 'LowerBack', 'Spine', 'Spine1', 'Neck', 'Head'] + \
         ['Left' + n for n in ('Shoulder', 'Arm', 'ForeArm', 'Hand')] + ['Right' + n for n in ('Shoulder', 'Arm', 'ForeArm', 'Hand')] + \
         ['Left' + n for n in ('UpLeg', 'Leg', 'Foot', 'ToeBase')] + ['Right' + n for n in ('UpLeg', 'Leg', 'Foot', 'ToeBase')]
FADE = .35                     # seconds of the end that turn into the start
PARENT = [-1, 0, 1, 2, 3, 4, 3, 6, 7, 8, 3, 10, 11, 12, 0, 14, 15, 16, 0, 18, 19, 20]
LEGS = (14, 15, 16, 17), (18, 19, 20, 21)       # thigh, shin, foot, toes
STILL = .30                    # m/s: a foot slower than this carries weight
FLOOR = .030                   # height of the ball of a standing foot (its bone, in metres)
# file, first second, beats, speed. Chosen by eye, side by side and with the music. The order is the clip number in src/body.h
CLIPS = [('15_04', 110.90, 8, .84),     # TWIST
         ('15_05', 135.57, 6, 1.067),   # STEP          step-touch: four steps on three beats
         ('15_05', 111.27, 4, .78),     # TWIST2        a small one
         ('15_04', 122.95, 8, 1.306),   # SWAY
         ('61_05', 2.63, 4, .80),       # SALSA         small steps
         ('61_08', 20.47, 4, .648),     # SALSA2        with arms
         ('60_08', 14.15, 16, .653),    # SALSA3        a big one, with turns
         ('15_05', 124.30, 4, .78),     # CABBAGE       cabbage patch
         ('93_04', 1.68, 4, .70),       # CHARLESTON
         ('93_03', 2.03, 4, .803),      # CHARLESTON2   with a kick
         ('120_07', 3.43, 6, 1.147),    # KICKS
         ('55_01', 4.23, 16, 1.413),    # WHIRL         arms up, turning
         ('94_08', 18.55, 8, .92)]      # ARM           one arm up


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


def matrix(q):
    w, x, y, z = q.T
    return np.stack([1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y), 2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x),
                     2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)], 1).reshape(-1, 3, 3)


def unit(v): return v / np.linalg.norm(v, axis=-1, keepdims=True)


def frame(along, hinge):
    """a bone as three axes: its direction, the hinge made square to it, and the third"""
    a = unit(along); h = unit(hinge - (hinge * a).sum(1, keepdims=True) * a)
    return np.stack([a, h, np.cross(a, h)], 2)


def runs(flags):
    """first frame and length of every stretch of True in a loop"""
    n = len(flags); edge = np.flatnonzero(flags & ~np.roll(flags, 1))
    return [(a, next(k for k in range(1, n + 1) if not flags[(a + k) % n])) for a in edge]


def plant(hips, local, planted, joints, step):
    """The recorded legs are not hers, so feet that stood still would skate. Put them where they stood and bend the knees.

    planted: which foot carries weight in the capture, (n, 2). step: seconds between frames."""
    n, turn = len(hips), lambda m, v: np.einsum('nij,nj->ni', m, np.broadcast_to(v, (len(m), 3)))
    world, at = [None] * 22, [None] * 22
    for j, p in enumerate(PARENT):
        world[j] = local[j] if p < 0 else world[p] @ local[j]
        at[j] = hips if p < 0 else at[p] + turn(world[p], joints[j] - joints[p])
    standing = np.concatenate([at[leg[3]][planted[:, k], 1] for k, leg in enumerate(LEGS)])
    lift = FLOOR - np.median(standing)
    goals = []
    for k, leg in enumerate(LEGS):
        toe = at[leg[3]] + [0, lift, 0]; offset, known = np.zeros((n, 3)), np.zeros(n, bool)
        for a, length in runs(planted[:, k]):               # one place for each time the foot is down
            i = (a + np.arange(length)) % n
            offset[i] = np.median(toe[i], 0) * [1, 0, 1] + [0, FLOOR, 0] - toe[i]; known[i] = True
        for a, length in runs(~known) if known.any() else []:       # in the air, from one place to the next
            i = (a + np.arange(length)) % n; s = ((np.arange(length) + 1) / (length + 1))[:, None]; s = s * s * (3 - 2 * s)
            offset[i] = offset[a - 1] * (1 - s) + offset[(a + length) % n] * s
        toe = toe + offset; toe[:, 1] = np.maximum(toe[:, 1], FLOOR)
        goals.append(toe - turn(world[leg[2]], joints[leg[3]] - joints[leg[2]]))         # where the ankle goes: the foot keeps its angle
    # the hips come down where a leg would not reach
    sizes = [(np.linalg.norm(joints[l[1]] - joints[l[0]]), np.linalg.norm(joints[l[2]] - joints[l[1]])) for l in LEGS]
    drop = np.zeros(n)
    for leg, goal, (a, b) in zip(LEGS, goals, sizes):
        d = at[leg[0]] + [0, lift, 0] - goal; reach = (.995 * (a + b)) ** 2 - d[:, 0] ** 2 - d[:, 2] ** 2
        drop = np.maximum(drop, d[:, 1] - np.sqrt(np.maximum(reach, 0)))
    wide = round(.10 / step); drop = np.max([np.roll(drop, s) for s in range(-wide, wide + 1)], 0)
    down = np.stack([0 * drop, lift - gaussian_filter1d(drop, .05 / step, mode='wrap'), 0 * drop], 1)
    for leg, goal, (a, b) in zip(LEGS, goals, sizes):
        thigh, shin, foot, _ = leg; hip = at[thigh] + down
        t, s = at[shin] - at[thigh], at[foot] - at[shin]; hinge = world[thigh][:, :, 0]
        to = goal - hip; d = np.clip(np.linalg.norm(to, axis=1), abs(a - b) + .01, .9995 * (a + b)); aim = unit(to)
        side = frame(aim, hinge); bend = np.arccos(np.clip((a * a + d * d - b * b) / (2 * a * d), -1, 1))[:, None]
        t2 = aim * np.cos(bend) + side[:, :, 2] * np.sin(bend)          # the knee points forward
        s2 = aim * d[:, None] - t2 * a
        new = [frame(t2, side[:, :, 1]) @ np.swapaxes(frame(t, hinge), 1, 2) @ world[thigh], frame(s2, side[:, :, 1]) @ np.swapaxes(frame(s, hinge), 1, 2) @ world[shin]]
        top = np.swapaxes(world[PARENT[thigh]], 1, 2)
        local[thigh], local[shin], local[foot] = top @ new[0], np.swapaxes(new[0], 1, 2) @ new[1], np.swapaxes(new[1], 1, 2) @ world[foot]
    return hips + down, local


def bake(args):
    folder, joints, (name, first, beats, speed) = args
    names, _, world, position, dt = bvh.load(f'{folder}/{name}.bvh')
    index = [names.index(n) for n in JOINTS]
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
        local = delta[:, 0] if j == 0 else np.swapaxes(delta[:, PARENT[j]], 1, 2) @ delta[:, j]
        q = pick(quaternion(local))
        if j == 0: q = quaternion(back @ pick(local))
        q[:lead] *= np.where((q[:lead] * q[-lead:]).sum(1) < 0, -1, 1)[:, None]
        q = looped(q, n); tracks.append(q / np.linalg.norm(q, axis=1, keepdims=True))

    # a foot is planted while its toes are low and still in the capture
    toes = pick(position[:, [index[leg[3]] for leg in LEGS]]) * scale
    pace = np.linalg.norm(np.gradient(toes[:, :, [0, 2]], tick, axis=0), axis=2)
    planted = ((pace < STILL) & (toes[:, :, 1] < np.percentile(toes[lead:, :, 1], 5) + .04)).astype(float)
    planted = gaussian_filter1d(looped(planted, n), .03 / tick, axis=0, mode='wrap') > .5
    hips, local = plant(tracks[0], [matrix(q) for q in tracks[1:]], planted, joints, tick / speed)
    tracks = [hips] + [quaternion(m) for m in local]

    # rotate the loop so that the steps fall on the beats, or on half beats if that suits them better
    steps = np.array([a for k in (0, 1) for a, _ in runs(planted[:, k])]) / n * beats
    whole, half = [np.exp(2j * np.pi * m * steps).mean() if len(steps) > 2 else 0 for m in (1, 2)]
    if max(abs(whole), abs(half)) > .3:
        late = np.angle(whole) / 2 / np.pi if abs(whole) > .8 * abs(half) else np.angle(half) / 4 / np.pi
        shift = round(late * n / beats / fine) * fine
    else:                                                       # feet that hardly move: the arms rest on the beats
        limbs = [names.index(j) for j in ('LeftHand', 'RightHand', 'LeftFoot', 'RightFoot', 'Hips', 'Head')]
        moving = np.linalg.norm(np.gradient(pick(position[:, limbs]), axis=0), axis=2).sum(1)[lead:]
        moving = gaussian_filter1d(moving, .05 / tick, mode='wrap'); on = np.arange(beats) * n / beats
        cost = [sum(moving[int(o + s) % n] * (1 if b % 2 == 0 else .6) for b, o in enumerate(on)) for s in range(0, 2 * n // beats, fine)]
        shift = int(np.argmin(cost)) * fine
    out = [np.roll(tracks[0], -shift, 0)]
    for q in tracks[1:]:
        q = np.roll(q, -shift, 0); q[1:] *= np.cumprod(np.where((q[1:] * q[:-1]).sum(1) < 0, -1, 1))[:, None]; out.append(q)
    tracks = np.concatenate(out, 1).T[:, ::fine]; n //= fine                     # (91, n)

    fine = np.ones((91, 1)); fine[:7] = fine[3 + 4 * LEGS[0][0]:] = FINE           # hips, their rotation, legs
    tracks = tracks * fine
    keep = min(n, int(np.ceil(n / FPS * 2 * BANDWIDTH)))
    freq = dct(tracks, norm='ortho', axis=1)[:, :keep] / np.sqrt(n)
    step = QUANT / 16
    coef = np.round(freq / step).astype(int)
    err = np.abs(idct(np.pad(coef * step * np.sqrt(n), ((0, 0), (0, n - keep))), norm='ortho', axis=1) - tracks) / fine
    print(f'{name}: {beats} beats, {n} frames, {len(steps)} steps, on the beat {abs(whole):.2f}, on half beats {abs(half):.2f}, turned {np.degrees(extra):.0f} degrees back, mean error {err[3:].mean():.4f}, worst {err[3:].max():.3f}, hips {err[:3].max() * 100:.1f} cm', flush=True)
    return n, keep, beats, coef


def main(folder, body, out):
    raw = Path(body).read_bytes()
    joints = np.frombuffer(raw, '<f4', 52 * 3, 4 + 52).reshape(52, 3)
    with ProcessPoolExecutor(6) as pool: baked = list(pool.map(bake, [(folder, joints, c) for c in CLIPS]))
    blob = struct.pack('<If', len(baked), QUANT / 16) + b''.join(struct.pack('<III', n, keep, beats) for n, keep, beats, _ in baked)
    for *_, coef in baked:
        z = np.where(coef < 0, -2 * coef - 1, 2 * coef).ravel()                    # zigzag, one track after the other
        assert z.max() < 65536
        blob += (z & 255).astype('u1').tobytes() + (z >> 8).astype('u1').tobytes()
    Path(out).write_bytes(blob)
    print(out, len(blob), 'bytes,', '%.0f s of dance' % sum(b[0] / FPS for b in baked))


if __name__ == '__main__': main(*sys.argv[1:4])
