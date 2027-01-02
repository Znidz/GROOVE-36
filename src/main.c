/* GROOVE-36 - main.c : the window, the buttons and the screens. GPL-3.0-or-later.
 *
 * Everything is drawn into "fb", a plain 640x480 array of pixels, and SDL shows that
 * array on the screen. Buttons arrive in press() and release(). Every screen has one
 * draw_ function, and one block in press() that says what its buttons do. */
#include "song.h"
#include "oldskool.h"
#include "font_data.h"
#include <SDL.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define W 640
#define H 480
static uint32_t fb[H][W];

/* ------------------------------------------------------------------ colours and drawing */
enum { BG=0x14110E, PANEL=0x211C17, CELL=0x2C2620, CELL2=0x362F27, LINE=0x4A4035, DIM=0x94846F, TEXT=0xF5E9D3, RED=0xE8472F, ORANGE=0xF28C22, YELLOW=0xF6C733, CREAM=0xF0E4C8, TEAL=0x3FC4AE, BLUE=0x74A9FF, VIOLET=0xC48CFF, GREEN=0x7CCB5A };
static const uint32_t beatcol[4] = { RED, ORANGE, YELLOW, CREAM };
static uint32_t trk_col(int t) { return t < NDRUM ? ORANGE : t == T_SYN1 ? TEAL : t == T_SYN2 ? BLUE : VIOLET; }
static uint32_t mix(uint32_t a, uint32_t b, int k)             /* k: 0 = a .. 256 = b */
{
    uint32_t r = 0; for (int s = 0; s < 24; s += 8) { const int x = a >> s & 255, y = b >> s & 255; r |= (uint32_t)(x + (y - x) * k / 256) << s; } return r;
}
static void fill(int x, int y, int w, int h, uint32_t c)
{
    if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; } if (x + w > W) w = W - x; if (y + h > H) h = H - y;
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) fb[j][i] = c;
}
static void box(int x, int y, int w, int h, uint32_t c) { fill(x, y, w, 1, c); fill(x, y + h - 1, w, 1, c); fill(x, y, 1, h, c); fill(x + w - 1, y, 1, h, c); }
static void dot(int x, int y, uint32_t c) { if (x >= 0 && y >= 0 && x < W && y < H) fb[y][x] = c; }
static void glyph(int x, int y, char ch, uint32_t c, int size)  /* size 0: 6x12, 1: 8x16, 2: 16x32 */
{
    if (ch < 32 || ch > 126) ch = '?';
    const int h = size ? 16 : 12, w = size ? 8 : 6, m = size == 2 ? 2 : 1;
    const uint8_t *g = size ? rx_font16[ch - 32] : rx_font12[ch - 32];
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if (g[j] & (0x80 >> i)) { if (m == 1) dot(x + i, y + j, c); else fill(x + i * 2, y + j * 2, 2, 2, c); }
}
static int text(int x, int y, int size, uint32_t c, const char *s) { const int w = size == 0 ? 6 : size == 1 ? 8 : 16; for (; *s; s++, x += w) glyph(x, y, *s, c, size); return x; }
__attribute__((format(printf, 5, 6))) static int textf(int x, int y, int size, uint32_t c, const char *f, ...) { char b[200]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); return text(x, y, size, c, b); }
static void textc(int cx, int y, int size, uint32_t c, const char *s) { text(cx - (int)strlen(s) * (size == 0 ? 3 : size == 1 ? 4 : 8), y, size, c, s); }
static void textv(int x, int cy, uint32_t c, const char *s)     /* reads upwards */
{
    int y = cy + (int)strlen(s) * 3;
    for (; *s; s++, y -= 6) { const uint8_t *g = rx_font12[*s - 32]; for (int j = 0; j < 12; j++) for (int i = 0; i < 6; i++) if (g[j] & (0x80 >> i)) dot(x + j, y - i, c); }
}
#define KR 16
static void knob(int cx, int cy, float v, float zero, uint32_t c)   /* v, zero: 0..1 */
{
    static float ang[2*KR+1][2*KR+1], rad[2*KR+1][2*KR+1]; static int done;
    if (!done) { done = 1; for (int y = -KR; y <= KR; y++) for (int x = -KR; x <= KR; x++) { rad[y+KR][x+KR] = sqrtf(x*x + y*y); float a = atan2f(x, -y) / (2 * 3.14159f) + .5f; ang[y+KR][x+KR] = (a - .125f) / .75f; } }
    const float a = v < zero ? v : zero, b = v < zero ? zero : v;
    for (int y = -KR; y <= KR; y++) for (int x = -KR; x <= KR; x++) {
        const float r = rad[y+KR][x+KR], k = ang[y+KR][x+KR]; if (r > KR + .5f) continue;
        const float e = r > KR - .5f ? KR + .5f - r : r < KR - 3.5f ? r - (KR - 4.5f) : 1;     /* soft edges */
        if (e > 0 && k >= 0 && k <= 1) { uint32_t *p = &fb[cy+y][cx+x]; *p = mix(*p, k >= a - .02f && k <= b + .02f ? c : LINE, e * 256); }
        else if (r < KR - 5) { fb[cy+y][cx+x] = fabsf(k - v) < .035f && r > 4 ? TEXT : CELL2; }
    }
}

/* ------------------------------------------------------------------ state */
enum { B_UP, B_DOWN, B_LEFT, B_RIGHT, B_A, B_B, B_X, B_Y, B_L1, B_R1, B_L2, B_R2, B_SEL, B_START, B_N };
enum { S_GRID, S_SOUND, S_FX, S_MIX, S_DICE, S_GLITCH, S_EVO, S_SONG, S_KITS, S_DISK, S_N };
static const char *const tabs[S_N] = { "GRID", "SOUND", "EFFECTS", "MIXER", "DICE", "GLITCH", "EVOLVE", "SONG", "KITS", "DISK" };
static int held[B_N], used[B_N]; static Uint32 since[B_N];
static int scr, trk, col, detail, dfield, rec, help, quit, swapab, dirty;
static int px, py;                                              /* cursor on SOUND */
static int fx_, fy, mx, sc, preset[NTRK];
static int dice_row, dens = 50, amount = 70;
#define lock_ EV.lock
static int gx, gy, gset, sx_, sy_, ex, ey;                       /* GLITCH: step, lane, settings open; EVOLVE */

static int ka, kb, kcol; static Entry folds[MAXFOLD], files[MAXFILE]; static int nfold, nfile;
static int stickR = 0, stickL = 1;                             /* what each stick does: see stick_name */
enum { NSTICK = 3 }; static const char *const stick_name[NSTICK] = { "TRACK FILTER", "LIVE EFFECTS", "PITCH + LFO" };
static int dk; static int confirm; static char toast[80]; static Uint32 toast_t;
static Uint32 now; static Pattern clip; static int has_clip;
static SDL_AudioDeviceID adev; static SDL_Window *win; static SDL_Renderer *ren; static SDL_Texture *tex;

static void say(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(toast, sizeof toast, f, a); va_end(a); toast_t = now; }
static void lock(int on) { if (adev) { if (on) SDL_LockAudioDevice(adev); else SDL_UnlockAudioDevice(adev); } }

#define NUNDO 12
static Project *und[NUNDO]; static int nund;
static void keep(void)                                          /* remember everything, for UNDO */
{
    Project *p; if (nund == NUNDO) { p = und[0]; memmove(und, und + 1, sizeof *und * (NUNDO - 1)); nund--; } else p = malloc(sizeof *p);
    if (p) { *p = PJ; und[nund++] = p; } dirty = 1;
}
static void undo(void)
{
    if (!nund) { say("NOTHING TO UNDO"); return; }
    Project *p = und[--nund]; const int s = memcmp(p->smp, PJ.smp, sizeof PJ.smp);
    lock(1); PJ = *p; lock(0); free(p); if (s) reload_samples(); say("UNDONE"); dirty = 1;
}
static Pattern *pat(void) { return &PJ.pat[EV.pat]; }
static Step *cur(void) { return &pat()->s[trk][col]; }

static int home_cut(int t, int step) { const int n = brk_slices(t); return (int)(step * n / brk_steps(t)) % n; }   /* the slice that would play here anyway */

