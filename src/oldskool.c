/* Instruments of the old samplers. GPL-3.0-or-later.
 *
 * Piano: each string is a row of sine waves, slightly out of tune with each other as in a real one (a stiff string's overtones are sharp), the high
 * ones dying away first; three strings to a note, a knock from the hammer. That is a clean piano. What makes it sound like a 1990 record is what we
 * do next: push it too hard, keep only 22,050 readings a second and only 8 bits for each, and play other notes by running it faster or slower.
 *
 * Arpeggio synth: two buzzing waves a hair apart, plucked, so the bright part goes first. Kept to 8 bits too, but not pushed.
 *
 * The others: hoover (a stack of buzzing waves that swoops up to its note), rave stab and orchestra hit (one recording of a minor chord, moved up and
 * down), Reese bass (three waves a hair apart, churning), house organ, choir, dub siren. Those that can be held repeat a piece of one or two seconds.
 * Every wave in it goes round a whole number of times, so the join cannot be heard.
 *
 * One file for two programs, GROOVE-36 and X3 Wrapper: see oldskool.h.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "oldskool.h"
#define SR 44100
#define OSR 22050
#define ZONES 7                                                     /* a sample every 6 semitones, from 42 */
#define LEN (OSR * 2)
#define NV 20
static float *smp[OS_N][ZONES]; static float fix_[OS_N][ZONES]; float os_level = 1;
/* base: note of the first sample; one: a single sample for all notes; len, loop: readings in all, and in the piece that repeats (0 = plays once);
   gain; k0, k1: how bright, soft and hard; ds, rs: to delay and reverb (X3 Wrapper) */
static const struct { int base, one, len, loop; float gain, k0, k1, ds, rs; } INS[OS_N] = {
 [OS_PIANO]  = { 42, 0, LEN, 0, 1, .16f, .34f, .16f, .30f }, [OS_ARP] = { 42, 0, LEN, 0, 1.7f, .05f, .32f, .42f, .22f },
 [OS_HOOVER] = { 42, 0, OSR * 8 / 5, OSR, .75f, .30f, .45f, .22f, .30f }, [OS_STAB] = { 57, 1, OSR * 6 / 5, 0, 1.05f, .25f, .50f, .30f, .26f },
 [OS_REESE]  = { 24, 0, OSR * 5 / 2, OSR * 2, .95f, .30f, .40f, 0, .06f }, [OS_ORGAN] = { 36, 0, OSR * 3 / 2, OSR, .80f, .25f, .45f, .10f, .16f },
 [OS_HIT]    = { 57, 1, OSR * 8 / 5, 0, 2.0f, .30f, .55f, .15f, .40f }, [OS_CHOIR] = { 48, 0, OSR * 3, OSR * 2, 1.35f, .22f, .35f, .25f, .60f },
 [OS_SIREN]  = { 69, 1, OSR, OSR, .62f, .30f, .40f, .75f, .30f } };
static struct voice { const float *s; int len, loop; float ds, rs;  float pos, step, amp, l, r, lp, lpk, env, rel; int left, on; } vo[NV];

