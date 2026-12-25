# ADR 0003 — The internal resolution changes only on cuts

- **Date:** 2026-12-25
- **Status:** accepted

## Context

The main PC has an integrated Radeon; scenes differ five to one in cost.

## Decision

Every shot is timed at load (4.6 s here, behind a progress bar), a GPU timer keeps the figures current, and each shot picks the widest
picture that fits in 11.5 ms. The size changes on cuts, where nobody can see it.

Echo passes add light in R11G11B10F, which halved their cost. The glass scene multiplies ink many times and gets a
green tint in 11 bits, so it alone uses RGBA16F.

## Alternatives discarded

- Not one figure per scene: close-ups fill the screen with hair and cost three times a long shot of the same scene.
- Not change it at any frame: the jump in sharpness is visible within a shot.

## Consequences

All 113 shots fit in 60 fps on the integrated Radeon at 1080p; the slowest takes 14 ms. The picture is 1,645
pixels wide on average and 864 in the heaviest close-ups. A real GPU gets full resolution.
