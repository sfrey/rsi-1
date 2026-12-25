/* SPDX-License-Identifier: GPL-3.0-only */
/* RSI-1 core: the sound, the judge of sounds, and the editor that improves both itself and the sound.
 *
 * Integers only (the FM-1 has no FPU, no 64-bit division). The same file runs in the browser and on the FM-1.
 *
 * A PATCH is 28 numbers: four sine operators, how each one bends the others, how loud each one is.
 * A JUDGE renders a patch for six short windows, takes their spectrum and compares it with a target sound.
 * An EDITOR is ten numbers that say how patches get changed: how far, how many genes, which ones.
 *
 * The recursion: every candidate is made by a slightly changed copy of the editor. If the candidate wins, the
 * editor that made it wins too, and makes the next candidates. How much the editor changes itself is one more of
 * its numbers (eta), and it is inherited the same way. */
#pragma once
#include <stdint.h>
#include "rsi_tables.h"

#ifdef DINGHY_WASM
#define POOL
#elif defined(DINGHY_HOST)
#define POOL
#else
#define POOL __attribute__((section(".pool")))
#endif

/* ---- small maths */
static uint32_t rnd(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x; }
static uint32_t rnd_n(uint32_t *s, uint32_t n) { return ((rnd(s) >> 16) * n) >> 16; }
static int32_t gauss(uint32_t *s)               /* about normal, sigma 256 */
{
    uint32_t a = rnd(s), b = rnd(s);
    int32_t v = (int32_t)(a & 1023u) + (int32_t)(a >> 10 & 1023u) + (int32_t)(a >> 20 & 1023u)
              + (int32_t)(b & 1023u) + (int32_t)(b >> 10 & 1023u) + (int32_t)(b >> 20 & 1023u) - 3069;
    return (v * 90) >> 8;
}
static int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static uint32_t exp2n(uint32_t x)               /* 2^-(x/65536), Q16 */
{
    uint32_t i = x >> 16;
    return i > 16u ? 0u : (uint32_t)EXP2N[x >> 8 & 255u] >> i;
}
static uint32_t exp2q8(int32_t x)               /* 2^(x/256), x >= 0, integer result */
{
    uint32_t i = (uint32_t)x >> 8, f = (uint32_t)x & 255u;
    uint32_t m = (uint32_t)EXP2N[256u - f];     /* 2^-(1-f), Q16 = 2^f / 2 */
    return i >= 15u ? m << (i - 15u) : m >> (15u - i);
}
static uint32_t log2q8(uint32_t v)              /* log2(v) * 256 */
{
    uint32_t n = 0, t = v;
    if (!v) return 0;
    if (t >> 16) { t >>= 16; n += 16; }
    if (t >> 8) { t >>= 8; n += 8; }
    if (t >> 4) { t >>= 4; n += 4; }
    if (t >> 2) { t >>= 2; n += 2; }
    if (t >> 1) n += 1;
    return n * 256u + LOG2F[(n >= 8u ? v >> (n - 8u) : v << (8u - n)) & 255u];
}
static inline int32_t isin(uint32_t ph) { return SINE[ph >> 21]; }

/* ---- the patch */
#define NG 28u
enum { G_RATIO = 0, G_ATK = 4, G_DEC = 8, G_SUS = 12, G_MOD = 16, G_FB = 22, G_OUT = 24 };
typedef struct { int16_t g[NG]; } patch_t;      /* 0..1023 each */

static const uint16_t RATIO[32] = {             /* Q8 */
    128, 256, 256, 256, 257, 362, 384, 512, 512, 514, 614, 707, 768, 768, 896, 1024,
    1024, 1080, 1280, 1382, 1536, 1792, 2048, 2286, 2304, 2560, 2816, 3072, 3328, 3584, 3840, 4096};

typedef struct {                                /* a patch made ready to play */
    uint16_t ratio[4];
    int32_t arate[4], sus[4];
    uint32_t ablk[4], drate[4];
    int32_t mod[6], fb[2], out[4];
    int32_t norm;                               /* Q8: makes every patch equally loud */
    uint32_t harm;                              /* a sound whose overtones line up: it may have vibrato */
} cpatch_t;

