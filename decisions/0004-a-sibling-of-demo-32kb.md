# ADR 0004 — A sibling of demo-32KB, packed with Windows' own LZMS

- **Date:** 2026-12-25
- **Status:** accepted

## Context

demo-32KB promises zero assets in 32 KB. This one carries music, a body and dances in 512 KB.

## Decision

A project of its own, with the normal C runtime. Assets and shaders are packed into one LZMS block and
unpacked with the Compression API (`cabinet.dll`), so the exe carries no decompressor.

## Alternatives discarded

- Not an exe packer: antivirus programs dislike them, and it would hide the real size of each part.

## Consequences

Windows 8 or later. The packed data is most of the exe; about 110 KB of the limit are free.