static void piano(int z)
{
    const int note = 42 + z * 6; const float f0 = 440 * powf(2, (note - 69) / 12.f), B = .00012f * powf(2, (note - 42) / 9.f); float *o = calloc(LEN, sizeof *o); if (!o) return;
    static const float det[3] = { -.00055f, 0, .00075f };
    for (int st = 0; st < 3; st++) for (int k = 1; k <= 28; k++) {
        const float f = k * f0 * (1 + det[st]) * sqrtf(1 + B * k * k); if (f > OSR * .47f) break;
        const float strike = fabsf(sinf(3.14159f * k / 7.6f)) + .12f, a = strike * powf(k, -.85f) * (k == 1 ? .8f : 1), t = (note < 60 ? 1.7f : 1.25f) / (1 + .22f * k) + .06f;       /* where the hammer hits decides which overtones ring */
        const double w = 6.283185307 * f / OSR, c = 2 * cos(w); double y1 = sin(-w + st * 1.3 + k * .7), y2 = sin(-2 * w + st * 1.3 + k * .7); const float d1 = expf(-1 / (t * OSR)), d2 = expf(-1 / (t * .25f * OSR)); float e1 = .45f * a, e2 = .55f * a;      /* a quick drop, then a slow one */
        for (int i = 0; i < LEN; i++) { const double y = c * y1 - y2; y2 = y1; y1 = y; o[i] += (float)y * (e1 + e2); e1 *= d1; e2 *= d2; }
    }
    unsigned r = 1234 + z; float n1 = 0; for (int i = 0; i < OSR / 25; i++) { r = r * 1664525u + 1013904223u; n1 += ((int)r / 2147483648.f - n1) * .35f; o[i] += n1 * 1.6f * expf(-i / (OSR * .006f)); }
    float pk = 0; for (int i = 0; i < LEN; i++) if (fabsf(o[i]) > pk) pk = fabsf(o[i]);
    for (int i = 0; i < LEN; i++) { float x = tanhf(o[i] / pk * 3.4f) * .97f; const float in = i < 12 ? i / 12.f : 1, out = i > LEN - 2000 ? (LEN - i) / 2000.f : 1; o[i] = roundf(x * in * out * 110) / 110; }      /* too loud on purpose, then 8 bits */
    __atomic_store_n(&smp[OS_PIANO][z], o, __ATOMIC_RELEASE);
}
static void arp(int z)
{
    const float f0 = 440 * powf(2, (42 + z * 6 - 69) / 12.f); float *o = calloc(LEN, sizeof *o), pk = 0; if (!o) return;
    for (int st = 0; st < 2; st++) for (int k = 1; k <= 24; k++) { const float f = k * f0 * (st ? 1.0035f : .9975f); if (f > 7000) break;
        const double w = 6.283185307 * f / OSR, c = 2 * cos(w); double y1 = sin(st * 2.1), y2 = sin(st * 2.1 - w); float e = (k % 2 ? 1 : .55f) / k; const float d = expf(-1 / ((.05f + .42f / (1 + .35f * k)) * OSR));
        for (int i = 0; i < LEN; i++) { const double y = c * y1 - y2; y2 = y1; y1 = y; o[i] += (float)y * e; e *= d; } }
    for (int i = 0; i < LEN; i++) if (fabsf(o[i]) > pk) pk = fabsf(o[i]);
    for (int i = 0; i < LEN; i++) o[i] = roundf(tanhf(o[i] / pk * 1.4f) * (i < 40 ? i / 40.f : 1) * 120) / 120; __atomic_store_n(&smp[OS_ARP][z], o, __ATOMIC_RELEASE);
}
/* ---- the waves the others are made of */
static float blep(double p, double d) { if (p < d) { const float t = p / d; return t + t - t * t - 1; } if (p > 1 - d) { const float t = (p - 1) / d; return t * t + t + t + 1; } return 0; }      /* rounds off the jump: less fizz */
static float saw(double *ph, double d) { const float y = 2 * *ph - 1 - blep(*ph, d); if ((*ph += d) >= 1) *ph -= 1; return y; }
static float pulse(double *ph, double d, float w) { double q = *ph + w; if (q >= 1) q -= 1; const float y = 2 * *ph - 1 - blep(*ph, d) - (2 * q - 1 - blep(q, d)); if ((*ph += d) >= 1) *ph -= 1; return y; }
typedef struct { float a, b; } Two;                                  /* a filter: low or band */
static float filt(Two *s, float x, float hz, float damp, int band) { const float g = tanf(3.14159f * (hz > 9500 ? 9500 : hz) / OSR), h = 1 / (1 + g * (g + damp)), v3 = x - s->b, v1 = h * (s->a + g * v3), v2 = s->b + g * v1; s->a = 2 * v1 - s->a; s->b = 2 * v2 - s->b; return band ? v1 * damp : v2; }
static unsigned seed_ = 77; static float noise(void) { seed_ = seed_ * 1664525u + 1013904223u; return (int)seed_ / 2147483648.f; }
static float semi(float n) { return powf(2, n / 12); }
static void finish(int in, int z, float *o, float push, float levels)     /* loudest part to 1, too loud on purpose, then few steps */
{
    const int n = INS[in].len, loop = INS[in].loop; float dc = 0, pk = 1e-6f; for (int i = n - (loop ? loop : n); i < n; i++) dc += o[i]; dc /= loop ? loop : n;
    for (int i = 0; i < n + 2; i++) { o[i] -= loop ? dc : 0; if (fabsf(o[i]) > pk) pk = fabsf(o[i]); }
    for (int i = 0; i < n + 2; i++) { const float in_ = i < 30 && loop != n ? i / 30.f : 1, out = !loop && i > n - 2000 ? (n - i > 0 ? (n - i) / 2000.f : 0) : 1; o[i] = roundf(tanhf(o[i] / pk * push) * in_ * out * levels) / levels; }
    __atomic_store_n(&smp[in][z], o, __ATOMIC_RELEASE);                /* complete before anyone may play it: this can run beside the sound */
}
static float *room(int in) { return calloc(INS[in].len + 2, sizeof(float)); }
static float whole(int in, int z, float to) { const float f = 440 * semi(INS[in].base + z * 6 - 69), q = roundf(f / to) * to; fix_[in][z] = f / q; return q; }      /* the nearest pitch that fits the repeat; the difference is made up when it plays */