static void env_make(uint32_t atk, uint32_t dec, int32_t *arate, uint32_t *ablk, uint32_t *drate)
{
    uint32_t ab = exp2q8((int32_t)(atk * 5u / 2u));          /* 1 .. 1000 blocks: 0.7 ms .. 0.7 s */
    *ablk = ab;
    *arate = (int32_t)(32767u / ab);
    *drate = 65536u / exp2q8(4 * 256 + (int32_t)(dec * 9u / 4u));  /* half-life 16 blocks (12 ms) .. 8000 (5.9 s) */
}
/* harm: snap the operators to whole multiples of the note (a hair's detune may stay), so nothing clangs */
static void patch_compile(const patch_t *p, cpatch_t *c, uint32_t harm)
{
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        uint32_t g = (uint32_t)p->g[G_SUS + i], o = (uint32_t)p->g[G_OUT + i];
        c->ratio[i] = RATIO[p->g[G_RATIO + i] >> 5];
        if (harm && ((c->ratio[i] & 255u) > 2u || c->ratio[i] < 256u)) c->ratio[i] = (uint16_t)(c->ratio[i] < 384u ? 256u : (c->ratio[i] + 128u) & 0xFF00u);
        env_make((uint32_t)p->g[G_ATK + i], (uint32_t)p->g[G_DEC + i], &c->arate[i], &c->ablk[i], &c->drate[i]);
        c->sus[i] = (int32_t)((g * g) >> 5);
        c->out[i] = (int32_t)((o * o) >> 8);                   /* Q12 */
    }
    for (i = 0; i < 6u; i++) { uint32_t g = (uint32_t)p->g[G_MOD + i]; c->mod[i] = (int32_t)((g * g) / 100u); }
    for (i = 0; i < 2u; i++) { uint32_t g = (uint32_t)p->g[G_FB + i]; c->fb[i] = (int32_t)((g * g) / 600u); }
    c->norm = 256;
    c->harm = harm;
}
static int32_t env_at(int32_t arate, uint32_t ablk, uint32_t drate, int32_t sus, uint32_t tb)   /* level after tb blocks of 32 */
{
    uint32_t t;
    if (tb < ablk) return (int32_t)tb * arate;
    t = tb - ablk;
    if (t > 60000u) t = 60000u;
    return sus + (int32_t)(((uint32_t)(32767 - sus) * (exp2n(t * drate) >> 1)) >> 15);
}

typedef struct {                                /* one sounding note */
    uint32_t inc[4], ph[4], tb;
    int32_t env[4], s0, s3;
} vox_t;

static void vox_start(vox_t *v, const cpatch_t *c, uint32_t inc)
{
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        v->inc[i] = (uint32_t)(((uint64_t)inc * c->ratio[i]) >> 8);
        v->ph[i] = 0;
        v->env[i] = 0;
    }
    v->tb = 0;
    v->s0 = v->s3 = 0;
}
/* 32 frames into out (mono, about +-32767 per full output). bright: Q8 on the modulation (less for high notes) */
static void vox_block(vox_t *v, const cpatch_t *c, int32_t *out, int32_t bright)
{
    int32_t e[4], de[4], m[6], s0 = v->s0, s3 = v->s3, fb0, fb3;
    uint32_t p0 = v->ph[0], p1 = v->ph[1], p2 = v->ph[2], p3 = v->ph[3], i;
    v->tb++;
    for (i = 0; i < 4u; i++) {
        int32_t t = env_at(c->arate[i], c->ablk[i], c->drate[i], c->sus[i], v->tb);
        e[i] = v->env[i];
        de[i] = (t - e[i]) / 32;
        v->env[i] = e[i] + de[i] * 32;
    }
    for (i = 0; i < 6u; i++) m[i] = (c->mod[i] * bright) >> 8;
    fb0 = (c->fb[0] * bright) >> 8;
    fb3 = (c->fb[1] * bright) >> 8;
    for (i = 0; i < 32u; i++) {
        int32_t a3, a2, a1, a0;
        a3 = (isin(p3 + ((uint32_t)(s3 * fb3) << 4)) * e[3]) >> 15;
        s3 = (s3 + a3) >> 1;
        a2 = (isin(p2 + ((uint32_t)(a3 * m[5]) << 4)) * e[2]) >> 15;
        a1 = (isin(p1 + ((uint32_t)(a2 * m[3] + a3 * m[4]) << 4)) * e[1]) >> 15;
        a0 = (isin(p0 + ((uint32_t)(a1 * m[0] + a2 * m[1] + a3 * m[2] + s0 * fb0) << 4)) * e[0]) >> 15;
        s0 = (s0 + a0) >> 1;
        out[i] += (a0 * c->out[0] + a1 * c->out[1] + a2 * c->out[2] + a3 * c->out[3]) >> 12;
        p0 += v->inc[0]; p1 += v->inc[1]; p2 += v->inc[2]; p3 += v->inc[3];
        e[0] += de[0]; e[1] += de[1]; e[2] += de[2]; e[3] += de[3];
    }
    v->ph[0] = p0; v->ph[1] = p1; v->ph[2] = p2; v->ph[3] = p3;
    v->s0 = s0; v->s3 = s3;
}

