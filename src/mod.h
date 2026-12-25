/* mod.h -- ProTracker player. Renders a whole 4-channel module to 44.1 kHz stereo floats at load time,
   and writes down when every row was played so the picture can follow the music.

   Paula held each sample until the next one (a staircase) and that brightness is part of the sound, so the
   mix runs at 4x the output rate with no interpolation and a windowed sinc brings it down to 44.1 kHz. */
#ifndef MOD_H
#define MOD_H
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { SR = 44100, OVER = 4, MAX_ROWS = 4096 };

typedef struct { float time; int pos, row, speed; } Row;

typedef struct {
    const int8_t *data; int len, loop, loop_len;    /* what the channel plays */
    double at, step;
    int sample, period, target, volume, porta, vib_speed, vib_depth, vib_at, arp, offset, finetune;
    int loop_row, loop_count, note_period;
} Channel;

static int be16(const uint8_t *p) { return p[0] << 8 | p[1]; }

static int tuned(int period, int finetune) { return finetune ? (int)(period * pow(2, -finetune / 96.0) + .5) : period; }

/* returns the number of frames written; rows/nrows get the timetable */
static int mod_render(const uint8_t *mod, float (*out)[2], int max_frames, Row *rows, int *nrows)
{
    static float ring[2][64 * OVER];
    static float fir[16 * OVER];
    const uint8_t *order = mod + 952;
    const int8_t *sample_data[32];
    Channel ch[4] = {0};
    int songlen = mod[950], patterns = 0, pos = 0, row = 0, speed = 6, bpm = 125, frames = 0, head = 0, i, c;
    double tick_left = 0;

    for (i = 0; i < 128; i++) if (order[i] >= patterns) patterns = order[i] + 1;
    sample_data[1] = (const int8_t *)mod + 1084 + patterns * 1024;
    for (i = 2; i < 32; i++) sample_data[i] = sample_data[i - 1] + 2 * be16(mod + 20 + (i - 2) * 30 + 22);
    {   double sum = 0;
        for (i = 0; i < 16 * OVER; i++) {           /* low-pass at 20 kHz */
            double x = i - (16 * OVER - 1) / 2., w = .5 - .5 * cos(2 * M_PI * (i + .5) / (16 * OVER));
            fir[i] = (float)(sin(M_PI * x * 40000. / (SR * OVER)) / (M_PI * x) * w); sum += fir[i];
        }
        for (i = 0; i < 16 * OVER; i++) fir[i] /= (float)sum;
    }
    *nrows = 0;
    while (pos < songlen) {
        const uint8_t *line = mod + 1084 + order[pos] * 1024 + row * 16;
        int next_pos = pos, next_row = row + 1, delay = 0, tick, loop_to = -1, jump = 0;

        rows[(*nrows)++] = (Row){ (float)frames / SR, pos, row, 0 };
        for (tick = 0; ; tick++) {
            int whole_row, t = tick % speed;
            for (c = 0; c < 4; c++) {
                Channel *k = &ch[c];
                const uint8_t *n = line + c * 4;
                int smp = (n[0] & 0xf0) | n[2] >> 4, period = (n[0] & 15) << 8 | n[1], fx = n[2] & 15, x = n[3], hi = x >> 4, lo = x & 15;
                int note_tick = fx == 14 && hi == 13 ? lo : 0, retrigger = fx == 14 && hi == 9 && lo && tick && t % lo == 0;

                if (tick == 0) {
                    k->arp = 0;
                    if (smp) {
                        const uint8_t *s = mod + 20 + (smp - 1) * 30;
                        k->sample = smp; k->volume = s[25] > 64 ? 64 : s[25];
                        k->finetune = (s[24] & 15) > 7 ? (s[24] & 15) - 16 : s[24] & 15;
                        k->offset = 0;
                    }
                    if (fx == 14 && hi == 5) k->finetune = lo > 7 ? lo - 16 : lo;
                    if (period) k->note_period = tuned(period, k->finetune);
                    if (period && (fx == 3 || fx == 5)) k->target = k->note_period;
                    if (fx == 9 && x) k->offset = x * 256;
                    switch (fx) {
                    case 3: if (x) k->porta = x; break;
                    case 4: if (hi) k->vib_speed = hi; if (lo) k->vib_depth = lo; break;
                    case 11: next_pos = x; next_row = 0; jump = 1; break;
                    case 12: k->volume = x > 64 ? 64 : x; break;
                    case 13: if (!jump) next_pos = pos + 1; next_row = hi * 10 + lo; jump = 1; break;
                    case 15: if (x && x < 32) speed = x; else if (x) bpm = x; break;
                    case 14:
                        if (hi == 10) k->volume += lo;
                        if (hi == 11) k->volume -= lo;
                        if (hi == 14) delay = lo;
                        if (hi == 6 && !lo) k->loop_row = row;
                        if (hi == 6 && lo) {
                            if (!k->loop_count) k->loop_count = lo + 1;
                            if (--k->loop_count) loop_to = k->loop_row;
                        }
                    }
                }
                if ((period && fx != 3 && fx != 5 && tick == note_tick) || retrigger) {
                    const uint8_t *s = mod + 20 + (k->sample - 1) * 30;
                    if (period) k->period = k->note_period;
                    if (k->sample) {
                        k->data = sample_data[k->sample];
                        k->len = 2 * be16(s + 22); k->loop = 2 * be16(s + 26); k->loop_len = 2 * be16(s + 28);
                        if (k->loop_len > 2) k->len = k->loop + k->loop_len;
                        k->at = k->offset < k->len ? k->offset : k->len;
                        k->vib_at = 0;
                    }
                }
                if (!tick && fx == 14 && hi == 1) k->period -= lo;      /* bends the note that starts here, too */
                if (!tick && fx == 14 && hi == 2) k->period += lo;
                if (t) switch (fx) {
                    case 0: k->arp = x ? (int[]){ 0, hi, lo }[t % 3] : 0; break;
                    case 1: k->period -= x; break;
                    case 2: k->period += x; break;
                    case 3: case 5:
                        if (k->target > k->period) { k->period += k->porta; if (k->period > k->target) k->period = k->target; }
                        else if (k->target) { k->period -= k->porta; if (k->period < k->target) k->period = k->target; }
                        break;
                    case 4: case 6: k->vib_at += k->vib_speed; break;
                }
                if (t && (fx == 10 || fx == 5 || fx == 6)) k->volume += hi ? hi : -lo;
                if (fx == 14 && hi == 12 && tick == lo) k->volume = 0;
                k->volume = k->volume < 0 ? 0 : k->volume > 64 ? 64 : k->volume;
                if (k->period && k->period < 113) k->period = 113;
                if (k->period > 856) k->period = 856;
                if (k->period) {
                    double p = k->period;
                    if (fx == 4 || fx == 6) p += sin(k->vib_at * M_PI / 32) * k->vib_depth * 2;
                    k->step = 3546895. / p * pow(2, k->arp / 12.) / (SR * OVER);
                }
            }
            whole_row = speed * (1 + delay);
            if (tick < whole_row) rows[*nrows - 1].speed = speed;
            for (tick_left += SR * 2.5 / bpm; tick_left >= 1 && frames < max_frames; tick_left -= 1, frames++) {
                double l = 0, r = 0;
                for (i = 0; i < OVER; i++) {
                    float v[4] = {0};
                    for (c = 0; c < 4; c++) {
                        Channel *k = &ch[c];
                        if (!k->data || k->at >= k->len) {
                            if (!k->data || k->loop_len <= 2) continue;
                            k->at = k->loop + fmod(k->at - k->loop, k->loop_len);
                        }
                        v[c] = k->data[(int)k->at] * k->volume * (1.f / 8192);
                        k->at += k->step;
                    }
                    head = (head + 1) & (64 * OVER - 1);
                    ring[0][head] = v[0] + v[3]; ring[1][head] = v[1] + v[2];
                }
                for (i = 0; i < 16 * OVER; i++) {
                    int j = (head - i) & (64 * OVER - 1);
                    l += ring[0][j] * fir[i]; r += ring[1][j] * fir[i];
                }
                out[frames][0] = (float)l; out[frames][1] = (float)r;
            }
            if (tick + 1 >= whole_row) break;
        }
        if (jump && delay) next_row++;              /* ProTracker bug the demo relies on: Dxx next to EEx lands one row late */
        if (loop_to >= 0 && !jump) next_row = loop_to;
        else if (next_row > 63) { next_row = 0; next_pos = pos + 1; }
        if (next_pos != pos) for (c = 0; c < 4; c++) ch[c].loop_row = 0;
        pos = next_pos; row = next_row;
    }
    return frames;
}
#endif