static void hoover(int z)
{
    float *o = room(OS_HOOVER); if (!o) return; const float f = whole(OS_HOOVER, z, 2), apart = f * .0055f < 1 ? 1 : roundf(f * .0055f); double p[7] = { .1, .73, .38, .91, .55, .2, .6 }; float hp = 0;
    for (int i = 0; i < INS[OS_HOOVER].len + 2; i++) { const float t = (float)i / OSR, up = t < .5f ? semi(-14 * expf(-t / .055f) + 1.2f * expf(-powf((t - .20f) / .07f, 2))) : 1, sw = t < .5f ? up : 1; float x = 0;
        for (int k = 0; k < 5; k++) x += saw(&p[k], (f + (k - 2) * apart) * sw / OSR) * (k == 2 ? 1 : .8f);
        x += pulse(&p[5], f / 2 * sw / OSR, .5f + .38f * sinf(6.28319f * 5 * t)) * 1.5f + pulse(&p[6], f * sw / OSR, .5f + .4f * sinf(6.28319f * 3 * t + 1)) * .9f; hp += (x - hp) * .02f; o[i] = x - hp; }
    finish(OS_HOOVER, z, o, 1.9f, 100);
}
static void stab(void)
{
    static const signed char nt[5] = { -12, 0, 3, 7, 12 }; float *o = room(OS_STAB); if (!o) return; double p[10]; for (int k = 0; k < 10; k++) p[k] = (k * 37 % 100) / 100.; Two a = {0}, b = {0}; fix_[OS_STAB][0] = 1;
    for (int i = 0; i < INS[OS_STAB].len; i++) { const float t = (float)i / OSR; float x = i < 90 ? noise() * 2 : 0; for (int k = 0; k < 10; k++) x += saw(&p[k], 220 * semi(nt[k / 2] + (k % 2 ? .07f : -.07f)) / OSR) * (k < 2 ? .7f : 1);
        const float hz = 650 + 6500 * expf(-t / .075f); x = filt(&b, filt(&a, x, hz, .9f, 0), hz * 1.3f, 1.4f, 0); o[i] += x * (expf(-t / .16f) + .25f * expf(-t / .5f)); }
    for (int i = INS[OS_STAB].len - 1; i > 1700; i--) o[i] += o[i - 1021] * .22f + o[i - 1693] * .16f;      /* the room on the record it was taken from */
    finish(OS_STAB, 0, o, 2.8f, 70);
}
static void reese(int z)
{
    float *o = room(OS_REESE); if (!o) return; const float f = whole(OS_REESE, z, .5f), apart = f * .0075f < .5f ? .5f : roundf(f * .015f) / 2; double p[3] = { 0, .37, .71 }, s = 0; Two a = {0}, b = {0};
    for (int i = 0; i < INS[OS_REESE].len + 2; i++) { const float t = (float)i / OSR, x = saw(&p[0], (f - apart) / OSR) + saw(&p[1], (f + apart) / OSR) + .7f * saw(&p[2], f / OSR), hz = 330 + f * 2.2f + (150 + f) * sinf(3.14159f * t);
        o[i] = filt(&b, filt(&a, x, hz, .8f, 0), hz, 1.3f, 0) + .8f * sinf(6.28319f * s); if ((s += f / OSR) >= 1) s -= 1; }
    finish(OS_REESE, z, o, 2.2f, 110);
}
static void organ(int z)
{
    float *o = room(OS_ORGAN); if (!o) return; const float f = whole(OS_ORGAN, z, 1); static const signed char h[6] = { 1, 2, 3, 4, 6, 8 }; static const float held[6] = { 1, .62f, .10f, .20f, .05f, .04f }, hit[6] = { .3f, .5f, 1.1f, .5f, .5f, .25f }; double p[6] = {0};
    for (int i = 0; i < INS[OS_ORGAN].len + 2; i++) { const float t = (float)i / OSR, e = t < .5f ? expf(-t / .055f) : 0; float x = 0; for (int k = 0; k < 6; k++) { if (h[k] * f > OSR * .45f) break; x += sinf(6.28319f * p[k]) * (held[k] + hit[k] * e); if ((p[k] += h[k] * f / OSR) >= 1) p[k] -= 1; } o[i] = x; }
    finish(OS_ORGAN, z, o, 1.6f, 110);
}
static void hit(void)
{
    static const signed char nt[10] = { -24, -12, -12, 0, 3, 7, 12, 15, 19, 24 }; float *o = room(OS_HIT); if (!o) return; double p[30], q = 0; float d[30]; for (int k = 0; k < 30; k++) { p[k] = .5 + .5 * noise(); d[k] = semi(nt[k / 3] + noise() * .11f) * 220 / OSR; } Two a = {0}, b = {0}; fix_[OS_HIT][0] = 1;
    for (int i = 0; i < INS[OS_HIT].len; i++) { const float t = (float)i / OSR; float x = 0; for (int k = 0; k < 30; k++) x += saw(&p[k], d[k]) * (k > 20 ? .6f : 1);
        const float hz = 500 + 5200 * (1 - expf(-t / .012f)) * expf(-t / .22f); x = filt(&b, filt(&a, x * .3f, hz, 1.1f, 0), hz * 1.5f, 1.4f, 0);      /* brass and strings open as they are struck */
        q += (55 + 50 * expf(-t / .04f)) / OSR; o[i] = x * (expf(-t / .13f) + .45f * expf(-t / .5f)) + 2.2f * sinf(6.28319f * fmod(q, 1)) * expf(-t / .16f) + noise() * 1.5f * expf(-t / .035f); }
    for (int i = INS[OS_HIT].len - 1; i > 3100; i--) o[i] += o[i - 1361] * .25f + o[i - 2203] * .22f + o[i - 3089] * .16f;      /* a hall */
    finish(OS_HIT, 0, o, 2.4f, 70);
}
static void choir(int z)
{
    static const float fm[5] = { 730, 1120, 2550, 3300, 4300 }, wd[5] = { .16f, .11f, .07f, .07f, .06f }, gn[5] = { 1, .65f, .26f, .16f, .06f }, rt[5] = { 4.5f, 5, 5.5f, 5, 6 };
    float *o = room(OS_CHOIR), *w = calloc(OSR * 2, sizeof *w); if (!o || !w) { free(o); free(w); return; } const float f = whole(OS_CHOIR, z, .5f); double p[5] = { .1, .5, .83, .31, .66 }; Two s[5] = {{0}}; for (int i = 0; i < OSR * 2; i++) w[i] = noise();
    for (int i = 0; i < INS[OS_CHOIR].len + 2; i++) { const float t = (float)i / OSR; float x = w[i % (OSR * 2)] * .28f, y = 0; for (int k = 0; k < 5; k++) x += saw(&p[k], (f + roundf((k - 2) * f * .0036f * 2) / 2 + f * .0075f * sinf(6.28319f * (rt[k] * t + k * .21f))) / OSR);
        for (int k = 0; k < 5; k++) y += filt(&s[k], x, fm[k], wd[k] * 2, 1) * gn[k]; o[i] = (y + .05f * x) * (1 - expf(-t / .11f)); }
    free(w); finish(OS_CHOIR, z, o, 1.3f, 100);
}
static void siren(void)
{
    float *o = room(OS_SIREN); if (!o) return; double sum = 0, p = 0; const int n = INS[OS_SIREN].len; Two a = {0};
    #define SW(i) (440 * semi(7 * sinf(6.28319f * 2 * (i) / n)))          /* two swoops a second */
    for (int i = 0; i < n; i++) sum += SW(i) / OSR; const double k = round(sum) / sum; fix_[OS_SIREN][0] = 1;
    for (int i = -n; i < n + 2; i++) { const float x = filt(&a, pulse(&p, SW((i + n) % n) * k / OSR, .5f), 2600, 1.2f, 0); if (i >= 0) o[i] = x; }
    finish(OS_SIREN, 0, o, 1.5f, 90);
}
void os_init(void)
{
    if (smp[0][0]) return; stab(); hit(); siren();
    for (int z = 0; z < ZONES; z++) { fix_[OS_PIANO][z] = fix_[OS_ARP][z] = 1; piano(z); arp(z); hoover(z); reese(z); organ(z); choir(z); }
}
static int voice_of(struct voice *v, int in, int note, float vel, float pan)      /* sets up a note; 0 = no such sample */
{
    const int one = INS[in].one, base = INS[in].base; int z = one ? 0 : (note - base + 3) / 6; if (note < base - 3 || z < 0) z = 0; if (z >= ZONES) z = ZONES - 1; if (!smp[in][z]) return 0;
    *v = (struct voice){ .s = smp[in][z], .len = INS[in].len, .loop = INS[in].loop, .step = powf(2, (note - base - z * 6) / 12.f) * OSR / SR * fix_[in][z], .amp = (in == OS_ARP ? .35f + .5f * vel : .06f + .94f * vel * vel) * INS[in].gain,
        .l = pan > 0 ? 1 - pan : 1, .r = pan < 0 ? 1 + pan : 1, .lpk = INS[in].k0 + INS[in].k1 * vel, .env = 1, .rel = 1, .on = 1, .ds = INS[in].ds, .rs = INS[in].rs };
    return 1;
}
void os_note(int inst, int note, float vel, float pan, float secs)
{
    struct voice *v = &vo[0], w; for (int i = 0; i < NV; i++) { if (!vo[i].on) { v = &vo[i]; break; } if (vo[i].env * vo[i].amp < v->env * v->amp) v = &vo[i]; }
    if (voice_of(&w, inst, note, vel, pan)) { *v = w; v->left = secs * SR; }
}
void os_stop(void) { for (int i = 0; i < NV; i++) if (vo[i].on && vo[i].left > 0) vo[i].left = 0; }
void os_render(float *L, float *R, float *delay, float *reverb, int n)
{
    static float lev; for (int k = 0; k < NV; k++) { struct voice *v = &vo[k]; if (!v->on) continue; float lv = lev;
        for (int i = 0; i < n; i++) { int p = (int)v->pos; if (v->loop) { if (p >= v->len) { v->pos -= v->loop; p -= v->loop; } } else if (p >= v->len - 1) { v->on = 0; break; } lv += (os_level - lv) * .002f;
            const float f = v->pos - p, x = f < .5f ? v->s[p] : v->s[p] + (v->s[p + 1] - v->s[p]) * (f * 2 - 1);      /* half holding each reading, half gliding: some of the grit, not all of it */
            v->lp += (x - v->lp) * v->lpk; if (v->left-- <= 0 && (v->env *= .9992f) < .003f) { v->on = 0; break; } const float y = v->lp * v->amp * v->env * lv; L[i] += y * v->l; R[i] += y * v->r; delay[i] += y * v->ds; reverb[i] += y * v->rs; v->pos += v->step; } }
    for (int i = 0; i < n; i++) lev += (os_level - lev) * .002f;
}