/* ---- the targets: recipes of up to 16 sine partials, a different kind of synthesis from the patch's */
#define NLEAD 16u                               /* the table's order: leads, chords, basses */
#define NCHORDS 16u
#define NBASS 9u
#define NT (NLEAD + NCHORDS + NBASS)
typedef struct {
    const char *name;
    uint8_t amp[16];                            /* 0..255 */
    uint8_t stretch;                            /* 0: harmonics; 1: inharmonic, the bell table */
    uint16_t atk, dec, sus, dec_step;           /* genes as in a patch; the decay gets shorter by dec_step a partial */
} target_t;
static const target_t TARGET[NT] = {
    {"Flute",     {255, 90, 38, 12, 5, 2},                                              0, 260, 900, 900, 0},
    {"Clarinet",  {255, 14, 190, 18, 120, 20, 70, 14, 38, 8, 20, 4, 9},                 0, 190, 900, 900, 0},
    {"Brass",     {200, 255, 235, 190, 150, 110, 80, 58, 40, 28, 18, 12, 8, 5, 3, 2},   0, 220, 640, 760, 14},
    {"Choir",     {230, 255, 130, 60, 40, 30, 28, 40, 58, 50, 24, 10, 5, 3, 2, 1},      0, 330, 900, 940, 0},
    {"Glass bell",{180, 255, 200, 150, 120, 70, 60, 30, 20, 10},                        1, 0, 800, 0, 34},
    {"Ocarina",   {255, 8, 22, 2, 5},                                                   0, 200, 900, 940, 0},
    {"Oboe",      {150, 210, 255, 170, 90, 60, 40, 26, 14, 8, 4, 2},                    0, 170, 900, 920, 0},
    {"Soft horn", {255, 170, 90, 40, 18, 8, 4, 2},                                      0, 280, 700, 860, 10},
    {"Cello",     {220, 255, 150, 120, 60, 72, 34, 24, 18, 12, 8, 6, 4, 2},             0, 290, 900, 880, 0},
    {"Harmonica", {255, 120, 170, 60, 110, 34, 60, 18, 26, 8, 10, 4},                   0, 150, 900, 900, 0},
    {"Nylon",     {255, 190, 80, 60, 26, 16, 10, 6, 3},                                 0, 0, 720, 0, 36},
    {"Vibes",     {255, 12, 6, 90, 4, 2, 2, 3, 6, 12},                                  0, 0, 840, 0, 24},
    {"Hazy voice",{255, 140, 34, 22, 18, 30, 22, 8, 4, 2},                              0, 310, 900, 940, 0},
    {"Bowed guitar",{220, 255, 180, 110, 84, 52, 34, 20, 12, 7, 4, 2},                  0, 270, 900, 900, 0},
    {"Muted horn",{170, 220, 255, 190, 130, 84, 50, 28, 16, 9, 5, 3},                   0, 150, 700, 820, 8},
    {"Soft square",{255, 6, 84, 5, 40, 4, 20, 2, 10},                                   0, 60, 800, 800, 10},
    {"E-piano",   {255, 70, 50, 10, 6, 4, 6, 14, 10, 4, 2, 1},                          0, 10, 760, 60, 26},
    {"Reed organ",{255, 200, 130, 160, 60, 80, 20, 100, 10, 14, 6, 30, 4, 4, 3, 16},    0, 120, 900, 980, 0},
    {"Strings",   {255, 160, 120, 90, 72, 60, 50, 42, 36, 30, 26, 22, 18, 16, 14, 12},  0, 330, 900, 900, 0},
    {"Harp",      {255, 160, 90, 60, 40, 28, 18, 12, 8, 5, 3, 2},                       0, 0, 690, 0, 26},
    {"Marimba",   {255, 8, 5, 100, 4, 3, 2, 2, 4, 46},                                  0, 0, 560, 0, 30},
    {"Clavinet",  {190, 255, 150, 210, 120, 150, 70, 90, 40, 46, 20, 18, 8},            0, 0, 640, 120, 22},
    {"Warm pad",  {255, 130, 60, 26, 12, 6, 3},                                         0, 400, 900, 940, 0},
    {"Pipe organ",{255, 210, 40, 150, 18, 30, 10, 70, 6, 10, 4, 12, 2, 2, 2, 8},        0, 90, 900, 1000, 0},
    {"Koto",      {200, 255, 170, 110, 130, 60, 70, 30, 34, 14, 12, 6},                 0, 0, 620, 60, 30},
    {"Steel drum",{255, 220, 60, 90, 20, 14, 8, 4},                                     0, 30, 640, 60, 40},
    {"Horns",     {255, 225, 160, 100, 60, 36, 20, 12, 6, 3},                           0, 210, 600, 700, 16},
    {"Tubular",   {200, 255, 140, 90, 60, 30, 16, 8},                                   1, 0, 880, 0, 40},
    {"Fuzz guitar",{255, 215, 185, 150, 125, 100, 82, 64, 52, 40, 30, 22, 16, 11, 7, 4}, 0, 60, 900, 860, 4},
    {"Chime guitar",{255, 200, 120, 110, 60, 50, 30, 24, 14, 10, 6, 4},                 0, 0, 780, 0, 26},
    {"Analog pad",{255, 150, 95, 60, 38, 24, 15, 9, 5, 3},                              0, 300, 900, 900, 0},
    {"Nylon chords",{255, 180, 80, 56, 26, 15, 9, 5, 3},                                0, 0, 700, 0, 34},
    {"Pluck bass",{255, 180, 110, 70, 45, 30, 20, 14, 9, 6, 4, 2},                      0, 20, 640, 160, 36},
    {"Saw bass",  {255, 180, 140, 112, 94, 78, 64, 52, 40, 32, 25, 20, 16, 12, 9, 7},   0, 10, 560, 420, 20},
    {"Sub bass",  {255, 60, 14, 4},                                                     0, 30, 700, 700, 20},
    {"Upright",   {220, 255, 110, 60, 50, 20, 14, 8, 4},                                0, 40, 680, 60, 44},
    {"Tuba",      {255, 235, 170, 90, 44, 20, 10, 5},                                   0, 180, 600, 760, 10},
    {"Hollow",    {255, 16, 130, 14, 70, 10, 36, 6, 18, 3, 8},                          0, 10, 620, 380, 24},
    {"Picked bass",{220, 255, 180, 130, 90, 64, 42, 28, 18, 10, 6},                     0, 0, 740, 340, 24},
    {"Round synth",{255, 120, 50, 22, 10, 4},                                           0, 20, 800, 800, 0},
    {"Fretless",  {255, 150, 120, 40, 24, 10, 5},                                       0, 90, 800, 780, 8},
};
static const uint16_t BELL_R[16] = {128, 256, 307, 384, 512, 640, 717, 1075, 1382, 1690, 2000, 2300, 2600, 2900, 3200, 3500};
static uint32_t partial_ratio(const target_t *t, uint32_t k)
{
    return t->stretch ? BELL_R[k] : (k + 1u) << 8;
}

