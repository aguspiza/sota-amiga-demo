#!/usr/bin/env python3
"""Put the page together: the program, its data and the HTML around them, in one file of at most 512 KB.

usage: pack.py shaders OUT                      only the shaders, as the page gets them
       pack.py data OUT                         every asset, each as one raw LZMA stream (see core/lzma.blood)
       pack.py page OUT SHELL.html APP.wasm DATA
"""
import base64, lzma, struct, sys, zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
from pack import prepare

LIMIT = 512 * 1024
HEADER = b'#version 300 es\n#extension GL_ANGLE_clip_cull_distance : enable'


def shaders():
    """All of them in one text; its parts start with "//@file.part"."""
    text = b''
    for path in sorted((ROOT / 'src/shaders').glob('*.glsl')):
        name = path.stem.encode()
        source = prepare(path).rstrip(b'\0').replace(b'#version 430', HEADER)
        text += (b'' if b'//@' in source else b'//@all\n').replace(b'//@', b'//@' + name + b'.') + source.replace(b'//@', b'//@' + name + b'.')
    return text


def squeeze(data, lc, pb):
    """u32 size, u32 packed size, u8 lc, u8 pb, the stream. lc and pb: what suits each kind of data best, by trial."""
    kind = {'id': lzma.FILTER_LZMA1, 'preset': 9 | lzma.PRESET_EXTREME, 'lc': lc, 'lp': 0, 'pb': pb}
    packed = lzma.compress(data, lzma.FORMAT_RAW, filters=[kind])
    return struct.pack('<IIBB', len(data), len(packed), lc, pb) + packed


def data():
    assets = ROOT / 'assets'
    files = [prepare(assets / name) for name in ('state_loader.mod', 'condom_corruption.mod', 'body.bin', 'dance.bin')]
    words = Image.open(assets / 'words.png').tobytes()      # tests/harness.c words
    with ThreadPoolExecutor() as pool:                      # core/data.blood knows the order
        return b''.join(pool.map(squeeze, files + [words, shaders()], (4, 2, 0, 4, 2, 2), (0, 2, 0, 0, 0, 0)))


def page(shell, app, packed):
    squeezer = zlib.compressobj(9, zlib.DEFLATED, -15)
    app = squeezer.compress(Path(app).read_bytes()) + squeezer.flush()
    html = Path(shell).read_text(encoding='utf-8')
    for name, content in ('APP', app), ('DATA', Path(packed).read_bytes()):
        assert html.count(f'{{{{{name}}}}}') == 1, name
        html = html.replace(f'{{{{{name}}}}}', base64.b64encode(content).decode())
    return html.encode()


def main(what, out, *files):
    result = {'shaders': shaders, 'data': data, 'page': page}[what](*files)
    Path(out).write_bytes(result)
    print(f'{out}: {len(result)} bytes' + (f' of {LIMIT}' if what == 'page' else ''))
    if what == 'page': assert len(result) <= LIMIT, 'too big'


if __name__ == '__main__': main(*sys.argv[1:])
