# State of the Art, in 512 KB

[![Six moments of the demo: the word ART, a striped dancer in front of circles, coloured shadows, three dancers in a blue room, three neon dancers, and a crowd](docs/preview.gif)](https://aguspiza.github.io/sota-amiga-demo/)

**[▶ Play it in your browser](https://aguspiza.github.io/sota-amiga-demo/)** (four minutes, with sound). The demo has
fast cuts and flashing pictures.

This is a fan remake of [State of the Art](https://www.youtube.com/watch?v=c5kuYfTCGLg), the demo that Spaceballs
released for the Amiga in 1992. The music is the original, and the scenes change on the same bars as in 1992, but a 3D
dancer takes the place of the flat silhouettes. Spaceballs had no part in it.

The remake comes in two versions, each a single file of at most 512 KB:

| File | Made with | Runs on |
|---|---|---|
| `sota512.html` | [Blood](https://github.com/anomalyco/blood), compiled to WebAssembly | browsers with WebGL2 |
| `sota512.exe` | C and OpenGL | Windows x64 with OpenGL 4.3 |

In the page, a click starts the demo, and F or the button in the corner turns the full screen on and off. The exe opens in
full screen, and Escape closes it.

## Build

This repository holds the source, not the finished files. Both versions are built on Windows, from Git Bash:

- `./build.sh` makes `sota512.exe`. It needs MinGW gcc and Python.
- `web/build.sh` makes `sota512.html`. It needs Blood 0.0.26, clang with `wasm-ld`, and Python with Pillow. The script
  expects Blood in `~/.local/blood-0.0.26` and clang in `C:/msys64/mingw64`.

[EXPECTATIONS.md](EXPECTATIONS.md) lists what the demo promises and how to run the tests that check it.
[decisions/](decisions) explains why it is built this way.

## Credits

- **Original demo:** Spaceballs (Lone Starr, Major Asshole, TMB Designs).
- **Music:** *Condom Corruption* by Travolta, and the loader tune by Vinnie.
- **Body:** the base mesh and targets of [MakeHuman](http://www.makehumancommunity.org/) (CC0).
- **Dances:** motion data from [mocap.cs.cmu.edu](http://mocap.cs.cmu.edu/). That database was created with funding from
  NSF EIA-0196217.

## Licence

The code is under the [MIT licence](LICENSE). The licence does not cover the two music modules, `assets/*.mod`. They
belong to their authors, so ask Travolta and Vinnie before you use them.
