# ADR 0002 — A 3D dancer from free parts, everything looked up

- **Date:** 2026-12-25
- **Status:** accepted

## Context

The 1992 dancers were traced from video. Better effects need depth: light, reflections, any camera.

## Decision

MakeHuman's body (CC0) moved by twelve dance steps cut out of CMU captures (see ADR 0005). At start the exe computes
every bone and every hair of all 1,610 frames into one GPU buffer. Any dancer at any moment is then a lookup: echoes,
crowds and trails are instances with another frame number, and `render(t)` keeps no state.

- The torso is remeshed as a smooth mannequin; **forearms and hands are the original mesh**, three bones per finger.
  A 4 mm remesh melted the fingers (Gus noticed). The right hand is a mirror of the left, to save space.
- The remesh is done with the legs apart, then they are closed. Done with the legs together, the thighs grew into one
  and wide steps stretched the skin between them like a short skirt.
- Elbows, knees, hips and shoulders get a helper bone that turns half as much. Plain linear skinning flattened a
  folded elbow into a cut pipe.
- The hair is combed back, lies on the skull, and its upper half is pulled towards that hairdo as the head sees it.
  Before, the locks of the crown stood upright, balanced on the head, and fell to either side at random: up to 13 m/s
  near the root (Gus noticed), now under 4. A parting in the middle was tried first and left a bald furrow: every lock
  is drawn as a flat bundle across its own direction, so locks that leave sideways do not cover the line between them.

## Alternatives discarded

- Not trace the original frames: that is their artwork, and it stays flat.
- Not SDF bodies as in demo-32KB v2:
  no fingers, no hair, and far more expensive per pixel.

## Consequences

About 2 s of loading and a 16 MB pose table buy unlimited cheap echoes. New moves mean running the bake tools again.
