"""Bake the MakeHuman (CC0) base mesh into assets/body.bin: a young woman in T-pose, skinned to 52 bones.
The body is remeshed as a mannequin (see dress), the forearms and hands are the original mesh; the right one is a mirror.

usage: bake_body.py MAKEHUMAN_DIR OUT   (base.obj, default.mhskel, default_weights.mhw and two .target files)
"""
import json, struct, sys
from pathlib import Path
import numpy as np
import fast_simplification
from scipy.ndimage import distance_transform_edt, gaussian_filter, label
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
from scipy.spatial import cKDTree
from skimage.measure import marching_cubes

HIPS, LOWERBACK, SPINE, SPINE1, NECK, HEAD = range(6)
CLAV, ARM, FOREARM, HAND = 6, 7, 8, 9            # left; right is +4
UPLEG, LEG, FOOT, TOE = 14, 15, 16, 17           # left; right is +4
FINGER = 22                                      # left thumb..pinky, three bones each; right is +15
NBONES = 52
CUFF = .47                                       # where the gloves start, metres from the middle
PARENT = [-1, 0, 1, 2, 3, 4, 3, 6, 7, 8, 3, 10, 11, 12, 0, 14, 15, 16, 0, 18, 19, 20] + \
         [p for side in (9, 13) for f in range(5) for k in (FINGER + (side == 13) * 15 + f * 3,) for p in (side, k, k + 1)]


def read_obj(path):
    verts, faces, group = [], {}, None
    for line in open(path):
        w = line.split()
        if not w: continue
        if w[0] == 'v': verts.append([float(x) for x in w[1:4]])
        elif w[0] == 'g': group = w[1]
        elif w[0] == 'f': faces.setdefault(group, []).append([int(x.split('/')[0]) - 1 for x in w[1:]])
    return np.array(verts), faces


def add_target(verts, path, amount):
    for line in open(path):
        w = line.split()
        if len(w) == 4 and w[0] != '#': verts[int(w[0])] += amount * np.array([float(x) for x in w[1:]])


def bone_of(name):
    """MakeHuman bone name -> [(my bone, share)]"""
    base, _, side = name.partition('.')
    s = 4 if side == 'R' else 0
    if base.startswith('finger'):
        f, seg = int(base[6]) - 1, int(base[8])
        return [(FINGER + (15 if s else 0) + f * 3 + seg - 1, 1)]
    table = {'root': HIPS, 'pelvis': HIPS, 'spine05': HIPS, 'spine04': LOWERBACK, 'spine03': LOWERBACK, 'spine02': SPINE,
             'spine01': SPINE1, 'breast': SPINE1, 'neck01': NECK, 'neck02': NECK, 'neck03': NECK}
    if base in table: return [(table[base], 1)]
    if base == 'shoulder01': return [(CLAV + s, .5), (ARM + s, .5)]
    for prefix, bone in (('clavicle', CLAV), ('upperarm', ARM), ('lowerarm', FOREARM), ('wrist', HAND), ('metacarpal', HAND),
                         ('upperleg', UPLEG), ('lowerleg', LEG), ('foot', FOOT), ('toe', TOE)):
        if base.startswith(prefix): return [(bone + s, 1)]
    return [(HEAD, 1)]                           # everything else is the face


def turn(a, b):
    """smallest rotation taking direction a to b"""
    a, b = a / np.linalg.norm(a), b / np.linalg.norm(b)
    v, c = np.cross(a, b), a @ b
    k = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + k + k @ k / (1 + c)


def pose(verts, weights, joints, rot, back=False):
    """linear blend skinning by world rotations; returns new vertices and joints. back: verts are posed, undo it"""
    new = joints.copy()
    for b in range(1, NBONES): new[b] = new[PARENT[b]] + rot[PARENT[b]] @ (joints[b] - joints[PARENT[b]])
    if back: return np.linalg.solve(np.einsum('nb,bij->nij', weights, rot), (verts - weights @ (new - np.einsum('bij,bj->bi', rot, joints)))[..., None])[..., 0], joints
    out = sum(weights[:, b:b + 1] * ((verts - joints[b]) @ rot[b].T + new[b]) for b in range(NBONES))
    return out, new


