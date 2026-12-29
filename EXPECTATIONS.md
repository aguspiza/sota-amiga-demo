# Expectations

> KISpec: this is the whole "spec". The *how* lives in the code, the tests (`tests/`) and the ADRs (`decisions/`).

## What

A remake of **State of the Art** (Spaceballs, Amiga, The Party 1992) as a single Windows x64 executable of
**at most 512 KB**: the same music and the same succession of ideas, cut on the same bars, with the flat 1992
silhouettes turned into a 3D dancer and today's effects. Fullscreen, four minutes, loops; Escape quits.
Needs OpenGL 4.3.

The same demo also comes as **one HTML page of at most 512 KB** (`web/build.sh` makes `sota512.html`), written in
[Blood](https://github.com/anomalyco/blood) and compiled to WebAssembly, for browsers with WebGL2. A click starts it in
its window; the button in the corner or F takes it to the full screen.

| 1992 | here |
|---|---|
| hands and two dancers in front of a purple light | light shafts, dust, a fist that opens finger by finger, the shadow bird |
| STATE / OF / THE / ART | letters throwing light |
| circles moiré | the same circles around the room, on the floor and on the dancer |
| word cards | solid letters, one page per beat |
| dancer with trails | long exposures of 26 moments |
| dancer on pastel tiles | three coloured lamps and their shadows, solids that change shape |
| sand | the dancer pressed into raked sand |
| op-art dancers | a mirrored room cut by spheres |
| slices, spikes, melting | the same, in 3D |
| beams, neon outlines, coloured glass | spectral beams, neon over a wet floor, a glass figure drawn in ink |
| many dancers | 98 of them |

## Why

The 1992 demo won with style and cutting, not with polygon counts. The point is to keep that (music, rhythm,
graphic boldness) and see how far the picture goes with 512 KB and a GPU.

## Checkable promises (the part the tests lock down)

1. **Size** — one `.exe` of ≤ 524,288 bytes that needs nothing but Windows' own DLLs.
2. **The original music** — both modules play note by note as on the Amiga (checked against libopenmpt), unclipped.
3. **Every shot** of the script draws a rich, moving picture that depends only on its time.
4. **Hands are hands** — the fist of the intro opens into separate fingers, and the two hands never cut through each
   other.
5. **The dance is human** — recognisable steps (twist, step-touch, salsa, kicks...) that repeat on the beat at a constant
   speed and go on through the cuts; groups dance together. The foot that carries the body stays where it was put. No web
   of skin stretches between the legs or under the arms, no lock of hair whips about on its own, no scalp shows through
   the hair from any side, and nobody squats.
6. **Runs** — it fills the screen, keeps moving, and Escape ends it.
7. **The page is the same demo** — one file of ≤ 524,288 bytes that asks for nothing else, with the pictures and the sound
   of the exe in every shot, in time with the sound. It fills the screen only when asked, and leaving the full screen
   does not stop the show.
   (`node tests/test_web.mjs`; the other promises: `python tests/test_demo.py`.)

The dancer is a plain, featureless figure read as a silhouette, as in 1992: no costume (Gus's call).

## Credits

- Original demo: Spaceballs (Lone Starr, Major Asshole, TMB Designs). Music: *Condom Corruption* by Travolta, loader
  tune by Vinnie. Both modules are theirs; **ask them before publishing this**.
- Body: MakeHuman base mesh and targets (CC0). Motion: CMU Graphics Lab Motion Capture Database (free to use).
