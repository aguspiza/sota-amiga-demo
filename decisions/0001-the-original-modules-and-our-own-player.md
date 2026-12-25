# ADR 0001 — The original modules, played by our own player

- **Date:** 2026-12-25
- **Status:** accepted

## Context

The music must stay. It is two ProTracker modules, 266 KB raw.

## Decision

Embed the modules untouched (the packer stores samples as differences) and play them with `src/mod.h`, rendered once at start to PCM. The player also returns the time of every
row: cuts, kicks and dance steps come from the score, not from hand-typed seconds.

**Traps found by comparing with a capture of the real demo**
- `Dxx` on the same row as `EEx` lands one row late (a ProTracker bug the song relies on). Without it, 2.1 s go missing.
- `E1x`/`E2x` bend the note that starts on their own row, so they run after the trigger. The kick of the finale needs it.
- libopenmpt rounds each tick to whole samples and drifts 55 ms over the song. Ours stays within 17 ms of the capture.

## Alternatives discarded

- Not a recording: larger than the budget at any decent quality.
- Not a player library: more code than
  the 160 lines needed, and the row times would still have to be dug out.

## Consequences

The song costs 266 KB raw and stays exact; cuts can never drift from it. Travolta and Vinnie own it: publishing needs their OK.