def dress(verts, tris, weights, cell=.004):
    """Turn the naked scan-like mesh into a mannequin in a leotard: a volume whose hollows are filled the way cloth
    bridges them (a morphological closing), more on the torso, less on the face, not at all on the hands.
    It also removes what nobody should see: the inside of the mouth and the eye sockets."""
    corner = verts[tris]
    area = np.linalg.norm(np.cross(corner[:, 1] - corner[:, 0], corner[:, 2] - corner[:, 0]), axis=1)
    normal = np.cross(corner[:, 1] - corner[:, 0], corner[:, 2] - corner[:, 0]) / (area[:, None] + 1e-12)
    rng = np.random.default_rng(1)
    pick = np.concatenate([np.arange(len(tris)), rng.choice(len(tris), 400000, p=area / area.sum())])
    bary = rng.dirichlet((1, 1, 1), len(pick))
    cloud, facing = (bary[:, :, None] * corner[pick]).sum(1), normal[pick]
    tree = cKDTree(cloud)

    lo = verts.min(0) - .07
    shape = np.ceil((verts.max(0) + .07 - lo) / cell).astype(int)
    grid = np.stack(np.meshgrid(*[np.arange(n) for n in shape], indexing='ij'), -1).reshape(-1, 3) * cell + lo
    near = np.zeros(shape, bool)
    near[tuple(np.clip(((cloud - lo) / cell).astype(int), 0, shape - 1).T)] = True
    band = (distance_transform_edt(~near) < 6).ravel()
    dist, at = tree.query(grid[band], 6, workers=-1)
    side = np.einsum('nkj,nkj->nk', grid[band][:, None] - cloud[at], facing[at])
    signed = np.full(len(grid), np.nan)
    signed[band] = np.where(np.median(side, 1) < 0, -1, 1) * dist[:, 0]
    signed = signed.reshape(shape)
    outside, _ = label(np.isnan(signed))                    # away from the skin: outside is what touches the border
    inside = np.isnan(signed) & (outside != outside[0, 0, 0])
    signed = np.where(np.isnan(signed), np.where(inside, -.03, .03), signed)

    w = weights
    want = .055 * w[..., [HIPS, LOWERBACK, SPINE, SPINE1]].sum(-1) + .016 * w[..., HEAD] + .03 * w[..., NECK] + .03 * w[..., [CLAV, CLAV + 4]].sum(-1) \
        + .022 * w[..., [UPLEG, UPLEG + 4]].sum(-1) + .012 * w[..., [ARM, ARM + 4, LEG, LEG + 4, FOREARM, FOREARM + 4]].sum(-1) + .02 * w[..., [FOOT, FOOT + 4, TOE, TOE + 4]].sum(-1)
    want = gaussian_filter(want[cKDTree(verts).query(grid, 1, workers=-1)[1]].reshape(shape), 5)
    radii = [0, .010, .025, .055]
    layers = [signed]
    for r in radii[1:]:
        fat = distance_transform_edt(signed > 0) * cell < r         # grow by r...
        layers.append(gaussian_filter(np.minimum(r - distance_transform_edt(fat) * cell, .03), 1.2))   # ...and shrink back
    final = layers[0].copy()
    for a, b, la, lb in zip(radii, radii[1:], layers, layers[1:]):
        k = np.clip((want - a) / (b - a), 0, 1)
        final = np.where(want > a, la * (1 - k) + lb * k, final)
    v, f, _, _ = marching_cubes(gaussian_filter(final, .7), 0)
    v = v * cell + lo
    # the largest piece only
    _, piece = connected_components(coo_matrix((np.ones(len(f) * 2), (np.r_[f[:, 0], f[:, 1]], np.r_[f[:, 1], f[:, 2]])), (len(v), len(v))), directed=False)
    big = np.bincount(piece).argmax(); f = f[piece[f[:, 0]] == big]
    return v, f


