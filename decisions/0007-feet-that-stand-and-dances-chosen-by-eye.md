# ADR 0007 — Feet that stand, and dances chosen by eye

- **Date:** 2026-12-29
- **Status:** accepted

## Context

The steps of ADR 0005 repeated on the beat, yet Gus still found the movement "very weird". The measurements said why: the
foot that should carry the body slid at 0.2 to 0.3 m/s (0.02 to 0.14 in the captures), because our dancer's legs have
other proportions; the rounding of the stored rotations made the legs tremble; some steps floated 14 cm above the floor; and
the phrases were set on the beat by the rest of the arms, not by the steps.

## Decision

- `tools/bake_dance.py` finds the moments when a toe rests, pins it to the floor and bends hip and knee to reach it.
- Hips and legs are stored four times finer than the rest.
- A phrase is rotated in time so that the feet land on the beats.
- Gus saw sixteen steps side by side, with the music, and chose thirteen and the speed of each.
- The hair has 64 guides instead of 48, closer together on top, rooted nearer the skin, with one to each side of the parting.

## Alternatives discarded

- Not a score to choose the steps: two salsas and a lambada measured well and looked bad.
- Not a single lock in the middle of the hairline: it fell to one side while the rule that keeps the face free pushed it to
  the other, and it whipped about at 12 m/s.
- Not only painting the scalp in the colour of hair: the shots drawn as light or ink show the gap all the same.

## Consequences

Coefficients are stored track after track, which packs 3 KB tighter and pays for the finer legs. `test_feet_stand_on_the_floor`
allows 0.12 m/s, and `test_no_scalp_shows_through_the_hair` photographs the head from eight sides.