static const char *note_name(int n) { static char b[8]; static const char *const k[] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"}; snprintf(b, 8, "%s%d", k[n % 12], n / 12 - 1); return b; }
static void value_text(const ParamInfo *q, int v, char *o)
{
    switch (q->fmt) {
    case F_ENUM: strcpy(o, q->names[v]); break;
    case F_PCT: sprintf(o, "%d", (v * 100 + 63) / 127); break;
    case F_SIGNED: sprintf(o, "%+d", v * 100 / 64); break;
    case F_SEMI: sprintf(o, "%+d", v); break;
    case F_PAN: if (!v) strcpy(o, "CENTRE"); else sprintf(o, "%c %d", v < 0 ? 'L' : 'R', abs(v) * 100 / 64); break;
    case F_HZ: { const float h = 20 * powf(1000, v / 127.f); if (h < 1000) sprintf(o, "%.0f HZ", h); else sprintf(o, "%.1f K", h / 1000); break; }
    case F_TIME: { const float x = v / 127.f, s = .001f + x * x * x * 6; if (s < 1) sprintf(o, "%.0f MS", s * 1000); else sprintf(o, "%.1f S", s); break; }
    default: sprintf(o, "%d", v);
    }
}

/* ------------------------------------------------------------------ which settings each screen shows */
typedef struct { const char *name; int8_t p[6]; } Row;
#define F_ROW  {"FILTER",{P_VCF,P_CUTOFF,P_RESO,P_FENV,P_FDECAY,P_DRIVE}}
static const Row rows_drum[]  = { {"SAMPLE",{P_TUNE,P_START,P_ATTACK,P_DECAY,P_REVERSE,P_CHOKE}}, F_ROW, {"BREAK",{P_BRK,P_SLICES,P_BARS,P_FIT,P_RUN,-1}}, {"LFO",{P_LWAVE,P_LRATE,P_LDEPTH,P_LDEST,P_CRUSH,-1}}, {"OUT",{P_DELAY,P_REVERB,P_LEVEL,P_PAN,-1,-1}} };
static const Row rows_ana[]   = { {"OSC",{P_ENGINE,P_OSC1,P_OSC2,P_INTERVAL,P_DETUNE,P_MIX}}, {"MOVE",{P_PW,P_PWM,P_PWMRATE,P_GLIDE,P_ARPSPD,P_LEVEL}}, {"ARP",{P_ARP,P_ARPRATE,P_ARPWAY,P_ARPOCT,P_ARPGATE,P_ARPSWELL}}, {"AMP",{P_ATTACK,P_DECAY,P_SUSTAIN,P_RELEASE,P_SUB,P_CRUSH}}, F_ROW, {"LFO/FX",{P_LWAVE,P_LRATE,P_LDEPTH,P_LDEST,P_DELAY,P_REVERB}} };
static const Row rows_sid[]   = { {"SID",{P_ENGINE,P_SIDWAVE,P_SIDMOD,P_INTERVAL,P_CHIP,P_HIT}}, {"MOVE",{P_PW,P_PWM,P_PWMRATE,P_GLIDE,P_ARPSPD,-1}}, {"ARP",{P_ARP,P_ARPRATE,P_ARPWAY,P_ARPOCT,P_ARPGATE,P_ARPSWELL}}, {"AMP",{P_ATTACK,P_DECAY,P_SUSTAIN,P_RELEASE,P_LEVEL,P_CRUSH}}, F_ROW, {"LFO/FX",{P_LWAVE,P_LRATE,P_LDEPTH,P_LDEST,P_DELAY,P_REVERB}} };
static const Row rows_303[]   = { {"303",{P_ENGINE,P_ACWAVE,P_CUTOFF,P_RESO,P_FENV,P_FDECAY}}, {"BITE",{P_ACCENT,P_DIST,P_DRIVE,P_CRUSH,P_ARPSPD,-1}}, {"ARP",{P_ARP,P_ARPRATE,P_ARPWAY,P_ARPOCT,P_ARPGATE,P_ARPSWELL}}, {"LFO",{P_LWAVE,P_LRATE,P_LDEPTH,P_LDEST,-1,-1}}, {"OUT",{P_DELAY,P_REVERB,P_LEVEL,P_PAN,-1,-1}} };
static const Row rows_bleep[] = { {"BLEEP",{P_ENGINE,P_BWAVE,P_BSWEEP,P_BSWTIME,P_BJUMP,P_BJTIME}}, {"BLOOP",{P_BFM,P_BRATIO,P_BWARB,P_BWSPD,P_BREP,P_CHAOS}}, {"ARP",{P_ARP,P_ARPRATE,P_ARPWAY,P_ARPOCT,P_ARPGATE,P_ARPSWELL}}, {"AMP",{P_ATTACK,P_DECAY,P_SUSTAIN,P_RELEASE,P_LEVEL,P_CRUSH}}, F_ROW, {"LFO/FX",{P_LWAVE,P_LRATE,P_LDEPTH,P_LDEST,P_DELAY,P_REVERB}} };
static const Row rows_rave[]  = { {"RAVE",{P_ENGINE,P_RAVE,P_CHORD,P_DOUBLE,P_WIDTH,P_ARPSPD}}, {"ARP",{P_ARP,P_ARPRATE,P_ARPWAY,P_ARPOCT,P_ARPGATE,P_ARPSWELL}}, {"AMP",{P_ATTACK,P_DECAY,P_SUSTAIN,P_RELEASE,P_LEVEL,P_CRUSH}}, F_ROW, {"LFO/FX",{P_LWAVE,P_LRATE,P_LDEPTH,P_LDEST,P_DELAY,P_REVERB}} };
static const Row rows_noise[] = { {"NOISE",{P_COLOUR,P_TUNE,P_ATTACK,P_DECAY,P_SUSTAIN,P_RELEASE}}, F_ROW, {"LFO",{P_LWAVE,P_LRATE,P_LDEPTH,P_LDEST,P_CRUSH,-1}}, {"OUT",{P_DELAY,P_REVERB,P_LEVEL,P_PAN,-1,-1}} };
static const Row rows_fx[]    = { {"DELAY",{G_DTIME,G_DFB,G_DTONE,G_DPING,G_DWOB,G_DLEVEL}}, {"REVERB",{G_RSIZE,G_RDAMP,G_RPRE,G_RWIDTH,G_RLOCUT,G_RLEVEL}}, {"MASTER",{G_FILTER,G_DRIVE,G_COMP,G_DUCK,G_CRUSH,G_VOLUME}}, {"SONG",{G_BPM,G_SWING,G_STEPS,G_SCALE,G_ROOT,G_CLICK}} };
static const Row rows_gl[]    = { {"LANE",{0,1,2,3,-1,-1}}, {"ALL",{4,5,6,7,-1,-1}} };
static const Row rows_evo[]   = { {"EVOLVE",{G_EVON,G_EVERY,G_EVNOTE,G_EVSOUND,G_EVSTRAY,-1}}, {"AMBIENT",{G_AMB,G_AMOOD,G_ABUSY,G_APACE,G_ADRUM,G_ASLEEP}}, {"SPACE",{G_SHIMMER,G_FREEZE,G_RSIZE,G_RLEVEL,G_DFB,G_DLEVEL}} };
static const Row *rows_of(int t, int *n)
{
    if (t < NDRUM) { *n = 5; return rows_drum; } if (t == T_NOISE) { *n = 4; return rows_noise; }
    if (PJ.p[t][P_ENGINE] == 2) { *n = 5; return rows_303; } if (PJ.p[t][P_ENGINE] == E_RAVE) { *n = 5; return rows_rave; }
    *n = 6; return PJ.p[t][P_ENGINE] == 3 ? rows_bleep : PJ.p[t][P_ENGINE] ? rows_sid : rows_ana;
}

/* ------------------------------------------------------------------ screens */
static void draw_knobs(const Row *r, int nr, int cx, int cy, int y0, int rh, const ParamInfo *info, const int16_t *val, uint32_t c)
{
    for (int j = 0; j < nr; j++) {
        const int y = y0 + j * rh;
        fill(8, y, 20, rh - 5, PANEL); textv(12, y + (rh - 5) / 2, c, r[j].name);
        for (int i = 0; i < 6; i++) { const int x = 32 + i * 100, p = r[j].p[i];
            fill(x, y, 97, rh - 5, PANEL); if (p < 0) continue;
            const ParamInfo *q = &info[p]; const int sel = i == cx && j == cy; int v = val[p];
            if (sel) { fill(x, y, 97, rh - 5, CELL2); box(x, y, 97, rh - 5, held[B_A] ? RED : c); }
            char b[24]; value_text(q, v, b);
            textc(x + 48, y + 3, 0, sel ? TEXT : DIM, q->name);
            if (q->fmt == F_ENUM) {
                textc(x + 48, y + (rh - 5) / 2 - 3, 1, TEXT, b);
                const int n = q->max - q->min + 1, w = n > 12 ? 4 : 6; for (int k = 0; k < n; k++) fill(x + 48 - n * w / 2 + k * w, y + rh - 14, w - 2, 3, k == v ? c : LINE);
            } else {
                const float f = (float)(v - q->min) / (q->max - q->min), z = q->min < 0 ? .5f : 0;
                knob(x + 22, y + (rh - 5) / 2 + 7, f, z, c); text(x + 43, y + (rh - 5) / 2, strlen(b) > 6 ? 0 : 1, TEXT, b);
            }
        }
    }
}
static void track_strip(int y)
{
    for (int t = 0; t < NTRK; t++) { const int x = 8 + t * 57, w = 54; char n[12]; track_name(t, n); n[8] = 0;
        const int lit = EV.meter[t] * 300; fill(x, y, w, 22, t == trk ? trk_col(t) : mix(PANEL, trk_col(t), lit > 110 ? 110 : lit));
        textc(x + w / 2, y + 5, 0, t == trk ? BG : PJ.mute[t] ? LINE : TEXT, n); }
}
static void hint(const char *s)                                 /* "[A] SET" : names in brackets are drawn as keys */
{
    int x = 8; const int y = 461; fill(0, 456, W, 24, PANEL);
    while (*s) { if (*s == '[') { const char *e = strchr(s, ']'); const int n = e - s - 1; fill(x, y - 1, n * 6 + 6, 14, CREAM); for (int i = 0; i < n; i++) glyph(x + 3 + i * 6, y, s[1 + i], BG, 0); x += n * 6 + 10; s = e + 1; }
        else { glyph(x, y, *s++, DIM, 0); x += 6; } }
}

static void draw_wave(int x, int y, int w, int h)                /* the break, its slices, and the one under the cursor */
{
    const Sample *s = eng_sample(trk); const int n = brk_slices(trk), len = s->frames - 2, at = (cur()->on ? cur()->cut : home_cut(trk, col)) % n; if (len < 1) return;
    const int x0 = x + 1 + (int64_t)s->cut[at * 32 / n] * (w - 2) / len, x1 = x + 1 + (int64_t)s->cut[(at + 1) * 32 / n] * (w - 2) / len; fill(x0, y, x1 - x0, h, mix(PANEL, ORANGE, 90));
    for (int i = 0; i < 184 && i < w - 2; i++) { const int a = 1 + s->view[i] * (h / 2 - 3) / 255; fill(x + 1 + i, y + h / 2 - a, 1, a * 2, x + 1 + i >= x0 && x + 1 + i < x1 ? TEXT : ORANGE); }
    for (int i = 1; i < n; i++) fill(x + 1 + (int64_t)s->cut[i * 32 / n] * (w - 2) / len, y, 1, h, mix(PANEL, BG, 200));
}
static void draw_grid(void)
{
    const int pg = col / 16, len = pat()->len * 16, y0 = 54, rh = 27, x0 = 100, cw = 33;
    for (int t = 0; t < NTRK; t++) {
        const int y = y0 + t * rh; char n[12]; track_name(t, n);
        const int on = !PJ.mute[t]; const uint32_t tc = trk_col(t);
        fill(8, y, 88, rh - 3, t == trk ? CELL2 : PANEL); fill(8, y, 4, rh - 3, on ? tc : LINE);
        int m = EV.meter[t] * 90; if (m > 82) m = 82; if (on) fill(13, y + rh - 6, m, 2, tc);
        text(16, y + 3, 1, !on ? LINE : t == trk ? TEXT : DIM, n);
        if (PJ.solo[t]) fill(90, y + 3, 4, 12, YELLOW);
        int tail = 0;
        const int amb = PJ.g[G_AMB] && (t >= NDRUM || PJ.g[G_ADRUM] < 2);
        for (int i = 0; i < 16; i++) { const int k = pg * 16 + i, x = x0 + i * cw + (i / 4) * 2; if (k >= len) { box(x, y, cw - 3, rh - 3, PANEL); continue; }
            const Step *s = eng_cell(EV.pat, t, k), *home = &pat()->s[t][k]; const int moved = s != home && (s->on != home->on || (s->on && memcmp(s, home, sizeof *s))); const uint32_t full = t < NDRUM ? beatcol[i / 4] : tc; uint32_t c = i / 4 & 1 ? CELL : CELL2;
            if (s->on) { c = mix(BG, full, 90 + s->vel * 166 / 127); if (!on || amb) c = mix(c, BG, 170); tail = s->len - 1; }
            else if (tail > 0) { tail--; c = mix(BG, full, 80); }
            fill(x, y, cw - 3, rh - 3, c);
            if (s->on) { const uint32_t k2 = BG;
                if (t == T_SYN1 || t == T_SYN2) { textc(x + 15, y + 2, 0, k2, note_name(s->note)); if (s->slide) for (int q = 0; q < 3; q++) fill(x + 2 + q * 4, y + 18 - q * 2, 4, 2, k2); }
                else if (is_break(t)) { char b[8]; snprintf(b, 8, "%s%d", s->rev ? "<" : "", s->cut % brk_slices(t) + 1); textc(x + 15, y + 2, 0, k2, b); if (s->note != 60) fill(x + 3, y + (s->note < 60 ? 17 : 3), 5, 2, k2); }
                else if (s->note != 60) { char b[6]; snprintf(b, 6, "%+d", s->note - 60); textc(x + 15, y + 2, 0, k2, b); }
                for (int q = 1; q < s->ratch; q++) fill(x + 23 - q * 5 + 5, y + 18, 3, 3, k2);
                if (s->vel >= ACCENT_VEL) fill(x + 12, y, 7, 3, k2);        /* accent: a notch at the top */
                if (s->prob < 100) fill(x + 2, y + rh - 6, (cw - 7) * s->prob / 100, 2, k2); }
            if (moved) fill(x + 1, y + 1, 4, 4, GREEN);                 /* evolve has changed this one */
            if (EV.playing && EV.pos == k) { fill(x, y + rh - 5, cw - 3, 2, TEXT); if (s->on) box(x, y, cw - 3, rh - 3, TEXT); }
            if (t == trk && k == col) { box(x - 1, y - 1, cw - 1, rh - 1, TEXT); box(x, y, cw - 3, rh - 3, held[B_A] ? RED : TEXT); }
        }
    }
    if (PJ.g[G_AMB]) { fill(200, 60, 330, 24, BG); box(200, 60, 330, 24, VIOLET); text(214, 66, 0, TEXT, PJ.g[G_ADRUM] < 2 ? "AMBIENT IS PLAYING, NOT THIS PATTERN. SEE EVOLVE" : "AMBIENT IS PLAYING THE SYNTHS. SEE EVOLVE"); }
    /* details of the step under the cursor */
    const Step *s = cur(); const int syn = trk == T_SYN1 || trk == T_SYN2; const int y = 358; char b[24];
    static const char *const fn[6] = { "NOTE", "VELOCITY", "LENGTH", "SLIDE", "CHANCE", "REPEAT" };
    for (int i = 0; i < 6; i++) { const int x = 8 + i * 72, sel = detail && dfield == i, brk = is_break(trk), na = trk < NDRUM && !brk && (i == 2 || i == 3);
        fill(x, y, 69, 50, sel ? CELL2 : PANEL); if (sel) box(x, y, 69, 50, trk_col(trk));
        switch (i) { case 0: if (syn) strcpy(b, note_name(s->note)); else sprintf(b, "%+d", s->note - 60); break; case 1: if (s->vel >= ACCENT_VEL) strcpy(b, "ACCENT"); else sprintf(b, "%d", s->vel); break; case 2: sprintf(b, "%d", brk ? s->cut % brk_slices(trk) + 1 : s->len); break;
        case 3: strcpy(b, (brk ? s->rev : s->slide) ? "ON" : "OFF"); break; case 4: sprintf(b, "%d%%", s->prob); break; default: sprintf(b, "x%d", s->ratch); }
        textc(x + 34, y + 5, 0, na ? LINE : DIM, i == 0 && !syn ? "PITCH" : brk && i == 2 ? "SLICE" : brk && i == 3 ? "BACKWARDS" : fn[i]); textc(x + 34, y + 24, 1, na ? LINE : s->on ? TEXT : DIM, na ? "-" : b); }
    textf(8, 416, 0, DIM, "STEP %d OF %d", col + 1, len);
    for (int i = 0; i < pat()->len; i++) { fill(108 + i * 26, 416, 23, 11, i == pg ? CREAM : CELL2); textf(116 + i * 26, 415, 0, i == pg ? BG : DIM, "%d", i + 1); }
    textf(8, 434, 0, DIM, "%s", rec ? "RECORDING: HOLD L2 AND PLAY THE PADS" : detail ? "A HELD + D-PAD CHANGES THE VALUE" : is_break(trk) ? "HOLD A ON A HIT: UP/DOWN SLICE, LEFT/RIGHT REPEATS" : trk < NDRUM ? "HOLD A ON A HIT: UP/DOWN VELOCITY, LEFT/RIGHT REPEATS" : "HOLD A ON A NOTE: UP/DOWN PITCH, LEFT/RIGHT LENGTH");
    fill(446, y, 186, 90, PANEL); if (is_break(trk)) draw_wave(446, y, 186, 90); else {
    fill(446, y + 45, 186, 1, LINE);  /* scope */
    int w = EV.scope_w, st = w - 700; for (int i = 0; i < 300 && !(EV.scope[(st - 1) & 1023] < 0 && EV.scope[st & 1023] >= 0); i++) st++;
    int ly = 0; for (int i = 0; i < 184; i++) { int v = -EV.scope[(st + i * 2) & 1023] * 42; if (!i) ly = v; const int a = v < ly ? v : ly, q = v < ly ? ly : v; fill(447 + i, y + 45 + a, 1, q - a + 1, trk_col(trk)); ly = v; } }
    if (detail) hint("[<>] FIELD  hold [A]+[D-PAD] CHANGE  [B] LISTEN  [X] BACK");
    else hint("[A] SET  [B] LISTEN  [X] STEP DETAILS  [Y] MUTE  hold [L2] PADS  [R2] REC  [SELECT] HELP");
}
static int is_bleep(void) { return (trk == T_SYN1 || trk == T_SYN2) && PJ.p[trk][P_ENGINE] == 3; }
static void draw_sound(void)
{
    track_strip(54); int n; const Row *r = rows_of(trk, &n); if (py >= n) py = n - 1;
    draw_knobs(r, n, px, py, 82, n == 6 ? 58 : n == 5 ? 70 : 86, PI, PJ.p[trk], trk_col(trk));
    const int p = r[py].p[px]; if (p >= 0) text(8, 437, 0, TEXT, PI[p].help);
    if (is_bleep()) hint("hold [A]+[D-PAD] CHANGE  [B] LISTEN  [X] ROLL A NEW BLEEP  [Y] RESET  [L2][R2] TRACK");
    else hint("hold [A]+[D-PAD] CHANGE  [B] LISTEN  [X] NEXT PRESET  [Y] RESET  [L2][R2] TRACK");
}
static void draw_fx(void)
{
    static int16_t g[G_COUNT]; memcpy(g, PJ.g, sizeof g); g[G_STEPS] = pat()->len;
    draw_knobs(rows_fx, 4, fx_, fy, 58, 92, GI, g, TEAL); text(8, 435, 0, TEXT, GI[rows_fx[fy].p[fx_]].help);
    hint("hold [A]+[D-PAD] CHANGE  [Y] RESET   LEFT STICK: FILTER, ECHO THROW, STUTTER");
}
static void draw_mix(void)
{
    const float m[2] = { EV.mL, EV.mR };
    for (int t = 0; t <= NTRK; t++) { const int ms = t == NTRK, x = 8 + t * 52, y = 56; char n[12]; if (ms) strcpy(n, "MASTER"); else track_name(t, n); n[8] = 0;
        const int lv = ms ? PJ.g[G_VOLUME] : PJ.p[t][P_LEVEL], sel = mx == t; const uint32_t c = ms ? CREAM : trk_col(t);
        fill(x, y, 49, 372, sel ? CELL2 : PANEL); if (sel) box(x, y, 49, 372, held[B_A] ? RED : c);
        textc(x + 24, y + 6, 0, TEXT, n);
        const int fy_ = y + 24, fh = 250; fill(x + 10, fy_, 12, fh, BG); if (ms) { for (int k = 0; k < 2; k++) { int h = m[k] * fh; if (h > fh) h = fh; fill(x + 10 + k * 7, fy_ + fh - h, 5, h, h > fh * .93f ? RED : c); } }
        else { int h = EV.meter[t] * fh; if (h > fh) h = fh; fill(x + 10, fy_ + fh - h, 12, h, PJ.mute[t] ? LINE : c); }
        fill(x + 32, fy_, 3, fh, BG); fill(x + 26, fy_ + (fh - 9) - lv * (fh - 9) / 127, 15, 9, CREAM);
        char b[12]; sprintf(b, "%d", (lv * 100 + 63) / 127); textc(x + 24, y + 280, 0, TEXT, b);
        if (!ms) { fill(x + 6, y + 302, 37, 4, BG); fill(x + 6 + (PJ.p[t][P_PAN] + 64) * 33 / 128, y + 299, 4, 10, c);
            fill(x + 6, y + 318, 37, 18, PJ.mute[t] ? RED : CELL); textc(x + 25, y + 321, 0, PJ.mute[t] ? TEXT : DIM, "MUTE"); fill(x + 6, y + 342, 37, 18, PJ.solo[t] ? YELLOW : CELL); textc(x + 25, y + 345, 0, PJ.solo[t] ? BG : DIM, "SOLO"); } }
    text(8, 437, 0, DIM, "HOLD A: UP/DOWN LEVEL, LEFT/RIGHT PAN");
    hint("[<>] TRACK  hold [A]+[D-PAD] LEVEL AND PAN  [B] LISTEN  [Y] MUTE  [X] SOLO");
}

enum { D_PTRK, D_PDRUM, D_PSYN, D_PALL, D_STRK, D_SALL, D_KIT, D_FX, D_GLITCH, D_WILD, D_DENS, D_AMT, D_N };
static void draw_dice(void)
{
    static const char *const n[D_N] = { "PATTERN: THIS TRACK", "PATTERN: ALL DRUMS", "PATTERN: SYNTHS + NOISE", "PATTERN: EVERYTHING", "SOUND: THIS TRACK", "SOUND: EVERYTHING", "KIT: MIX SAMPLES FROM ALL KITS", "EFFECTS", "GLITCH", "THE WHOLE LOT", "DENSITY", "AMOUNT" };
    static const char *const d[D_N] = { "NEW STEPS FOR THE TRACK LIT ON THE RIGHT", "NEW BEAT, SAME SOUNDS", "NEW BASS LINE, MELODY AND NOISE, IN THE KEY SET ON EFFECTS", "A NEW PATTERN ON EVERY TRACK", "RANDOM SETTINGS FOR THE TRACK LIT ON THE RIGHT", "RANDOM SETTINGS FOR EVERY TRACK", "KICKS STAY KICKS, SNARES STAY SNARES. YOUR OWN SAMPLES COUNT TOO", "RANDOM DELAY, REVERB, SWING AND PUMP", "NEW GLITCH BLOCKS AND SETTINGS FOR THIS PATTERN", "PATTERN, SOUNDS, KIT AND EFFECTS ALL AT ONCE", "HOW BUSY NEW PATTERNS ARE", "100 = ALL NEW. LOW = SMALL VARIATIONS ON WHAT YOU HAVE" };
    for (int i = 0; i < D_N; i++) { const int y = 56 + i * 29 + (i >= D_DENS ? 6 : 0), sel = dice_row == i; fill(8, y, 390, 27, sel ? CELL2 : PANEL); if (sel) box(8, y, 390, 27, YELLOW);
        text(i < D_DENS ? 44 : 18, y + 6, 1, sel ? TEXT : DIM, n[i]);
        if (i < D_DENS) { fill(16, y + 5, 18, 18, sel ? YELLOW : LINE); const int q = sel ? (now / 180) % 6 : i % 6;
            static const uint8_t at[8][2] = {{13,13},{13,8},{13,3},{8,13},{8,8},{8,3},{3,13},{3,3}};
            static const uint8_t fc[6] = {0x10,0x81,0x91,0xC5,0xD5,0xE7}; for (int k = 0; k < 8; k++) if (fc[q] >> k & 1) fill(16 + at[k][0] - 1, y + 5 + at[k][1] - 1, 4, 4, BG); }
        else { const int v = i == D_DENS ? dens : amount; fill(120, y + 11, 200, 6, BG); fill(120, y + 11, v * 2, 6, YELLOW); fill(118 + v * 2, y + 6, 5, 16, CREAM); textf(336, y + 6, 1, TEXT, "%d", v); } }
    fill(406, 58, 226, 349, PANEL); text(416, 64, 0, DIM, "TRACKS   (LOCKED = LEFT ALONE)");
    for (int t = 0; t < NTRK; t++) { const int y = 82 + t * 29; char b[12]; track_name(t, b); fill(414, y, 210, 26, t == trk ? trk_col(t) : CELL); text(424, y + 5, 1, t == trk ? BG : lock_[t] ? DIM : TEXT, b);
        if (lock_[t]) { fill(556, y + 4, 60, 18, RED); textc(586, y + 7, 0, TEXT, "LOCKED"); } }
    text(8, 437, 0, TEXT, d[dice_row]);
    hint("[A] ROLL  [<>] TRACK  [Y] LOCK TRACK  [B] LISTEN  [X] UNDO");
}
static void draw_glitch(void)
{
    static const uint32_t lc[NLANE] = { RED, ORANGE, YELLOW, GREEN, TEAL, BLUE, VIOLET, CREAM };
    const int y0 = 54, rh = 33, x0 = 100, cw = 33, on = PJ.g[G_GLON], now16 = EV.playing ? EV.pos % 16 : -1;
    for (int l = 0; l < NLANE; l++) { const int y = y0 + l * rh, live = EV.glnow >> l & 1;
        fill(8, y, 88, rh - 3, live ? lc[l] : l == gy ? CELL2 : PANEL); fill(8, y, 4, rh - 3, lc[l]); text(17, y + 9, 0, live ? BG : l == gy ? TEXT : DIM, lane_name[l]);
        for (int i = 0; i < 16; i++) fill(x0 + i * cw + (i / 4) * 2, y, cw - 3, rh - 3, i == now16 ? LINE : i / 4 & 1 ? CELL : CELL2);
        for (int i = 0; i < 16; i++) { const int n = pat()->gl[l][i]; if (!n) continue; const int e = i + n - 1 > 15 ? 15 : i + n - 1, x = x0 + i * cw + (i / 4) * 2, x2 = x0 + e * cw + (e / 4) * 2 + cw - 3;
            fill(x, y, x2 - x, rh - 3, on ? lc[l] : mix(BG, lc[l], 90)); if (now16 >= i && now16 <= e) box(x, y, x2 - x, rh - 3, TEXT); fill(x + 4, y + 11, 3, 8, BG); }
        if (l == gy && !gset) { const int x = x0 + gx * cw + (gx / 4) * 2; box(x - 1, y - 1, cw - 1, rh - 1, TEXT); box(x, y, cw - 3, rh - 3, held[B_A] ? RED : TEXT); } }
    static ParamInfo inf[8]; static int16_t val[8]; for (int i = 0; i < 4; i++) { inf[i] = LI[gy][i]; val[i] = PJ.lp[gy][i]; inf[4 + i] = GI[G_GLON + i]; val[4 + i] = PJ.g[G_GLON + i]; }
    draw_knobs(rows_gl, 2, gset ? sx_ : -1, sy_, 322, 57, inf, val, lc[gy]);
    fill(432, 322, 200, 109, PANEL); text(442, 328, 0, lc[gy], lane_name[gy]); { const char *h = lane_help[gy]; int y = 346; char ln[33]; while (*h && y < 400) { int n = strlen(h); if (n > 30) { n = 30; while (n && h[n] != ' ') n--; } memcpy(ln, h, n); ln[n] = 0; text(442, y, 0, TEXT, ln); y += 14; h += n; while (*h == ' ') h++; } }
    if (PJ.g[G_AMB] && PJ.g[G_ADRUM] == 0 && PJ.g[G_GLTO] == 0) text(442, 412, 0, YELLOW, "AMBIENT HAS NO DRUMS NOW"); else if (!on) text(442, 412, 0, RED, "GLITCH IS OFF. B TURNS IT ON");
    text(8, 437, 0, TEXT, gset ? inf[sy_ * 4 + sx_].help : "EACH PATTERN HAS ITS OWN BLOCKS. THEY REPEAT EVERY BAR. HOLD L2 TO PLAY GLITCHES LIVE");
    if (gset) hint("hold [A]+[D-PAD] CHANGE  tap [A] SWITCH ON/OFF  [Y] RESET  [X] BACK TO THE BLOCKS");
    else hint("[A] BLOCK, hold+[<>] LENGTH  [X] SETTINGS  [B] ALL ON/OFF  [Y] ROLL  hold [L2] LIVE");
}
static void draw_evo(void)
{
    draw_knobs(rows_evo, 3, ex, ey, 58, 76, GI, PJ.g, VIOLET);
    fill(8, 290, 624, 140, PANEL);
    if (PJ.g[G_AMB]) { static const char *const nm_[2][4] = { { "BELLS 1", "BELLS 2", "BASS", "NOISE" }, { "TUNE", "CHORDS", "BASS", "AIR" } }; const char *const *nm = nm_[PJ.g[G_AMOOD] > 4]; static const uint32_t cl[4] = { BLUE, BLUE, TEAL, VIOLET };
        textf(18, 296, 0, TEXT, "CHORD: %s", EV.playing ? amb_chord : "PRESS START"); if (EV.sleep_left >= 0) textf(480, 296, 0, YELLOW, "SLEEPS IN %d:%02d", (int)EV.sleep_left / 60, (int)EV.sleep_left % 60);
        for (int l = 0; l < 4; l++) { const int y = 316 + l * 27, n = amb_loop[l].len, st = 8; text(18, y + 5, 0, DIM, nm[l]); for (int i = 0; i < n; i++) { const int hit = EV.playing && i == amb_loop[l].pos; fill(76 + i * st, y, st - 1, 20, hit ? TEXT : amb_loop[l].dot[i] ? cl[l] : CELL); } }
    } else if (PJ.g[G_EVON]) { const int n = evo_changes(EV.pat); textf(18, 296, 0, TEXT, "%d STEP%s DIFFERENT FROM YOUR ORIGINAL PATTERN %02d", n, n == 1 ? "" : "S", EV.pat + 1);
        int kr; const int ks = evo_key(&kr); char kt[60]; snprintf(kt, sizeof kt, "KEY: %s %s%s", GI[G_ROOT].names[kr], GI[G_SCALE].names[ks], evo_key_guessed() ? " (FROM YOUR NOTES)" : ""); text(622 - (int)strlen(kt) * 6, 296, 0, evo_key_guessed() ? YELLOW : DIM, kt);
        const int len = pat()->len * 16, st = 528 / len; for (int t = 0; t < NTRK; t++) { char b[12]; track_name(t, b); b[8] = 0; const int y = 312 + t * 10 + (t > 0) * 0; for (int k = 0; k < len; k++) { const Step *s = eng_cell(EV.pat, t, k), *o = &pat()->s[t][k]; const int mv = s->on != o->on || (s->on && memcmp(s, o, sizeof *s));
            fill(80 + k * st, y, st - 1, 8, mv ? GREEN : s->on ? trk_col(t) : CELL); } text(18, y - 2, 0, lock_[t] ? RED : DIM, b); }
    } else { text(18, 300, 1, TEXT, "TWO WAYS TO LET GO OF THE WHEEL"); text(18, 328, 0, DIM, "EVOLVE KEEPS PLAYING YOUR PATTERN, BUT CHANGES IT A LITTLE AT A TIME. NOTHING IS LOST:"); text(18, 342, 0, DIM, "B GOES BACK TO YOUR ORIGINAL AND X KEEPS THE VERSION YOU ARE HEARING.");
        text(18, 366, 0, DIM, "AMBIENT MAKES SLOW MUSIC FROM NOTHING. PICK A MOOD, SWITCH IT ON, AND PRESS START."); text(18, 380, 0, DIM, "Y MAKES A NEW PIECE. USE BOTH TOGETHER AND IT NEVER SITS STILL."); text(18, 404, 0, DIM, "TRACKS LOCKED ON THE DICE SCREEN ARE LEFT ALONE BY EVOLVE."); }
    text(8, 437, 0, TEXT, rows_evo[ey].p[ex] >= 0 ? GI[rows_evo[ey].p[ex]].help : "");
    hint("[A] SWITCH, hold+[D-PAD] CHANGE  [B] BACK TO ORIGINAL  [X] KEEP THIS  [Y] NEW AMBIENT PIECE");
}
static void draw_song(void)
{
    int n = 0; while (n < NSONG && PJ.song[n] >= 0) n++;
    for (int i = 0; i < NSONG; i++) { const int x = 8 + (i % 16) * 39 + (i % 16 / 4) * 1, y = 62 + i / 16 * 62, in = i < n, now_ = PJ.songmode && EV.playing && EV.songpos == i;
        fill(x, y, 36, 54, now_ ? TEAL : in ? mix(PANEL, beatcol[PJ.song[i] % 4], 90) : i == n ? CELL : PANEL); textf(x + 3, y + 3, 0, now_ ? BG : DIM, "%d", i + 1);
        if (in) { char b[8]; sprintf(b, "%02d", PJ.song[i] + 1); textc(x + 18, y + 24, 1, now_ ? BG : TEXT, b); } else if (i == n) textc(x + 18, y + 24, 1, DIM, "+");
        if (i == sc) box(x - 1, y - 1, 38, 56, held[B_A] ? RED : TEXT); }
    text(8, 322, 0, DIM, "PATTERNS WITH NOTES IN THEM");
    for (int i = 0; i < NPAT; i++) { int any = 0; for (int t = 0; t < NTRK && !any; t++) for (int k = 0; k < PJ.pat[i].len * 16; k++) if (PJ.pat[i].s[t][k].on) { any = 1; break; }
        const int x = 8 + i % 16 * 39, y = 340 + i / 16 * 26; fill(x, y, 36, 22, i == EV.pat ? CREAM : any ? CELL2 : PANEL); textf(x + 12, y + 5, 0, i == EV.pat ? BG : any ? TEXT : LINE, "%02d", i + 1); }
    const int s = (int)eng_song_seconds(); if (PJ.songmode) textf(8, 402, 0, DIM, "SONG LASTS %d:%02d, THEN STARTS AGAIN", s / 60, s % 60);
    text(8, 437, 0, TEXT, "THE SONG PLAYS THESE PATTERNS IN ORDER. START HERE PLAYS THE SONG FROM THE CURSOR");
    hint("[A] ADD, hold+[D-PAD] CHANGE  [X] INSERT  [Y] REMOVE  [START] PLAY SONG");
}
static void list(int x, int w, int sel, int n, const Entry *e, int focus, uint32_t c)
{
    const int show = 19; int top = sel - show / 2; if (top > n - show) top = n - show; if (top < 0) top = 0;
    fill(x, 82, w, show * 18 + 6, PANEL); if (focus) box(x, 82, w, show * 18 + 6, c);
    for (int i = 0; i < show && top + i < n; i++) { const int k = top + i, y = 85 + i * 18; if (k == sel) fill(x + 3, y, w - 6, 17, focus ? c : CELL2);
        char b[64]; snprintf(b, sizeof b, "%.*s", (w - 24) / 8, e[k].name); text(x + 10, y, 1, k == sel && focus ? BG : k == sel ? TEXT : DIM, b); }
    if (n > show) { const int h = show * 18, bh = h * show / n; fill(x + w - 5, 85 + (h - bh) * top / (n - show), 3, bh, DIM); }
}
static void open_folder(void) { nfile = nfold ? scan_files(folds[ka].path, files, MAXFILE) : 0; if (kb >= nfile) kb = 0; }
static int all_loops(void) { if (!nfile) return 0; for (int i = 0; i < nfile; i++) if (!is_loop(files[i].path)) return 0; return 1; }
static void draw_kits(void)
{
    track_strip(54); list(8, 220, ka, nfold, folds, kcol == 0, ORANGE); list(234, 398, kb, nfile, files, kcol == 1, trk_col(trk));
    if (!nfile) { text(250, 100, 1, DIM, "NO WAV FILES IN HERE."); text(250, 124, 0, DIM, "COPY YOURS TO THE SAMPLES FOLDER ON THE CARD:"); text(250, 140, 0, TEXT, "ROMS / PORTS / GROOVE36 / SAMPLES"); }
    textf(8, 437, 0, TEXT, kcol == 0 && all_loops() ? "THESE ARE DRUM LOOPS. PICK ONE ON THE RIGHT AND IT IS SLICED FOR YOU" : kcol == 0 ? "A LOADS THE WHOLE FOLDER AS A KIT, MATCHING KICK, SNARE, HAT... BY FILE NAME" : trk < NDRUM ? "A PUTS THIS SAMPLE ON TRACK %d" : "PICK A DRUM TRACK FIRST, WITH L2 AND R2", trk + 1);
    hint(kcol ? "[A] LOAD ON TRACK  [B] LISTEN  [<] FOLDERS  [L2][R2] TRACK" : "[A] LOAD AS KIT  [>] SAMPLES  [L2][R2] TRACK");
}
#define NSLOT 12
#define SITE "MEGALITHICENTERPRISES.UK"       /* to read, not to press: the handheld has no web browser */
#define DISK_N (NSLOT + NDEMO + 6)
static const char *slot_path(int i) { static char b[64]; snprintf(b, sizeof b, "projects/SONG %02d.g36", i + 1); return b; }
static void draw_disk(void)
{
    static Uint32 at; static int have[NSLOT]; if (!at || now - at > 700) { at = now | 1; for (int i = 0; i < NSLOT; i++) have[i] = !access(slot_path(i), R_OK); }
    text(8, 56, 0, DIM, "YOUR SONGS"); text(328, 56, 0, DIM, "START FROM"); text(328, 73 + (NDEMO + 1) * 19, 0, DIM, "OTHER");
    for (int i = 0; i < DISK_N; i++) { int x = 8, y = 72 + i * 29; char b[60]; int dim = 0;
        if (i < NSLOT) { snprintf(b, sizeof b, "SONG %02d%s", i + 1, have[i] ? "" : "      EMPTY"); dim = !have[i]; }
        else { x = 328; const int k = i - NSLOT; y = 71 + k * 19 + (k > NDEMO ? 14 : 0); if (k < NDEMO) strcpy(b, demo_name[k]); else if (k == NDEMO) strcpy(b, "EMPTY SONG");
            else if (k == NDEMO + 1) snprintf(b, sizeof b, "SAVE %s AS WAV", PJ.g[G_AMB] ? "3 MIN AMBIENT" : PJ.songmode ? "SONG" : "PATTERN x4"); else if (k == NDEMO + 2) snprintf(b, sizeof b, "SWAP A/B AND X/Y: %s", swapab ? "ON" : "OFF"); else if (k == NDEMO + 3) snprintf(b, sizeof b, "RIGHT STICK: %s", stick_name[stickR]); else if (k == NDEMO + 4) snprintf(b, sizeof b, "LEFT STICK: %s", stick_name[stickL]); else strcpy(b, "QUIT"); }
        fill(x, y, 304, i < NSLOT ? 26 : 17, i == dk ? CREAM : PANEL); text(x + 10, y + (i < NSLOT ? 5 : 1), 1, i == dk ? BG : dim ? LINE : TEXT, b); }
    text(8, 437, 0, DIM, dk >= NSLOT + TEMPLATE && dk < NSLOT + NDEMO ? "A DIFFERENT ONE EACH TIME: KEY, CHORDS, BASS AND SOUNDS. CHOOSE IT AGAIN FOR ANOTHER." : dk == NSLOT + NDEMO + 1 ? "GOES TO THE EXPORTS FOLDER, NEXT TO SAMPLES. AMBIENT SAVES THREE MINUTES." : "WHAT YOU ARE WORKING ON ALSO SAVES ITSELF, AND IS THERE WHEN YOU COME BACK.");
    hint(dk < NSLOT ? "[A] OPEN  [X] SAVE HERE" : "[A] CHOOSE"); text(632 - 8 * (int)strlen(SITE), 458, 1, CREAM, SITE);
}
static void draw_help(void)
{
    static const char *const l[][2] = {
     {"L1 / R1","PREVIOUS / NEXT SCREEN"},{"START","PLAY / STOP"},{"HOLD L2","PADS: D-PAD AND A B X Y PLAY SOUNDS"},{"R2","RECORD WHAT YOU PLAY ON THE PADS (GRID)"},
     {"RIGHT STICK","THIS TRACK: SIDEWAYS CUTOFF, UP/DOWN RESONANCE.  CLICK = KEEP"},{"LEFT STICK","WHOLE MIX: SIDEWAYS FILTER, UP ECHO, DOWN STUTTER"},{"GLITCH + HOLD L2","EIGHT LIVE GLITCHES ON THE D-PAD AND A B X Y"},
     {"SELECT + LEFT/RIGHT","CHANGE PATTERN"},{"SELECT + UP/DOWN","CHANGE TRACK, ON ANY SCREEN"},{"SELECT + A / B","COPY / PASTE PATTERN"},
     {"SELECT + X","DICE: NEW PATTERN FOR THIS TRACK, OR RE-CHOP A BREAK"},{"SELECT + Y","DICE: NEW SOUND FOR THIS TRACK"},{"SELECT + L2","UNDO"},{"SELECT + R2","CLEAR THIS TRACK"},{"SELECT + L1 / R1","SLOWER / FASTER"},{"SELECT + START","HOLD FOR ONE SECOND TO QUIT"} };
    fill(30, 40, 580, 412, BG); box(30, 40, 580, 412, CREAM); text(50, 52, 2, CREAM, "GROOVE-36"); text(210, 66, 0, DIM, "THE BUTTONS"); text(590 - 8 * (int)strlen(SITE), 62, 1, TEXT, SITE);
    for (int i = 0; i < 16; i++) { text(50, 96 + i * 21, 1, YELLOW, l[i][0]); text(220, 98 + i * 21, 0, TEXT, l[i][1]); }
    text(50, 434, 0, DIM, "PRESS ANY BUTTON TO CLOSE");
}
static void draw_top(void)
{
    fill(0, 0, W, 22, PANEL); int x = 34; textc(17, 5, 0, DIM, "L1");
    for (int i = 0; i < S_N; i++) { const int w = 57; if (i == scr) fill(x, 0, w - 2, 22, CREAM); textc(x + w / 2 - 1, 5, 0, i == scr ? BG : DIM, tabs[i]); x += w; }
    textc(622, 5, 0, DIM, "R1");
    fill(8, 27, 78, 22, EV.playing ? GREEN : CELL); if (EV.playing) for (int i = 0; i < 6; i++) fill(16 + i, 32 + i, 1, 12 - 2 * i, BG); else fill(15, 33, 9, 9, DIM);
    text(32, 30, 1, EV.playing ? BG : DIM, EV.playing ? "PLAY" : "STOP");
    if (rec) { fill(90, 27, 40, 22, now / 300 & 1 ? RED : CELL); text(98, 30, 1, TEXT, "REC"); }
    textf(140, 30, 1, TEXT, "PATTERN %02d", EV.pat + 1); if (EV.queued >= 0) textf(230, 30, 1, YELLOW, "> %02d", EV.queued + 1);
    textf(286, 30, 1, TEXT, "%d BPM", PJ.g[G_BPM]); text(360, 32, 0, PJ.songmode ? TEAL : DIM, PJ.songmode ? "SONG MODE" : "PATTERN MODE");
    char n[12]; track_name(trk, n); textf(450, 30, 1, trk_col(trk), "%d %s", trk + 1, n);
    for (int k = 0; k < 2; k++) { int w = (k ? EV.mR : EV.mL) * 60; fill(572, 32 + k * 7, 60, 5, CELL); fill(572, 32 + k * 7, w > 60 ? 60 : w, 5, w > 56 ? RED : GREEN); }
}
/* Whatever a stick is doing right now, by name, along the bottom of every screen. */
typedef struct { const char *name; char val[12]; float from, to; uint32_t c; } Live;       /* from, to: the lit part of the bar, 0..1 */
static void live_add(Live *l, int *n, const char *name, float from, float to, uint32_t col, const char *f, ...)
{
    if (*n >= 6) return;
    Live *q = &l[(*n)++]; q->name = name; q->from = from < to ? from : to; q->to = from < to ? to : from; q->c = col;
    va_list a; va_start(a, f); vsnprintf(q->val, sizeof q->val, f, a); va_end(a);
}
static float unit(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static void draw_live(void)
{
    Live l[6]; int n = 0; const uint32_t tc = trk_col(trk);
    if (EV.sx < -.02f) live_add(l, &n, "LOW PASS", 0, -EV.sx, TEAL, "%d%%", (int)(-EV.sx * 100));
    if (EV.sx > .02f) live_add(l, &n, "HIGH PASS", 0, EV.sx, YELLOW, "%d%%", (int)(EV.sx * 100));
    if (EV.sy < -.1f) live_add(l, &n, "ECHO", 0, -EV.sy, BLUE, "%d%%", (int)(-EV.sy * 100));
    if (EV.sy > .3f) live_add(l, &n, "STUTTER", 0, EV.sy > .85f ? 1 : .5f, RED, EV.sy > .85f ? "1/32" : "1/16");
    const int is303 = (trk == T_SYN1 || trk == T_SYN2) && PJ.p[trk][P_ENGINE] == 2;
    if ((EV.cx || EV.cy) && !PJ.p[trk][P_VCF] && !is303 && EV.cx >= -.05f) live_add(l, &n, "THIS TRACK'S FILTER IS OFF", 0, 0, tc, "PUSH LEFT");
    else if (EV.cx || EV.cy) {                                  /* the marks show where the knob itself is, and where the stick has taken it */
        const float c0 = PJ.p[trk][P_CUTOFF] / 127.f, r0 = PJ.p[trk][P_RESO] / 127.f, c1 = unit(c0 + EV.cx * 60 / 127), r1 = unit(r0 + EV.cy * 90 / 127);
        live_add(l, &n, "CUTOFF", c0, c1, tc, "%d", (int)(c1 * 100 + .5f)); live_add(l, &n, "RESONANCE", r0, r1, tc, "%d", (int)(r1 * 100 + .5f)); }
    if (EV.ly) live_add(l, &n, "PITCH", .5f, .5f + EV.ly / 2, tc, "%+.1f", EV.ly * 12);
    if (EV.lx) { const float d0 = PJ.p[trk][P_LDEPTH] / 127.f, d1 = unit(d0 + EV.lx); live_add(l, &n, "LFO DEPTH", d0, d1, tc, "%d", (int)(d1 * 100 + .5f)); }
    if (!n) return;
    const int w = (W - 8) / n; fill(0, 430, W, 50, BG); fill(0, 430, W, 2, CREAM);
    for (int i = 0; i < n; i++) { const int x = 8 + i * w, bw = w - 8, big = n < 4;
        fill(x, 436, bw, 40, PANEL); fill(x, 436, 4, 40, l[i].c);
        text(x + 12, big ? 440 : 442, big, TEXT, l[i].name); text(x + bw - 8 - (int)strlen(l[i].val) * (big ? 8 : 6), big ? 440 : 442, big, l[i].c, l[i].val);
        const int a = l[i].from * (bw - 20), b = l[i].to * (bw - 20); fill(x + 12, 460, bw - 20, 10, BG); fill(x + 12 + a, 460, b - a < 2 ? 2 : b - a, 10, l[i].c); }
}
static void draw(void)
{
    fill(0, 0, W, H, BG); draw_top();
    switch (scr) { case S_GRID: draw_grid(); break; case S_SOUND: draw_sound(); break; case S_FX: draw_fx(); break; case S_MIX: draw_mix(); break; case S_DICE: draw_dice(); break; case S_GLITCH: draw_glitch(); break; case S_EVO: draw_evo(); break; case S_SONG: draw_song(); break; case S_KITS: draw_kits(); break; default: draw_disk(); }
    if (held[B_L2] && !held[B_SEL] && scr == S_GLITCH) { fill(100, 330, 500, 100, BG); box(100, 330, 500, 100, CREAM); text(112, 336, 0, DIM, "HOLD A BUTTON TO GLITCH WHAT IS PLAYING"); static const char *const k[8] = {"LEFT","UP","RIGHT","DOWN","Y","X","A","B"};
        for (int i = 0; i < 8; i++) { char b[10]; snprintf(b, 10, "%s", lane_name[i]); const int lit = EV.glnow >> i & 1; fill(110 + i * 61, 356, 58, 60, lit ? CREAM : CELL); textc(139 + i * 61, 364, 0, lit ? BG : YELLOW, k[i]); textc(139 + i * 61, 390, 0, lit ? BG : TEXT, b); } }
    if (held[B_L2] && !held[B_SEL] && (scr == S_GRID || scr == S_EVO || scr == S_DICE || scr == S_FX || scr == S_MIX)) {
        fill(120, 366, 400, 82, BG); box(120, 366, 400, 82, trk_col(trk)); text(132, 370, 0, DIM, is_break(trk) ? "PADS: SLICES OF THIS BREAK" : trk < NDRUM ? "PADS: DRUMS" : "PADS: NOTES IN THE KEY, ON THIS TRACK");
        static const char *const k[8] = {"LEFT","UP","RIGHT","DOWN","Y","X","A","B"}; for (int i = 0; i < 8; i++) { char b[12]; if (is_break(trk)) sprintf(b, "%d", i * brk_slices(trk) / 8 + 1); else if (trk < NDRUM) { track_name(i, b); b[7] = 0; } else sprintf(b, "%d", i + 1); fill(130 + i * 48, 388, 45, 52, CELL); textc(152 + i * 48, 394, 0, YELLOW, k[i]); textc(152 + i * 48, 416, 0, TEXT, b); } }
    draw_live();
    if (help) draw_help();
    if (confirm) { fill(130, 190, 380, 90, BG); box(130, 190, 380, 90, RED); textc(320, 208, 1, TEXT, confirm == 1 ? "SAVE OVER THIS SONG?" : "LEAVE THE CURRENT SONG?"); if (confirm == 2) textc(320, 228, 0, DIM, "ANYTHING NOT SAVED TO A SLOT IS LOST"); textc(320, 250, 1, YELLOW, "A = YES    B = NO"); }
    if (toast[0] && now - toast_t < 1800) { const int w = strlen(toast) * 8 + 24; fill(320 - w / 2, 422, w, 26, CREAM); textc(320, 427, 1, BG, toast); }
}
static void show(void) { if (!ren) return; SDL_UpdateTexture(tex, 0, fb, W * 4); SDL_RenderClear(ren); SDL_RenderCopy(ren, tex, 0, 0); SDL_RenderPresent(ren); }
static void progress(float f) { fill(120, 210, 400, 60, BG); box(120, 210, 400, 60, CREAM); textc(320, 218, 1, TEXT, "WRITING THE WAV FILE..."); fill(140, 246, 360, 10, CELL); fill(140, 246, 360 * f, 10, TEAL); show(); SDL_PumpEvents(); }

/* ------------------------------------------------------------------ actions */
static void listen(void) { const Step *s = cur(); if (trk < NDRUM) eng_cut(trk, s->on ? s->cut : home_cut(trk, col), s->on && s->rev); eng_trigger(trk, s->on ? s->note : trk < NDRUM || trk == T_NOISE ? 60 : s->note, 105, .25f); }
static void play_track(int t, int note, int vel) { lock(1); if (t < NDRUM && !is_break(trk)) eng_cut(t, 0, 0); eng_trigger(t, note, vel, .22f); lock(0); }
static void change(const ParamInfo *q, int16_t *v, int b)
{
    const int big = q->fmt == F_ENUM || q->max - q->min < 24 ? 1 : q->fmt == F_SEMI ? 12 : 10;
    int d = b == B_RIGHT ? 1 : b == B_LEFT ? -1 : b == B_UP ? big : -big; int x = *v + d; if (x < q->min) x = q->min; if (x > q->max) x = q->max; *v = x; dirty = 1;
}
static void edit_field(int f, int b)
{
    Step *s = cur(); const int syn = trk == T_SYN1 || trk == T_SYN2, up = b == B_UP || b == B_RIGHT, big = b == B_UP || b == B_DOWN; int d = up ? 1 : -1; dirty = 1;
    switch (f) {
    case 0: if (syn) s->note = scale_snap(s->note + (big ? d : 12 * d), d); else { int n = s->note + (big ? d : 12 * d); s->note = n < 36 ? 36 : n > 84 ? 84 : n; } listen(); break;
    case 1: { int v = s->vel + (big ? 10 : 2) * d; s->vel = v < 1 ? 1 : v > 127 ? 127 : v; break; }
    case 2: if (is_break(trk)) { const int n = brk_slices(trk); s->cut = (s->cut + (big && detail ? 4 * d : d) + n * 4) % n; listen(); } else if (trk >= NDRUM) { int v = s->len + d; s->len = v < 1 ? 1 : v > 16 ? 16 : v; } break;
    case 3: if (is_break(trk)) { s->rev = up; listen(); } else if (trk >= NDRUM) s->slide = up; break;
    case 4: { int v = s->prob + (big ? 10 : 5) * d; s->prob = v < 5 ? 5 : v > 100 ? 100 : v; break; }
    default: { int v = s->ratch + d; s->ratch = v < 1 ? 1 : v > 4 ? 4 : v; }
    }
}
static void select_track(int t) { trk = (t + NTRK) % NTRK; mx = trk; int n; rows_of(trk, &n); if (py >= n) py = n - 1; }
static void goto_pattern(int d)
{
    const int base = EV.queued >= 0 ? EV.queued : EV.pat, p = (base + d + NPAT) % NPAT;
    if (EV.playing && !PJ.songmode) EV.queued = p == EV.pat ? -1 : p; else if (!EV.playing) EV.pat = p; else { PJ.songmode = 0; EV.queued = p; }
    if (col >= PJ.pat[EV.pat].len * 16) col %= 16;
}
static void pad(int b)
{
    static const int8_t m[B_N] = { [B_LEFT]=0,[B_UP]=1,[B_RIGHT]=2,[B_DOWN]=3,[B_Y]=4,[B_X]=5,[B_A]=6,[B_B]=7 }; const int i = m[b]; int t = trk, note = 60, cut = 0;
    if (is_break(trk)) { cut = i * brk_slices(trk) / 8; lock(1); eng_cut(trk, cut, 0); lock(0); } else if (trk < NDRUM) t = i; else { note = scale_snap((trk == T_SYN1 ? 36 : 60) + PJ.g[G_ROOT] - (PJ.g[G_ROOT] > 6 ? 12 : 0), 1); for (int k = 0; k < i; k++) note = scale_snap(note + 1, 1); }
    if (PJ.g[G_AMB] && t < NDRUM && EV.playing) { play_track(t, note, 110); return; }
    play_track(t, note, 110);
    if (rec && EV.playing) { Step *s = &pat()->s[t][EV.pos]; step_default(t, s); s->on = 1; s->note = note; s->vel = 110; s->cut = cut; dirty = 1; }
}
static void roll(void)
{
    if (dice_row >= D_DENS) return;
    keep(); const int r = dice_row, a = amount;
    #define EACH(lo,hi) for (int t = lo; t < hi; t++) if (!lock_[t])
    if (r == D_PTRK) dice_pattern(trk, dens, a);
    if (r == D_PDRUM || r == D_PALL || r == D_WILD) EACH(0, NDRUM) dice_pattern(t, dens, a);
    if (r == D_PSYN || r == D_PALL || r == D_WILD) EACH(NDRUM, NTRK) dice_pattern(t, dens, a);
    if (r == D_STRK) dice_sound(trk, a);
    if (r == D_SALL || r == D_WILD) EACH(0, NTRK) dice_sound(t, a);
    if (r == D_KIT || r == D_WILD) dice_kit(lock_);
    if (r == D_FX || r == D_WILD) dice_fx(a);
    if (r == D_GLITCH) dice_glitch(dens, a);
    if (r == D_STRK) listen();
    say("ROLLED");
}
static void save_prefs(void) { FILE *f = fopen("projects/prefs", "w"); if (f) { fprintf(f, "%d %d %d\n", swapab, stickR, stickL); fclose(f); } }
static void autosave(void) { if (dirty && project_save("projects/autosave.g36")) dirty = 0; }
static int was_on, fresh, live_btn;                               /* live_btn: buttons now holding a glitch */
static void fresh_start(void)                                   /* working settings that are not part of a song go back to normal too */
{
    memset(EV.lock, 0, sizeof EV.lock); memset(preset, 0, sizeof preset); dens = 50; amount = 70; rec = 0; EV.glive = live_btn = 0;
    trk = col = mx = sc = px = py = fx_ = fy = gx = gy = gset = sx_ = sy_ = ex = ey = detail = dfield = dice_row = 0;
    lock(1); eng_reset_fx(); lock(0);
}
static void disk_go(void)                                       /* the choice was confirmed */
{
    lock(1); eng_stop(); lock(0); keep();
    if (dk < NSLOT) { if (!project_load(slot_path(dk))) { say("COULD NOT OPEN IT"); return; } say("SONG %02d OPENED", dk + 1); }
    else if (dk < NSLOT + NDEMO) { project_demo(dk - NSLOT); PJ.songmode = 1; say("PRESS START"); }
    else { lock(1); project_new(); lock(0); load_kit("kits/808"); say("EMPTY SONG"); }
    fresh_start(); scr = S_GRID; dirty = 1;
}
static void export_(void)
{
    char p[80]; time_t t = time(0); struct tm *m = localtime(&t); strftime(p, sizeof p, "exports/GROOVE %Y-%m-%d %H%M%S.wav", m);
    const int ok = export_wav(p, progress); if (ok) say("SAVED IN EXPORTS"); else say("COULD NOT WRITE THE FILE");
}
static void loaded(void)                                        /* a loop switches break mode on, and plays from step 1 if the track is empty */
{
    if (!is_loop(PJ.smp[trk])) { PJ.p[trk][P_BRK] = 0; say("LOADED ON TRACK %d", trk + 1); return; }
    PJ.p[trk][P_BRK] = 1; int any = 0; for (int k = 0; k < pat()->len * 16; k++) any |= pat()->s[trk][k].on;
    if (!any) { Step *s = &pat()->s[trk][0]; step_default(trk, s); s->on = 1; s->vel = 112; } say("BREAK MODE. SEE THE GRID");
}
static void next_preset(void) { keep(); if (is_bleep()) { say("%s", dice_bleep(trk)); listen(); return; } const int n = preset_count(trk); if (n) preset[trk] = preset_next(trk, preset[trk]); preset_apply(trk, preset[trk]); say("%s", preset_name(trk, preset[trk])); listen(); }

/* ------------------------------------------------------------------ buttons */
static void toggle(int g, const char *n) { PJ.g[g] ^= 1; if (g == G_AMB || g == G_EVON) { lock(1); if (g == G_EVON) evo_reset(); else if (PJ.g[G_AMB]) amb_new(rand()); lock(0); } dirty = 1; say("%s %s", n, PJ.g[g] ? "ON" : "OFF"); }
static void press(int b, int repeat)
{
    const int dpad = b <= B_RIGHT, face = b >= B_A && b <= B_Y;
    if (!repeat) { held[b] = 1; used[b] = 0; since[b] = now; }
    if (help) { if (!repeat) { help = 0; used[b] = 1; } return; }
    if (confirm) { if (b == B_A) { const int c = confirm; confirm = 0; used[B_A] = 1; if (c == 1) { if (project_save(slot_path(dk))) say("SAVED"); else say("COULD NOT SAVE"); } else disk_go(); } else if (b == B_B) confirm = 0; return; }
    if (held[B_SEL] && b != B_SEL) { used[B_SEL] = 1; if (repeat && !dpad && b != B_L1 && b != B_R1) return;
        switch (b) {
        case B_LEFT: goto_pattern(-1); break; case B_RIGHT: goto_pattern(1); break; case B_UP: select_track(trk - 1); break; case B_DOWN: select_track(trk + 1); break;
        case B_A: clip = *pat(); has_clip = 1; used[B_A] = 1; say("PATTERN COPIED"); break; case B_B: if (has_clip) { keep(); *pat() = clip; say("PASTED"); } else say("NOTHING COPIED YET"); break;
        case B_X: keep(); dice_pattern(trk, dens, amount); say("NEW PATTERN"); break; case B_Y: keep(); dice_sound(trk, amount); listen(); say("NEW SOUND"); break;
        case B_L2: undo(); break; case B_R2: keep(); if (scr == S_GLITCH) { memset(pat()->gl, 0, sizeof pat()->gl); say("GLITCH BLOCKS CLEARED"); break; } for (int i = 0; i < NSTEP; i++) step_default(trk, &pat()->s[trk][i]); say("TRACK CLEARED"); break;
        case B_L1: if (PJ.g[G_BPM] > 40) PJ.g[G_BPM]--; dirty = 1; break; case B_R1: if (PJ.g[G_BPM] < 240) PJ.g[G_BPM]++; dirty = 1; break;
        } return; }
    if (held[B_L2] && scr == S_GLITCH && (dpad || face)) { static const int8_t m[B_N] = { [B_LEFT]=0,[B_UP]=1,[B_RIGHT]=2,[B_DOWN]=3,[B_Y]=4,[B_X]=5,[B_A]=6,[B_B]=7 };
        if (!repeat) { EV.glive |= 1 << m[b]; if (!PJ.g[G_GLON]) PJ.g[G_GLON] = 1; used[b] = used[B_L2] = 1; live_btn |= 1 << b; } return; }
    const int tracks_on_l2 = scr == S_SOUND || scr == S_KITS;
    if (held[B_L2] && !tracks_on_l2 && (dpad || face)) { if (!repeat) { if (rec && EV.playing && !used[B_L2]) keep(); pad(b); used[b] = used[B_L2] = 1; } return; }
    if (b == B_L1 || b == B_R1) { scr = (scr + (b == B_L1 ? S_N - 1 : 1)) % S_N; detail = 0; if (scr == S_KITS) { nfold = scan_folders(folds, MAXFOLD - 1); if (ka >= nfold) ka = 0; open_folder(); } return; }
    if (repeat && !dpad) return;
    if (b == B_START) { lock(1); if (EV.playing) eng_stop(); else { if (scr == S_SONG) EV.songpos = sc; eng_play(scr == S_SONG ? 1 : scr == S_GRID ? 0 : PJ.songmode); } lock(0); return; }
    if (tracks_on_l2 && (b == B_L2 || b == B_R2)) { select_track(trk + (b == B_L2 ? -1 : 1)); return; }
    if (b == B_R2 && scr == S_GRID) { rec = !rec; say(rec ? "RECORD ON: HOLD L2 AND PLAY" : "RECORD OFF"); return; }
    if (dpad && held[B_A] && !used[B_A] && scr != S_DISK && scr != S_KITS) used[B_A] = scr == S_GRID || (scr == S_GLITCH && !gset) ? 1 : (keep(), 1);
    const int dx = b == B_RIGHT ? 1 : b == B_LEFT ? -1 : 0, dy = b == B_DOWN ? 1 : b == B_UP ? -1 : 0;

    switch (scr) {
    case S_GRID: { const int len = pat()->len * 16; if (col >= len) col = len - 1;
        if (dpad && held[B_A]) { if (detail) edit_field(dfield, b); else if (cur()->on) edit_field(dx ? (trk < NDRUM ? 5 : 2) : (is_break(trk) ? 2 : trk == T_SYN1 || trk == T_SYN2 ? 0 : 1), b); }
        else if (dpad && detail && dx) dfield = (dfield + dx + 6) % 6;
        else if (dpad) { col = (col + dx + len) % len; if (dy) select_track(trk + dy); }
        else if (b == B_A) { keep(); was_on = cur()->on; fresh = !was_on; if (fresh) { Step *s = cur(); if (trk == T_SYN1 || trk == T_SYN2) { for (int k = 1; k < len; k++) { const Step *q = &pat()->s[trk][(col - k + len) % len]; if (q->on) { s->note = q->note; break; } } } if (is_break(trk)) s->cut = home_cut(trk, col); s->on = 1; if (!EV.playing) listen(); } }
        else if (b == B_B) listen(); else if (b == B_X) detail = !detail; else if (b == B_Y) { PJ.mute[trk] ^= 1; dirty = 1; }
        break; }
    case S_SOUND: { int n; const Row *r = rows_of(trk, &n);
        if (dpad && held[B_A]) { const int p = r[py].p[px]; if (p >= 0) { change(&PI[p], &PJ.p[trk][p], b); if (!EV.playing && !repeat) listen(); } }
        else if (dpad) { px = (px + dx + 6) % 6; py = (py + dy + n) % n; }
        else if (b == B_B) listen(); else if (b == B_X) next_preset(); else if (b == B_Y) { const int p = r[py].p[px]; if (p >= 0) { keep(); const int16_t o = PI[p].def; PJ.p[trk][p] = trk < NDRUM && p == P_DECAY ? 127 : o; } }
        break; }
    case S_FX: { const int p = rows_fx[fy].p[fx_];
        if (dpad && held[B_A]) { if (p == G_STEPS) { int v = pat()->len + (dx + dy * -1 > 0 ? 1 : -1); if (v >= 1 && v <= 4) { if (v > pat()->len) for (int t = 0; t < NTRK; t++) { int any = 0; for (int k = 0; k < 16; k++) any |= pat()->s[t][(v - 1) * 16 + k].on; if (!any) memcpy(&pat()->s[t][(v - 1) * 16], &pat()->s[t][0], sizeof(Step) * 16); } pat()->len = v; } dirty = 1; } else change(&GI[p], &PJ.g[p], b); }
        else if (dpad) { fx_ = (fx_ + dx + 6) % 6; fy = (fy + dy + 4) % 4; } else if (b == B_Y && p != G_STEPS) { keep(); PJ.g[p] = GI[p].def; } else if (b == B_B) listen();
        break; }
    case S_MIX: if (dpad && held[B_A]) { if (mx == NTRK) { if (dy) { int16_t *v = &PJ.g[G_VOLUME]; const int x = *v - dy * 4; *v = x < 0 ? 0 : x > 127 ? 127 : x; } } else { int16_t *v = &PJ.p[mx][dy ? P_LEVEL : P_PAN]; int x = *v + (dy ? -dy * 4 : dx * 8); const ParamInfo *q = &PI[dy ? P_LEVEL : P_PAN]; *v = x < q->min ? q->min : x > q->max ? q->max : x; } dirty = 1; }
        else if (dpad && dx) { mx = (mx + dx + NTRK + 1) % (NTRK + 1); if (mx < NTRK) trk = mx; } else if (mx < NTRK && b == B_Y) { PJ.mute[mx] ^= 1; dirty = 1; } else if (mx < NTRK && b == B_X) { PJ.solo[mx] ^= 1; dirty = 1; } else if (b == B_B && mx < NTRK) listen();
        break;
    case S_DICE: if (dpad && held[B_A] && dice_row >= D_DENS) { int *v = dice_row == D_DENS ? &dens : &amount; *v += dx * 5 - dy * 10; if (*v < 5) *v = 5; if (*v > 100) *v = 100; }
        else if (dpad && dx && dice_row >= D_DENS) { int *v = dice_row == D_DENS ? &dens : &amount; *v += dx * 5; if (*v < 5) *v = 5; if (*v > 100) *v = 100; }
        else if (dpad) { if (dy) dice_row = (dice_row + dy + D_N) % D_N; else select_track(trk + dx); }
        else if (b == B_A) roll(); else if (b == B_X) undo(); else if (b == B_Y) lock_[trk] ^= 1; else if (b == B_B) listen();
        break;
    case S_GLITCH: { uint8_t (*g)[16] = pat()->gl;
        if (gset) { const int gp = sy_ == 1; const ParamInfo *q = gp ? &GI[G_GLON + sx_] : &LI[gy][sx_]; int16_t *v = gp ? &PJ.g[G_GLON + sx_] : &PJ.lp[gy][sx_];
            if (dpad && held[B_A]) change(q, v, b); else if (dpad) { if (dx) sx_ = (sx_ + dx + 4) % 4; if (dy) sy_ ^= 1; } else if (b == B_X) gset = 0; else if (b == B_B) toggle(G_GLON, "GLITCH"); else if (b == B_Y) { keep(); *v = q->def; }
            break; }
        if (dpad && held[B_A]) { int k = gx; while (k > 0 && !g[gy][k]) k--; if (g[gy][k] && k + g[gy][k] > gx) { int n = g[gy][k] + dx + (dy ? -dy * 4 : 0), top = 16 - k; for (int i = k + 1; i < 16; i++) if (g[gy][i]) { top = i - k; break; } g[gy][k] = n < 1 ? 1 : n > top ? top : n; dirty = 1; } }
        else if (dpad) { gx = (gx + dx + 16) % 16; gy = (gy + dy + NLANE) % NLANE; }
        else if (b == B_A) { keep(); int k = gx; while (k > 0 && !g[gy][k]) k--; was_on = 0; if (g[gy][k] && k + g[gy][k] > gx) { gx = k; was_on = 1; } else g[gy][gx] = 1; }
        else if (b == B_X) gset = 1; else if (b == B_B) toggle(G_GLON, "GLITCH"); else if (b == B_Y) { keep(); dice_glitch(dens, amount); say("NEW GLITCHES"); }
        break; }
    case S_EVO: { const int p = rows_evo[ey].p[ex];
        if (dpad && held[B_A]) { if (p >= 0 && GI[p].max == 1) { if (!repeat) toggle(p, GI[p].name); } else if (p >= 0) change(&GI[p], &PJ.g[p], b); }
        else if (dpad) { ex = (ex + dx + 6) % 6; ey = (ey + dy + 3) % 3; }
        else if (b == B_B) { lock(1); evo_reset(); lock(0); say("BACK TO YOUR ORIGINAL"); }
        else if (b == B_X) { if (!PJ.g[G_EVON]) say("EVOLVE IS OFF"); else { keep(); lock(1); evo_keep(); lock(0); say("KEPT. THIS IS THE ORIGINAL NOW"); } }
        else if (b == B_Y) { lock(1); amb_new(rand()); lock(0); if (!PJ.g[G_AMB]) toggle(G_AMB, "AMBIENT"); else say("A NEW PIECE"); }
        break; }
    case S_SONG: { int n = 0; while (n < NSONG && PJ.song[n] >= 0) n++;
        if (dpad && held[B_A] && sc < n) { const int v = (PJ.song[sc] + dx - dy * 4 + NPAT * 4) % NPAT; PJ.song[sc] = v; dirty = 1; }
        else if (dpad) { sc += dx + dy * 16; if (sc < 0) sc = 0; if (sc > n) sc = n; if (sc > NSONG - 1) sc = NSONG - 1; }
        else if (b == B_A && sc >= n && n < NSONG) { keep(); PJ.song[n] = n ? PJ.song[n - 1] : EV.pat; sc = n; used[B_A] = 1; }
        else if (b == B_X && n < NSONG && sc < n) { keep(); memmove(&PJ.song[sc + 1], &PJ.song[sc], NSONG - sc - 1); } else if (b == B_Y && sc < n && n > 1) { keep(); memmove(&PJ.song[sc], &PJ.song[sc + 1], NSONG - sc - 1); PJ.song[NSONG - 1] = -1; }
        break; }
    case S_KITS: if (dpad) { if (dx) kcol = dx > 0 && nfile; else if (!kcol && nfold) { ka = (ka + dy + nfold) % nfold; kb = 0; open_folder(); } else if (kcol && nfile) { kb = (kb + dy + nfile) % nfile; if (!EV.playing && !repeat && load_sample(NDRUM, files[kb].path)) { lock(1); eng_preview(); lock(0); } } }
        else if (b == B_A && !kcol && nfold && all_loops()) { kcol = 1; say("THESE ARE LOOPS: PICK ONE"); }
        else if (b == B_A && !kcol && nfold) { keep(); const int g = load_kit(folds[ka].path); if (g) for (int t = 0; t < NDRUM; t++) PJ.p[t][P_BRK] = 0; if (g) say("%d SOUNDS LOADED", g); else { nund--; free(und[nund]); say("NO WAV FILES IN THERE"); } }
        else if (b == B_A && kcol && nfile) { if (trk >= NDRUM) say("PICK A DRUM TRACK WITH L2 / R2"); else { keep(); if (load_sample(trk, files[kb].path)) { loaded(); if (!EV.playing) { lock(1); eng_cut(trk, 0, 0); eng_trigger(trk, 60, 105, .25f); lock(0); } } else say("CAN'T READ THIS FILE"); } }
        else if (b == B_B && kcol && nfile) { if (load_sample(NDRUM, files[kb].path)) { lock(1); eng_preview(); lock(0); } else say("CAN'T READ THIS FILE"); }
        break;
    default: if (dpad) { if (dx) dk = dk < NSLOT ? (dx > 0 ? NSLOT + (dk < DISK_N - NSLOT ? dk : DISK_N - NSLOT - 1) : dk) : dx < 0 ? dk - NSLOT : dk; else dk = (dk + dy + DISK_N) % DISK_N; }
        else if (b == B_X && dk < NSLOT) { if (!access(slot_path(dk), R_OK)) confirm = 1; else if (project_save(slot_path(dk))) say("SAVED"); else say("COULD NOT SAVE"); }
        else if (b == B_A) { used[B_A] = 1; if (dk < NSLOT) { if (!access(slot_path(dk), R_OK)) confirm = 2; else say("EMPTY SLOT. X SAVES HERE"); } else if (dk <= NSLOT + NDEMO) confirm = 2; else if (dk == NSLOT + NDEMO + 1) export_(); else if (dk == NSLOT + NDEMO + 2) { swapab ^= 1; save_prefs(); } else if (dk == NSLOT + NDEMO + 3) { stickR = (stickR + 1) % NSTICK; save_prefs(); } else if (dk == NSLOT + NDEMO + 4) { stickL = (stickL + 1) % NSTICK; save_prefs(); } else quit = 1; }
    }
}
static void release(int b)
{
    held[b] = 0;
    if (live_btn >> b & 1) { static const int8_t m[B_N] = { [B_LEFT]=0,[B_UP]=1,[B_RIGHT]=2,[B_DOWN]=3,[B_Y]=4,[B_X]=5,[B_A]=6,[B_B]=7 }; EV.glive &= ~(1 << m[b]); live_btn &= ~(1 << b); return; }
    if (b == B_A && !used[B_A] && !help && !confirm) {          /* a tap on an ON/OFF setting flips it */
        if (scr == S_GLITCH && !gset && was_on) { pat()->gl[gy][gx] = 0; was_on = 0; dirty = 1; }
        if (scr == S_GLITCH && gset && sy_ == 1 && sx_ == 0) toggle(G_GLON, "GLITCH");
        if (scr == S_EVO) { const int p = rows_evo[ey].p[ex]; if (p >= 0 && GI[p].max == 1) toggle(p, GI[p].name); }
    }
    if (b == B_SEL && !used[B_SEL]) help = !help;
    if (b == B_A && scr == S_GRID && !used[B_A] && was_on && !detail && !help) { cur()->on = 0; was_on = 0; dirty = 1; }
    if (b == B_A && scr == S_GRID && detail && !used[B_A] && was_on) { cur()->on = 0; was_on = 0; }
}
static void repeats(void)
{
    static Uint32 last; if (now - last < 65) return;
    for (int b = 0; b < B_N; b++) if (held[b] && (b <= B_RIGHT || (held[B_SEL] && (b == B_L1 || b == B_R1))) && now - since[b] > 320) { press(b, 1); last = now; }
    if (held[B_SEL] && held[B_START]) { if (now - since[B_START] > 900 && now - since[B_SEL] > 900) quit = 1; }
}

/* ------------------------------------------------------------------ SDL: sound, pads, window */
static void audio_cb(void *u, Uint8 *s, int len)
{
    (void)u; static float b[8192]; int16_t *o = (int16_t *)s; int n = len / 4;
    while (n > 0) { const int k = n > 4096 ? 4096 : n; eng_render(b, k); for (int i = 0; i < k * 2; i++) *o++ = b[i] * 32767; n -= k; }
}
static SDL_GameController *gc; static SDL_Joystick *js; static float ax[4];
static int swap(int b) { if (swapab) { if (b == B_A) return B_B; if (b == B_B) return B_A; if (b == B_X) return B_Y; if (b == B_Y) return B_X; } return b; }
static int gc_btn(int b)
{
    switch (b) {                                                /* SDL names buttons by place, Xbox style; the R36S has A on the right */
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return B_UP; case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return B_DOWN; case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return B_LEFT; case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return B_RIGHT;
    case SDL_CONTROLLER_BUTTON_B: return swap(B_A); case SDL_CONTROLLER_BUTTON_A: return swap(B_B); case SDL_CONTROLLER_BUTTON_Y: return swap(B_X); case SDL_CONTROLLER_BUTTON_X: return swap(B_Y);
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return B_L1; case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return B_R1; case SDL_CONTROLLER_BUTTON_BACK: return B_SEL; case SDL_CONTROLLER_BUTTON_START: return B_START; }
    return -1;
}
static int js_btn(int b) { static const int m[] = { B_A, B_B, B_Y, B_X, B_L1, B_R1, B_L2, B_R2, B_UP, B_DOWN, B_LEFT, B_RIGHT, B_SEL, B_START }; return b >= 0 && b < 14 ? swap(m[b]) : -1; }
static int key_btn(int k)
{
    switch (k) { case SDLK_UP: return B_UP; case SDLK_DOWN: return B_DOWN; case SDLK_LEFT: return B_LEFT; case SDLK_RIGHT: return B_RIGHT; case SDLK_x: return B_A; case SDLK_z: return B_B; case SDLK_s: return B_X; case SDLK_a: return B_Y;
    case SDLK_q: return B_L1; case SDLK_w: return B_R1; case SDLK_1: return B_L2; case SDLK_2: return B_R2; case SDLK_BACKSPACE: return B_SEL; case SDLK_RETURN: return B_START; } return -1;
}
static void button(int b, int down) { if (b < 0) return; if (down && !held[b]) press(b, 0); else if (!down && held[b]) release(b); }
static void sticks(void)
{
    float v[4]; for (int i = 0; i < 4; i++) { const float a = fabsf(ax[i]); v[i] = a < .2f ? 0 : (a - .2f) / .8f * (ax[i] < 0 ? -1 : 1); if (v[i] > 1) v[i] = 1; if (v[i] < -1) v[i] = -1; }
    float o[NSTICK][2] = {{0}};
    for (int s = 0; s < 2; s++) { float *q = o[s ? stickR : stickL]; q[0] += v[s * 2]; q[1] -= v[s * 2 + 1]; }     /* up is positive */
    EV.ltrk = trk; EV.cx = o[0][0]; EV.cy = o[0][1]; EV.sx = o[1][0]; EV.sy = -o[1][1]; EV.lx = o[2][0]; EV.ly = o[2][1];
}
static void stick_keep(void)                                    /* a click makes the bent filter the new setting */
{
    if (fabsf(EV.cx) < .02f && fabsf(EV.cy) < .02f) return;
    keep(); int c = PJ.p[trk][P_CUTOFF] + EV.cx * 60, r = PJ.p[trk][P_RESO] + EV.cy * 90; if (!PJ.p[trk][P_VCF]) PJ.p[trk][P_VCF] = 1;
    PJ.p[trk][P_CUTOFF] = c < 0 ? 0 : c > 127 ? 127 : c; PJ.p[trk][P_RESO] = r < 0 ? 0 : r > 127 ? 127 : r; say("FILTER KEPT");
}
static void open_pad(int i)
{
    if (SDL_IsGameController(i)) { if (!gc) { gc = SDL_GameControllerOpen(i); if (gc) printf("controller: %s\n", SDL_GameControllerName(gc)); } }
    else if (!js) { js = SDL_JoystickOpen(i); if (js) printf("joystick without a mapping: %s, %d buttons\n", SDL_JoystickName(js), SDL_JoystickNumButtons(js)); }
}
static void events(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) switch (e.type) {
        case SDL_QUIT: quit = 1; break;
        case SDL_KEYDOWN: if (!e.key.repeat) button(key_btn(e.key.keysym.sym), 1); break; case SDL_KEYUP: button(key_btn(e.key.keysym.sym), 0); break;
        case SDL_JOYDEVICEADDED: open_pad(e.jdevice.which); break;
        case SDL_CONTROLLERBUTTONDOWN: if (e.cbutton.button == SDL_CONTROLLER_BUTTON_RIGHTSTICK || e.cbutton.button == SDL_CONTROLLER_BUTTON_LEFTSTICK) stick_keep(); button(gc_btn(e.cbutton.button), 1); break; case SDL_CONTROLLERBUTTONUP: button(gc_btn(e.cbutton.button), 0); break;
        case SDL_CONTROLLERAXISMOTION: { const int a = e.caxis.axis; const float v = e.caxis.value / 32767.f; if (a < 4) ax[a] = v; else button(a == SDL_CONTROLLER_AXIS_TRIGGERLEFT ? B_L2 : B_R2, v > .4f); break; }
        case SDL_JOYBUTTONDOWN: if (!gc && (e.jbutton.button == 14 || e.jbutton.button == 15)) stick_keep(); if (!gc) button(js_btn(e.jbutton.button), 1); break; case SDL_JOYBUTTONUP: if (!gc) button(js_btn(e.jbutton.button), 0); break;
        case SDL_JOYAXISMOTION: if (!gc && e.jaxis.axis < 4) ax[e.jaxis.axis] = e.jaxis.value / 32767.f; break;
        case SDL_JOYHATMOTION: if (!gc) { const int h = e.jhat.value; button(B_UP, h & SDL_HAT_UP); button(B_DOWN, h & SDL_HAT_DOWN); button(B_LEFT, h & SDL_HAT_LEFT); button(B_RIGHT, h & SDL_HAT_RIGHT); } break;
    }
}

/* ---- a script instead of a person, for tests: "tap A", "down L2", "up L2", "wait 500", "stick rx -1", "shot x.bmp" */
static void run_script(const char *path)
{
    static const char *const bn[B_N] = {"UP","DOWN","LEFT","RIGHT","A","B","X","Y","L1","R1","L2","R2","SEL","START"}; static float b[8192];
    FILE *f = fopen(path, "r"), *w = 0; char ln[300], a[20], c[200]; Uint32 t = 1000; now = t;
    while (f && fgets(ln, sizeof ln, f)) { a[0] = c[0] = 0; if (sscanf(ln, "%19s %199[^\n]", a, c) < 1) continue; int ms = 0, k = -1; for (int i = 0; i < B_N; i++) if (!strcmp(bn[i], c)) k = i;
        if (!strcmp(a, "tap") && k >= 0) { button(k, 1); button(k, 0); ms = 20; } else if (!strcmp(a, "down")) button(k, 1); else if (!strcmp(a, "up")) button(k, 0);
        else if (!strcmp(a, "wait")) ms = atoi(c); else if (!strcmp(a, "stick")) { char s[4]; float v; if (sscanf(c, "%3s %f", s, &v) == 2) { ax[(s[0] == 'r') * 2 + (s[1] == 'y')] = v; sticks(); } }
        else if (!strcmp(a, "rec")) { if (w) fclose(w); w = c[0] ? fopen(c, "wb") : 0; }
        else if (!strcmp(a, "shot")) { draw(); SDL_Surface *s = SDL_CreateRGBSurfaceFrom(fb, W, H, 32, W * 4, 0xFF0000, 0xFF00, 0xFF, 0); SDL_SaveBMP(s, c); SDL_FreeSurface(s); }
        while (ms > 0) { eng_render(b, 441); if (w) fwrite(b, 8, 441, w); ms -= 10; t += 10; now = t; repeats(); } }
    if (w) fclose(w); if (f) fclose(f);
}

static int SDLCALL make_rave(void *u) { (void)u; os_init(); return 0; }

int main(int argc, char **argv)
{
    setvbuf(stdout, 0, _IOLBF, 0); srand(time(0)); audio_lock = lock;
    mkdir("projects", 0755); mkdir("samples", 0755); mkdir("exports", 0755);
    eng_init(); project_new(); load_kit("kits/808");
    { FILE *f = fopen("projects/prefs", "r"); int a, b, c; if (f) { if (fscanf(f, "%d %d %d", &a, &b, &c) == 3) { swapab = !!a; stickR = (unsigned)b % NSTICK; stickL = (unsigned)c % NSTICK; } fclose(f); } }
    if (argc > 2 && (!strcmp(argv[1], "--script") || !strcmp(argv[1], "--bench"))) os_init();
    else { SDL_Thread *th = SDL_CreateThread(make_rave, "rave", 0); if (th) SDL_DetachThread(th); else os_init(); }       /* takes a second, so not while you wait */
    if (argc > 2 && !strcmp(argv[1], "--script")) { srand(7); project_demo(0); run_script(argv[2]); return 0; }
    if (!project_load("projects/autosave.g36")) { project_demo(0); PJ.songmode = 1; help = 1; }
    if (argc > 2 && !strcmp(argv[1], "--bench")) { static float b[1024]; EV.songpos = 0; project_demo(argc > 3 ? atoi(argv[3]) : 3); eng_play(1); Uint64 a = SDL_GetPerformanceCounter(); const int n = atoi(argv[2]) * SR / 512; for (int i = 0; i < n; i++) eng_render(b, 512); printf("%.2f%% of one core\n", 100.0 * (SDL_GetPerformanceCounter() - a) / SDL_GetPerformanceFrequency() / atoi(argv[2])); return 0; }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER)) { printf("SDL: %s\n", SDL_GetError()); return 1; }
    const int windowed = argc > 1 && !strcmp(argv[1], "--window");
    win = SDL_CreateWindow("GROOVE-36", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W, H, windowed ? SDL_WINDOW_RESIZABLE : SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (win) ren = SDL_CreateRenderer(win, -1, 0); if (!ren) { printf("screen: %s\n", SDL_GetError()); return 1; }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest"); SDL_RenderSetLogicalSize(ren, W, H); SDL_ShowCursor(0);
    tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB888, SDL_TEXTUREACCESS_STREAMING, W, H);
    SDL_AudioSpec want = { .freq = SR, .format = AUDIO_S16SYS, .channels = 2, .samples = 512, .callback = audio_cb }, got;
    adev = SDL_OpenAudioDevice(0, 0, &want, &got, 0); if (!adev) { printf("sound: %s\n", SDL_GetError()); say("NO SOUND DEVICE"); } else { printf("sound: %d Hz, buffer %d\n", got.freq, got.samples); SDL_PauseAudioDevice(adev, 0); }
    Uint32 drawn = 0, saved = SDL_GetTicks();
    while (!quit) {
        now = SDL_GetTicks(); events(); repeats(); sticks();
        if (now - drawn >= 33) { drawn = now; draw(); show(); }
        if (now - saved > 20000 && !EV.playing) { saved = now; autosave(); }   /* never while playing: a slow card could stall us */
        SDL_Delay(4);
    }
    dirty = 1; autosave();
    if (adev) SDL_CloseAudioDevice(adev);
    SDL_Quit(); return 0;
}