/* ---- the ear: 6 windows of 1024 samples, the spectrum of each in 27 bands, in 1/256 of 3 dB */
#define NF 6u
#define NB 27u
#define NCELL (NF * NB)
#define EAR_FLOOR 4608                          /* 54 dB below the loudest band */
#define EAR_INC (6u << 22)                      /* the probe note: exactly 6 bins, 258 Hz */
static const uint16_t EAR_T[NF] = {0, 60, 170, 400, 800, 1400};   /* in blocks of 32 samples: up to 1 s */
typedef struct { uint16_t c[NCELL]; uint32_t rms; } ear_t;

static int32_t fft_re[1024] POOL, fft_im[1024] POOL;
static int32_t ear_buf[1024] POOL;

static void fft1024(int32_t *re, int32_t *im)
{
    uint32_t i, j = 0, len, k;
    for (i = 1; i < 1024u; i++) {
        uint32_t bit = 512u;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { int32_t t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (len = 2; len <= 1024u; len <<= 1) {
        uint32_t h = len >> 1, step = 2048u / len;
        for (k = 0; k < h; k++) {
            int32_t wr = SINE[(k * step + 512u) & 2047u], wi = -SINE[k * step];
            for (i = k; i < 1024u; i += len) {
                uint32_t q = i + h;
                int32_t xr = (int32_t)(((int64_t)re[q] * wr - (int64_t)im[q] * wi) >> 15);
                int32_t xi = (int32_t)(((int64_t)re[q] * wi + (int64_t)im[q] * wr) >> 15);
                re[q] = re[i] - xr; im[q] = im[i] - xi;
                re[i] += xr; im[i] += xi;
            }
        }
    }
}
static uint32_t band_of(uint32_t bin)           /* harmonics 1..10 and the gaps between them, then wider bands */
{
    uint32_t k, r;
    if (bin >= 256u) return 26;
    if (bin >= 161u) return 25;
    if (bin >= 119u) return 24;
    if (bin >= 95u) return 23;
    if (bin >= 77u) return 22;
    if (bin >= 65u) return 21;
    k = (bin + 1u) / 6u; r = (bin + 1u) % 6u;   /* 6k-1..6k+1: harmonic k */
    if (k >= 1u && r < 3u) return 10u + (k > 10u ? 10u : k);        /* 11..20 */
    return k > 10u ? 10u : k;                                       /* 0..10: gaps */
}
static uint8_t BAND[512];
static void ear_init(void) { uint32_t i; for (i = 0; i < 512u; i++) BAND[i] = (uint8_t)band_of(i); }

static uint32_t mag2(int32_t a, int32_t b)      /* (a/16)^2 + (b/16)^2, saturating */
{
    uint32_t x = (uint32_t)(a < 0 ? -a : a) >> 6, y = (uint32_t)(b < 0 ? -b : b) >> 6;
    if (x > 40000u) x = 40000u;
    if (y > 40000u) y = 40000u;
    return x * x + y * y;
}
/* two real windows sit in fft_re / fft_im; adds up their bands */
static void ear_pair(ear_t *e, uint32_t f)
{
    uint32_t a[NB], b[NB], k;
    for (k = 0; k < NB; k++) a[k] = b[k] = 0;
    fft1024(fft_re, fft_im);
    for (k = 1; k < 512u; k++) {
        int32_t r1 = fft_re[k], i1 = fft_im[k], r2 = fft_re[1024u - k], i2 = fft_im[1024u - k];
        uint32_t pa = mag2((r1 + r2) >> 1, (i1 - i2) >> 1) >> 4, pb = mag2((i1 + i2) >> 1, (r2 - r1) >> 1) >> 4;
        uint32_t w = BAND[k];
        a[w] = a[w] + pa < a[w] ? ~0u : a[w] + pa;
        b[w] = b[w] + pb < b[w] ? ~0u : b[w] + pb;
    }
    for (k = 0; k < NB; k++) { e->c[f * NB + k] = (uint16_t)log2q8(a[k]); e->c[(f + 1u) * NB + k] = (uint16_t)log2q8(b[k]); }
}
static void ear_finish(ear_t *e)                /* relative to the loudest cell, floored */
{
    uint32_t i, m = 0;
    for (i = 0; i < NCELL; i++) if (e->c[i] > m) m = e->c[i];
    for (i = 0; i < NCELL; i++) e->c[i] = (uint16_t)clampi((int32_t)e->c[i] - (int32_t)m + EAR_FLOOR, 0, EAR_FLOOR);
}
static uint32_t isqrt32(uint32_t v)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
    return r;
}
static void ear_window(const int32_t *x, int32_t *dst, uint32_t *rms)
{
    uint32_t i, acc = 0, hi = 0;                /* hi: the top, which an ear hears louder (+4 dB at 3 kHz) */
    int32_t was = x[0] >> 7, d;
    for (i = 0; i < 1024u; i++) {
        int32_t v = x[i] >> 2;                  /* four operators at full level still fit */
        dst[i] = (v * HANN[i]) >> 15;
        v >>= 5;                                /* +-1024 */
        acc += (uint32_t)(v * v);
        d = (v - was) * 3 / 4;
        hi += (uint32_t)(d * d);
        was = v;
    }
    acc = isqrt32((acc >> 10) + (hi >> 10) * 16u) << 7;
    if (acc > *rms) *rms = acc;
}
#ifndef RSI_IDLE
#define RSI_IDLE() ((void)0)                    /* the FM-1 reads its keys here: a try takes milliseconds */
#endif
static void ear_patch(const cpatch_t *c, ear_t *e)
{
    uint32_t f, b, i;
    e->rms = 0;
    for (f = 0; f < NF; f++) {
        vox_t v;
        RSI_IDLE();
        vox_start(&v, c, EAR_INC);
        v.tb = EAR_T[f];
        for (i = 0; i < 4u; i++) {
            v.ph[i] = v.inc[i] * (EAR_T[f] * 32u);
            v.env[i] = env_at(c->arate[i], c->ablk[i], c->drate[i], c->sus[i], v.tb);
        }
        for (i = 0; i < 1024u; i++) ear_buf[i] = 0;
        for (b = 0; b < 32u; b++) vox_block(&v, c, ear_buf + b * 32u, 256);
        ear_window(ear_buf, f & 1u ? fft_im : fft_re, &e->rms);
        RSI_IDLE();
        if (f & 1u) ear_pair(e, f - 1u);
    }
    ear_finish(e);
}
/* 32 frames of a target recipe; tb = blocks since the note began, ph0 = its phase at the fundamental */
static void target_block(const target_t *t, uint32_t inc, uint32_t frame, int32_t *out)
{
    uint32_t k, i, tb = frame / 32u, sum = 0;
    for (k = 0; k < 16u; k++) sum += t->amp[k];
    for (k = 0; k < 16u; k++) {
        uint32_t step, ph, ab, dr;
        int32_t ar, e0, e1, sus = (int32_t)(((uint32_t)t->sus * t->sus) >> 5), a;
        if (!t->amp[k]) continue;
        step = (uint32_t)(((uint64_t)inc * partial_ratio(t, k)) >> 8);
        if (step > 0x70000000u) continue;
        ph = step * frame + k * 0x31000000u;
        env_make(t->atk, (uint32_t)clampi((int32_t)t->dec - (int32_t)(k * t->dec_step), 0, 1023), &ar, &ab, &dr);
        e0 = env_at(ar, ab, dr, sus, tb);
        e1 = (env_at(ar, ab, dr, sus, tb + 1u) - e0) / 32;
        a = (int32_t)((uint32_t)t->amp[k] * 4096u / sum);
        for (i = 0; i < 32u; i++) {
            out[i] += (((isin(ph) * e0) >> 15) * a) >> 11;
            ph += step;
            e0 += e1;
        }
    }
}
static void ear_target(const target_t *t, ear_t *e)
{
    uint32_t f, b, i;
    e->rms = 0;
    for (f = 0; f < NF; f++) {
        for (i = 0; i < 1024u; i++) ear_buf[i] = 0;
        for (b = 0; b < 32u; b++) target_block(t, EAR_INC, (EAR_T[f] + b) * 32u, ear_buf + b * 32u);
        ear_window(ear_buf, f & 1u ? fft_im : fft_re, &e->rms);
        if (f & 1u) ear_pair(e, f - 1u);
    }
    ear_finish(e);
}
/* 0..1000: 1000 = the same spectrum all the way; every 7 dB apart on average halves it, so that even a hopeless
 * sound can tell a better one from a worse one. jw: the judge's weight per window, 256 = honest */
#define MISS_HALF 600u
static uint32_t ear_match(const ear_t *a, const ear_t *t, const uint16_t *jw)
{
    uint32_t f, k, lost = 0;
    for (f = 0; f < NF; f++) {
        uint32_t num = 0, den = 0, miss;
        for (k = 0; k < NB; k++) {
            uint32_t x = a->c[f * NB + k], y = t->c[f * NB + k], d = x > y ? x - y : y - x, m = x > y ? x : y;
            uint32_t w = 8u + (m >> 6);         /* what is loud in either one counts more */
            num += w * d;
            den += w;
        }
        miss = num / den;                       /* 256 = 3 dB */
        lost += miss * (jw ? jw[f] : 256u);
    }
    lost /= NF * 16u;                           /* 1/16 finer than the cells */
    return exp2n(lost * 65536u / (MISS_HALF * 16u)) * 1000u >> 16;
}

/* ---- the editor: ten numbers in 1/256 octaves */
#define NE 10u
#define NFOCUS 6u
enum { E_STEP = 0, E_COUNT = 1, E_LEAP = 2, E_ETA = 3, E_FOCUS = 4 };
typedef struct { int16_t v[NE]; } editor_t;
#define ETA0 300                                /* the untrained editor's copies differ from it by about an octave */

/* a slightly different copy. depth 1: the same editor (it cannot change). 2: changes itself at a fixed rate.
 * 3: the rate changes too, first, so that a better rate is what a better editor comes from */
static void editor_vary(editor_t *d, const editor_t *s, uint32_t depth, uint32_t *seed)
{
    uint32_t i;
    int32_t eta;
    *d = *s;
    if (depth < 2u) return;
    if (depth >= 3u) d->v[E_ETA] = (int16_t)clampi(s->v[E_ETA] + ((gauss(seed) * 96) >> 8), 1536, 2400);
    eta = depth >= 3u ? (int32_t)exp2q8(d->v[E_ETA]) : ETA0;
    for (i = 0; i < NE; i++) {
        if (i == E_ETA) continue;
        d->v[i] = (int16_t)(s->v[i] + ((gauss(seed) * eta) >> 8));
    }
    d->v[E_STEP] = (int16_t)clampi(d->v[E_STEP], 512, 2400);        /* 4 .. 660 of 1023 */
    d->v[E_COUNT] = (int16_t)clampi(d->v[E_COUNT], 0, 1100);        /* 1 .. 20 changes */
    d->v[E_LEAP] = (int16_t)clampi(d->v[E_LEAP], 0, 1792);          /* 1/256 .. 1/2 */
    {
        int32_t m = 0;                          /* only the proportions of the focus matter: keep them centred */
        for (i = 0; i < NFOCUS; i++) m += d->v[E_FOCUS + i];
        m /= (int32_t)NFOCUS;
        for (i = 0; i < NFOCUS; i++) d->v[E_FOCUS + i] = (int16_t)clampi(d->v[E_FOCUS + i] - m, -900, 900);
    }
}
static uint32_t editor_pick(const editor_t *e, uint32_t n, uint32_t *seed)   /* one of the first n focuses */
{
    uint32_t w[NFOCUS], i, s = 0, r;
    for (i = 0; i < n; i++) { w[i] = exp2q8(e->v[E_FOCUS + i] + 1024); s += w[i]; }
    r = rnd_n(seed, s);
    for (i = 0; i + 1u < n; i++) { if (r < w[i]) return i; r -= w[i]; }
    return n - 1u;
}
static uint32_t editor_count(const editor_t *e, uint32_t *seed)              /* v or v+1, the fraction by chance */
{
    uint32_t q = (exp2q8(e->v[E_COUNT] + 2048));                             /* Q8 */
    return (q >> 8) + ((rnd(seed) & 255u) < (q & 255u));
}

static const uint8_t SFOCUS[5][2] = {{G_RATIO, 4}, {G_ATK, 4}, {G_DEC, 8}, {G_MOD, 8}, {G_OUT, 4}};
static const char *const SFOCUS_NAME[5] = {"pitch", "attack", "decay", "wiring", "mix"};
static void editor_new_sound(editor_t *e)       /* where every untrained editor starts: one gene, a small nudge */
{
    uint32_t i;
    for (i = 0; i < NE; i++) e->v[i] = 0;
    e->v[E_STEP] = 1280;                        /* 32 of 1023 */
    e->v[E_ETA] = 2100;
}
static void patch_edit(patch_t *p, const editor_t *e, uint32_t *seed)
{
    uint32_t n = editor_count(e, seed), step = exp2q8(e->v[E_STEP]), leap = exp2q8(e->v[E_LEAP]) >> 0;
    while (n--) {
        const uint8_t *f = SFOCUS[editor_pick(e, 5, seed)];
        uint32_t g = f[0] + rnd_n(seed, f[1]);
        int32_t v = p->g[g];
        if ((rnd(seed) & 255u) < leap) v = (int32_t)(rnd(seed) & 1023u);
        else v += (gauss(seed) * (int32_t)step) >> 8;
        if (v < 0) v = -v;                      /* bounce off the ends */
        if (v > 1023) v = 2046 - v;
        p->g[g] = (int16_t)clampi(v, 0, 1023);
    }
}
static void patch_seed(patch_t *p)              /* version 0: one bare sine */
{
    uint32_t i;
    for (i = 0; i < NG; i++) p->g[i] = 0;
    for (i = 0; i < 4u; i++) { p->g[G_RATIO + i] = 80; p->g[G_ATK + i] = 60; p->g[G_DEC + i] = 700; p->g[G_SUS + i] = 700; }
    p->g[G_OUT] = 900;
}