def smooth(verts, tris, amount, rounds):
    """Taubin smoothing, per-vertex strength: irons without shrinking"""
    n = len(verts)
    a, b = np.concatenate([tris, tris[:, ::-1]]), np.concatenate([np.roll(tris, 1, 1), np.roll(tris[:, ::-1], 1, 1)])
    a, b = a.ravel(), b.ravel()
    count = np.bincount(a, minlength=n)[:, None]
    for i in range(rounds * 2):
        mean = np.stack([np.bincount(a, verts[b, k], n) for k in range(3)], 1) / np.maximum(count, 1)
        verts = verts + (1 if i % 2 == 0 else -1.04) * amount[:, None] * (mean - verts)
    return verts


def main(src, out):
    src = Path(src)
    verts, groups = read_obj(src / 'base.obj')
    add_target(verts, src / 'caucasian-female-young.target', 1)
    add_target(verts, src / 'universal-female-young-averagemuscle-minweight.target', .35)
    skel = json.load(open(src / 'default.mhskel'))
    def joint(name, end='head'):
        return verts[skel['joints'][skel['bones'][name][end]]].mean(0)

    quads = np.array(groups['body'])
    tris = np.concatenate([quads[:, [0, 1, 2]], quads[:, [0, 2, 3]]])
    tris = tris[(tris[:, 0] != tris[:, 1]) & (tris[:, 1] != tris[:, 2]) & (tris[:, 0] != tris[:, 2])]
    weights = np.zeros((len(verts), NBONES))
    for name, pairs in json.load(open(src / 'default_weights.mhw'))['weights'].items():
        for bone, share in bone_of(name):
            for v, w in pairs: weights[int(v), bone] += w * share
    weights[weights.sum(1) == 0, HEAD] = 1
    weights /= weights.sum(1, keepdims=True)

    joints = np.zeros((NBONES, 3))
    for b, n in ((HIPS, 'root'), (LOWERBACK, 'spine04'), (SPINE, 'spine02'), (SPINE1, 'spine01'), (NECK, 'neck01'), (HEAD, 'head')):
        joints[b] = joint(n)
    for s, side in ((0, '.L'), (4, '.R')):
        for b, n in ((CLAV, 'clavicle'), (ARM, 'upperarm01'), (FOREARM, 'lowerarm01'), (HAND, 'wrist'),
                     (UPLEG, 'upperleg01'), (LEG, 'lowerleg01'), (FOOT, 'foot')): joints[b + s] = joint(n + side)
        joints[TOE + s] = joint('toe2-1' + side)
        for f in range(5):
            for k in range(3): joints[FINGER + s // 4 * 15 + f * 3 + k] = joint(f'finger{f + 1}-{k + 1}{side}')

    # used vertices only
    used = np.unique(tris); remap = -np.ones(len(verts), int); remap[used] = np.arange(len(used))
    verts, weights, tris = verts[used], weights[used], remap[tris]

    # MakeHuman stands with lowered arms; the dances are relative to a T-pose with the palms down
    rot = np.tile(np.eye(3), (NBONES, 1, 1))
    for s, x in ((0, 1.), (4, -1.)):
        r = np.eye(3)
        for a, b in ((ARM, FOREARM), (FOREARM, HAND), (HAND, None)):
            tail = joints[b + s] if b else joints[FINGER + s // 4 * 15 + 6]
            r = turn(r @ (tail - joints[a + s]), np.array([x, 0, 0])) @ r
            rot[a + s] = r
        rot[FINGER + s // 4 * 15:FINGER + s // 4 * 15 + 15] = r
        for a, b in ((UPLEG, LEG), (LEG, FOOT)): rot[a + s] = turn(joints[b + s] - joints[a + s], np.array([0, -1., 0]))
    verts, joints = pose(verts, weights, joints, rot)

    verts *= .1; joints *= .1                    # decimetres to metres
    original = (verts, tris, weights)
    if '--hand' in sys.argv:
        for f in range(5): print('finger', f, joints[FINGER + f * 3:FINGER + f * 3 + 3].round(4).tolist())
        print('wrist', joints[HAND], 'palm', np.cross(joints[FINGER + 3] - joints[HAND], joints[FINGER + 12] - joints[HAND]) * 1e3)
        far = verts[:, 0] > CUFF; print(far.sum(), 'vertices beyond the cuff', far[tris].any(1).sum(), 'triangles', verts[:, 0].max())
        np.savez(out, p=verts, f=tris, w=weights, joints=joints); return
    # remeshed with the legs apart: side by side, the thighs would grow together
    apart = np.tile(np.eye(3), (NBONES, 1, 1))
    for s, a in ((0, .6), (4, -.6)): apart[UPLEG + s:TOE + s + 1] = [[np.cos(a), -np.sin(a), 0], [np.sin(a), np.cos(a), 0], [0, 0, 1]]
    verts, _ = pose(verts, weights, joints, apart); skin = cKDTree(verts)
    dressed, tris = dress(verts, tris, weights)
    d, i = skin.query(dressed, 4)
    k = 1 / (d + 2e-3); weights = (weights[i] * (k / k.sum(1, keepdims=True))[:, :, None]).sum(1)
    calm = .6 * (1 - weights[:, [HAND, HAND + 4]].sum(1) - weights[:, FINGER:].sum(1)).clip(0, 1) + .15
    verts = smooth(dressed, tris, calm, 12)
    def together(p): return pose(p, weights_at(p), joints, apart, back=True)[0]
    tree = cKDTree(verts)
    def weights_at(p):
        d, i = tree.query(p, 4)
        k = 1 / (d + 1e-4); return (weights[i] * (k / k.sum(1, keepdims=True))[:, :, None]).sum(1)
    def simpler(f, target): return fast_simplification.simplify(verts.astype(np.float32), f.astype(np.int32), target_count=target)
    body, body_tris = simpler(tris[((np.abs(verts[:, 0]) < CUFF + .02) | (verts[:, 1] < joints[HIPS, 1]))[tris].all(1)], 9500)
    crowd, crowd_tris = simpler(tris, 2400)
    body_weights, crowd_weights = weights_at(body), weights_at(crowd)
    body, crowd = together(body), together(crowd)
    ground = body[:, 1].min()
    hand, hand_tris, hand_weights = original
    for p in body, crowd, hand, joints: p[:, 1] -= ground

    blob = struct.pack('<I', NBONES) + bytes(p & 255 for p in PARENT) + b'\0' * (-NBONES % 4) + joints.astype('<f4').tobytes()
    hand_tris = hand_tris[(hand[hand_tris][:, :, 0] > CUFF).any(1)]
    for p, f, w in (body, body_tris, body_weights), (hand, hand_tris, hand_weights), (crowd, crowd_tris, crowd_weights):
        order = np.unique(f.ravel(), return_index=True)[1]
        order = f.ravel()[np.sort(order)]        # vertices in the order the triangles use them
        back = -np.ones(len(p), int); back[order] = np.arange(len(order))
        p, f, w = p[order], back[f], w[order]
        top = np.argsort(-w, 1)[:, :4]; tw = np.take_along_axis(w, top, 1); tw /= tw.sum(1, keepdims=True)
        q = np.round(tw * 15).astype(int); q[:, 0] += 15 - q.sum(1)          # sixteenths are plenty
        lo, hi = p.min(0), p.max(0)
        u = np.round((p - lo) / (hi - lo) * 8191).astype(int)
        du = np.diff(u, axis=0, prepend=0).T.ravel() & 0xffff           # planar deltas pack better
        # an index is stored as "distance back from the newest vertex": small numbers
        newest = np.maximum.accumulate(f.ravel()); fresh = np.concatenate([[0], newest[:-1] + 1])
        di = (fresh - f.ravel())
        blob += struct.pack('<II6f', len(p), len(f), *lo, *hi)
        blob += (du & 255).astype('u1').tobytes() + (du >> 8).astype('u1').tobytes()
        top = np.where(q > 0, top, 0)
        blob += top.T.astype('u1').tobytes() + q.T.astype('u1').tobytes()
        blob += (di & 255).astype('u1').tobytes() + (di >> 8).astype('u1').tobytes()
        print(len(p), 'vertices', len(f), 'triangles', 'height %.2f m' % (hi[1] - lo[1]))
        blob += b'\0' * (-len(blob) % 4)
    Path(out).write_bytes(blob)
    print(out, len(blob), 'bytes')


if __name__ == '__main__': main(sys.argv[1], sys.argv[2])
