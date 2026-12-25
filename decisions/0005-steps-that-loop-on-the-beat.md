# ADR 0005 — Steps that loop on the beat

- **Date:** 2026-12-25
- **Status:** accepted

## Context

The first choreography played long captures (Indian dance, breakdance, flips), stretched half beat by half beat so that
every stop fell on the music, and jumped to another one on most cuts. Gus: "very strange and chaotic, hardly human".
The measurements agreed: those captures hardly repeat themselves (0.15 to 0.45, where 1 is a perfect repeat), and the
stretching changed the speed of time by up to 30 % from one half beat to the next.

## Decision

Twelve steps with a pulse of their own (twist, step-touch, salsa, cabbage patch, kicks, a whirl...), each a phrase of 4, 8 or
16 beats where the dancer comes back to the same pose. One constant speed per phrase, ends faded into each other, rotated
in time so that the body rests on the beats. The dance follows the music, not the shot: a cut changes the camera and the
dancer goes on. Groups move together.

## Alternatives discarded

- Not time warping, however gentle: the eye catches it at once.
- Not playing a clip backwards to bounce at its ends, as before: gravity gives it away.
- Not procedural motion: repeats well, but looks like a robot.

## Consequences

The steps were found by a search over 38 captures for phrases that close on themselves. A new one needs file, second, beats
and speed in `tools/bake_dance.py`. The data went from 464 to 190 KB.
