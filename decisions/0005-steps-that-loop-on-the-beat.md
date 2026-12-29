# ADR 0005 — Steps that loop on the beat

- **Date:** 2026-12-25
- **Status:** accepted

## Context

The first choreography played long captures (Indian dance, breakdance, flips), stretched half beat by half beat so that
every stop fell on the music, and jumped to another one on most cuts. Gus: "very strange and chaotic, hardly human".
The measurements agreed: those captures hardly repeat themselves (0.15 to 0.45, where 1 is a perfect repeat), and the
stretching changed the speed of time by up to 30 % from one half beat to the next.

## Decision

Thirteen steps with a pulse of their own (twist, step-touch, salsa, cabbage patch, kicks, a whirl...), each a phrase of 4 to
16 beats where the dancer comes back to the same pose. One constant speed per phrase, ends faded into each other, rotated
in time so that the body rests on the beats. The dance follows the music, not the shot: a cut changes the camera and the
dancer goes on. Groups move together.

## Alternatives discarded

- Not a floor step (60_01, down in a wide lunge and up): it looped well, but the squat looked inhuman (Gus noticed). A
  Charleston took its place, and the test wants the hips above 68 cm in every step (that one went down to 37).
- Not every step near its own tempo: the Charleston was danced at 207 BPM and looked rushed and off the beat at 0.92 of
  that. At 0.70 it makes one step per beat of the music.
- Not time warping, however gentle: the eye catches it at once.
- Not playing a clip backwards to bounce at its ends, as before: gravity gives it away.
- Not procedural motion: repeats well, but looks like a robot.

## Consequences

The steps were found by a search over 38 captures for phrases that close on themselves. A new one needs file, second, beats
and speed in `tools/bake_dance.py`. The data went from 464 to 183 KB. ADR 0007 tells how the present thirteen were chosen.