/* ---- the same instruments for a track of GROOVE-36 */
#define NB 14
static struct bus { struct voice v; float e; int stage; } bus_[OS_BUS][NB];      /* stage: 0 attack, 1 decay and sustain, 2 let go */

void os_bus_note(int b, int inst, int note, float vel, float pan, int gate)
{
    struct bus *u = &bus_[b][0]; for (int i = 0; i < NB; i++) { struct bus *w = &bus_[b][i]; if (!w->v.on) { u = w; break; } if (w->e * w->v.amp * (w->stage == 2 ? .3f : 1) < u->e * u->v.amp * (u->stage == 2 ? .3f : 1)) u = w; }
    struct voice w; if (!voice_of(&w, inst, note, vel, pan)) return; u->v = w; u->v.left = gate;
    u->e = 0; u->stage = 0;
}
void os_bus_off(int b) { for (int i = 0; i < NB; i++) bus_[b][i].v.left = 0; }
void os_bus_clear(int b) { memset(bus_[b], 0, sizeof bus_[b]); }
int os_bus_render(int b, float *L, float *R, int n, const OsEnv *e, float bend)
{
    int live = 0; memset(L, 0, n * sizeof *L); memset(R, 0, n * sizeof *R);
    for (int k = 0; k < NB; k++) { struct bus *u = &bus_[b][k]; struct voice *v = &u->v; if (!v->on) continue; const float step = v->step * bend;
        for (int i = 0; i < n; i++) { int p = (int)v->pos; if (v->loop) { if (p >= v->len) { v->pos -= v->loop; p -= v->loop; } } else if (p >= v->len - 1) { v->on = 0; break; }
            const float f = v->pos - p, x = f < .5f ? v->s[p] : v->s[p] + (v->s[p + 1] - v->s[p]) * (f * 2 - 1);
            v->lp += (x - v->lp) * v->lpk; if (v->left-- <= 0) u->stage = 2;
            if (u->stage == 0) { if ((u->e += e->att) >= 1) { u->e = 1; u->stage = 1; } } else if (u->stage == 1) u->e = e->sus + (u->e - e->sus) * e->dec; else u->e *= e->rel;
            if (u->stage && u->e < .003f) { v->on = 0; break; }
            const float y = v->lp * v->amp * u->e; L[i] += y * v->l; R[i] += y * v->r; v->pos += step; }
        live += v->on; }
    return live;
}
