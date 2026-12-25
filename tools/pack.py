"""Pack every asset and shader into one LZMS-compressed file that build.sh puts inside the exe.

usage: pack.py OUT FILE...
Layout before compression: u32 count, count * (char name[24], u32 offset, u32 size), data.
Windows unpacks it with its own Compression API, so the exe carries no decompressor.
"""
import ctypes, re, struct, sys
from pathlib import Path

LZMS = 5


def compress(data):
    cabinet, handle, size = ctypes.WinDLL('cabinet'), ctypes.c_void_p(), ctypes.c_size_t()
    assert cabinet.CreateCompressor(LZMS, None, ctypes.byref(handle))
    out = ctypes.create_string_buffer(len(data) + 65536)
    assert cabinet.Compress(handle, data, ctypes.c_size_t(len(data)), out, ctypes.c_size_t(len(out)), ctypes.byref(size))
    cabinet.CloseCompressor(handle)
    return out.raw[:size.value]


def prepare(path):
    data = path.read_bytes()
    if path.suffix == '.mod':                                   # store the sample data as differences
        start = 1084 + (max(data[952:1080]) + 1) * 1024
        return data[:start] + bytes((data[i] - (data[i - 1] if i > start else 0)) & 255 for i in range(start, len(data)))
    if path.suffix == '.glsl':
        text = re.sub(r'/\*.*?\*/', '', path.read_text(encoding='utf-8'), flags=re.S)
        text = re.sub(r'//(?!@).*', '', text)                   # "//@name" lines split a file into parts
        return re.sub(r'\n\s*', '\n', re.sub(r'[ \t]+', ' ', text)).encode() + b'\0'
    return data + b'\0' * (-len(data) % 4)


def main(out, *files):
    parts = [(Path(f).name, prepare(Path(f))) for f in files]
    offset, table, body = 4 + 32 * len(parts), b'', b''
    for name, data in parts:
        data += b'\0' * (-len(data) % 4)
        table += struct.pack('<24sII', name.encode(), offset + len(body), len(data))
        body += data
    raw = struct.pack('<I', len(parts)) + table + body
    packed = compress(raw)
    Path(out).write_bytes(struct.pack('<I', len(raw)) + packed)
    print(f'{out}: {len(raw)} -> {len(packed)} bytes')


if __name__ == '__main__': main(*sys.argv[1:])
