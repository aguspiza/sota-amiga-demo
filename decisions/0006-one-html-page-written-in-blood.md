# ADR 0006 — One HTML page, written in Blood

- **Date:** 2026-12-29
- **Status:** accepted

## Context

Gus asked for a port to Blood that runs in a single HTML page. The project promises 512 KB, so the page keeps to that too,
and WebAssembly and data have to travel as base64, which makes them a third bigger.

## Decision

- Blood 0.0.26 does everything the C program did: player, body, dances, direction, drawing. JavaScript only lends it WebGL2,
  a clock and the speakers. `web/core` is pure and testable without a browser; `web/page` talks to WebGL.
- Both versions use the same shaders (`src/shaders`). `GL_ES` marks the few differences: the poses come in a float texture
  instead of a storage buffer, and where there are no clip planes, pixels are cut in the fragment shader.
- An LZMA decoder of our own, in `web/core/lzma.blood`, unpacks the data.
- The 31 words are a picture (`assets/words.png`, from `test_harness.exe words`): the fonts are not on every machine.
- The page times every shot at the size of the full screen while it loads, as the exe does.
- It plays in its window. The full screen is for whoever asks for it (button or F), and leaving it does not stop the show:
  the first version did both, and Gus found it rude. Closing the page ends it.

## Alternatives discarded

- Not Bloodshot (Gus's suggestion): it renders films offline through Metal or wgpu, and has no web runtime.
- Not C through Emscripten, although it would be less work: the request was Blood.
- Not `pkg/xz`: it adds 50 KB. Not the browser's own inflate for the data: LZMA packs it tighter.
- Not web workers: everything is ready in about 7 seconds on one thread.
- Not waiting for animation frames while loading: a tab in the background gets none and never became ready.

## Consequences

About 4 KB of the limit are free. A new word means a new `words.png`; the test that compares pictures notices.
Pictures are about a fifth narrower than those of the exe on the same GPU, because a browser adds its own cost per frame.
Building needs clang and `wasm-ld` of the same version. Only Chrome has been tried,
on Windows and on an Android phone. Viewers that forbid WebAssembly, such as the one of T3 Code, cannot show the page.
