/* mod_harness.c -- render a module to raw float stereo: mod_harness IN.mod OUT.raw */
#include <stdio.h>
#include "../src/mod.h"
static uint8_t file[1 << 20];
static float pcm[SR * 240][2];
static Row rows[MAX_ROWS];
int main(int argc, char **argv)
{
    FILE *f; int n, frames, i;
    if (argc < 3) return 1;
    f = fopen(argv[1], "rb");
    fread(file, 1, sizeof file, f); fclose(f);
    frames = mod_render(file, pcm, SR * 240, rows, &n);
    f = fopen(argv[2], "wb"); fwrite(pcm, 8, frames, f); fclose(f);
    printf("%d frames, %d rows, %.3f s\n", frames, n, (double)frames / SR);
    for (i = 0; i < n; i++) if (!i || rows[i].pos != rows[i - 1].pos) printf("%d:%.3f ", rows[i].pos, rows[i].time);
    return 0;
}
