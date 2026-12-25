"""Read a BVH motion file into world rotations and joint positions per frame."""
import numpy as np


def axis_rotation(axis, degrees):
    a = np.radians(degrees); c, s = np.cos(a), np.sin(a); o, i = np.zeros_like(a), np.ones_like(a)
    m = {'X': [[i, o, o], [o, c, -s], [o, s, c]], 'Y': [[c, o, s], [o, i, o], [-s, o, c]], 'Z': [[c, -s, o], [s, c, o], [o, o, i]]}
    return np.moveaxis(np.array(m[axis]), -1, 0)


def load(path):
    head, motion = open(path).read().split('MOTION')
    names, parent, offset, channels, stack = [], [], [], [], []
    for line in head.splitlines():
        w = line.split()
        if not w: continue
        if w[0] in ('ROOT', 'JOINT', 'End'):
            names.append(w[1] if w[0] != 'End' else names[-1] + '_end')
            parent.append(stack[-1] if stack else -1); offset.append(None); channels.append([])
        elif w[0] == '{': stack.append(len(names) - 1)
        elif w[0] == '}': stack.pop()
        elif w[0] == 'OFFSET': offset[-1] = [float(x) for x in w[1:]]
        elif w[0] == 'CHANNELS': channels[-1] = w[2:]
    lines = motion.strip().splitlines()
    data = np.array([l.split() for l in lines[2:] if l.strip()], float)
    n, k = len(data), 0
    world, position = np.zeros((n, len(names), 3, 3)), np.zeros((n, len(names), 3))
    for j, chans in enumerate(channels):
        r, p = np.tile(np.eye(3), (n, 1, 1)), np.tile(offset[j], (n, 1))
        for c in chans:
            if c.endswith('position'):
                if parent[j] < 0: p[:, 'XYZ'.index(c[0])] = data[:, k]
            else: r = r @ axis_rotation(c[0], data[:, k])
            k += 1
        q = parent[j]
        world[:, j] = r if q < 0 else world[:, q] @ r
        position[:, j] = p if q < 0 else position[:, q] + np.einsum('nij,nj->ni', world[:, q], p)
    return names, parent, world, position, float(lines[1].split()[-1])
