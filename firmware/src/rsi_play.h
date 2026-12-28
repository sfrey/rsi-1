/* SPDX-License-Identifier: GPL-3.0-only */
/* RSI-1 player: plays a version of the song (rsi_song.h), and your keys with its lead sound. Runs in the audio
 * interrupt on the FM-1 and in an audio worklet in the browser. A new version, handed over with play_push, takes
 * over at the next section, so the song changes on the beat. */
#pragma once
#include "rsi_song.h"

/* how each style is played and mixed. That is set in advance, not the composer's work: the races never touch it */
typedef struct {
    uint8_t lead, chords, bass, drums;          /* levels, 64 = as they come */
    uint8_t room;                               /* 64 = as the echo knob says */
    uint8_t fuzz;                               /* drive of the chords' distortion, 0 = none */
    uint8_t wobble, bars;                       /* the chords' bent pitch: samples of delay either way, and beats it takes */
    uint8_t ring;                               /* chords let ring after their time: 0 = short */
    uint8_t open;                               /* chords as a low root and fifth through the fuzz, the third clean above them */
    uint8_t slide;                              /* the lead glides up into its notes, from this many 40ths of a semitone below */
    uint8_t kit;                                /* 0: the small dry drums, one bar over and over; 1: the big ones, which vary; 2: a bossa player's; 3 and up: DKIT */
} manner_t;
static const manner_t MANNER[NSTYLE] = {
    {64, 64, 64, 47, 64, 0, 0, 0, 0, 0, 0, 3},        /* House */
    {64, 64, 64, 56, 64, 0, 0, 0, 0, 0, 0, 4},        /* Dub */
    {64, 64, 64, 46, 64, 0, 0, 0, 0, 0, 0, 5},        /* Electro */
    {64, 64, 64, 64, 64, 0, 0, 0, 0, 0, 0, 0}, {64, 64, 64, 64, 64, 0, 0, 0, 0, 0, 0, 0},   /* Pop, Drift */
    {64, 64, 64, 56, 64, 0, 0, 0, 0, 0, 0, 6},        /* Boogie */
    {58, 44, 60, 29, 120, 200, 48, 2, 1, 1, 16, 1},   /* Shoegaze: a wall of bent, fuzzed guitars, the tune and the drums behind it */
    {58, 70, 60, 31, 130, 0, 50, 4, 1, 0, 14, 1},      /* Dream pop */
    {58, 66, 68, 50, 64, 0, 30, 4, 0, 0, 0, 7},       /* Motorik */
    {60, 70, 66, 36, 84, 0, 36, 4, 1, 0, 0, 1},       /* Synthwave */
    {60, 62, 70, 38, 92, 0, 24, 8, 0, 0, 14, 1},       /* Trip hop */
    {64, 66, 62, 47, 56, 0, 0, 0, 0, 0, 0, 2},        /* Bossa */
};
/* the kits made for one style each: how the drums sound, and what their player does with the composer's bar */
enum { D_SNARE = 1, D_CLAP = 2, D_RIM = 4 };
typedef struct {
    uint8_t k_hz, k_drop, k_dec, k_drive, k_click;  /* kick: pitch, how far it falls to it, decay (more is shorter), drive /8, beater */
    uint8_t back, s_hz, s_dec, s_level;         /* what plays the snare's part (D_), and the snare: pitch / 2, decay, level /16 */
    uint8_t h_shut, h_open, hat[4];             /* hat decays; how hard on each 16th of a beat */
    uint16_t open;                              /* the 16ths whose hat rings */
    uint8_t open_bars;                          /* 1: in every bar; 2: in every other */
    uint8_t between;                            /* soft hats of the player's own in the gaps, 0 = none */
    uint8_t shake;                              /* a shaker in 16ths, 0 = none */
    uint8_t ghost;                              /* how hard the snare hits off the beat, /256 */
    uint8_t loose;                              /* a hand's unevenness, 0 = a machine */
    uint8_t echo, crash, dry;                   /* the rim and the toms into the echo; a cymbal after a fill; less room */
    char fill[3][7];                            /* the last six 16ths of the loop: . as written, _ nothing, k s c r t T o */
} dkit_t;
static const dkit_t DKIT[5] = {
    /* House: a hard round kick, a clap, the hat that rings between the kicks */
    {51, 60, 19, 20, 60, D_CLAP, 0, 0, 0, 130, 40, {90, 60, 210, 60}, 0x4444, 1, 0, 90, 170, 24, 0, 0, 1, {"...c.c", "..c__o", "..c.cc"}},
    /* Dub: a kick that is nearly a bass, a stick on the rim that goes off into the echo, a drum or two after it */
    {46, 34, 11, 11, 12, D_RIM, 0, 0, 0, 150, 55, {190, 70, 130, 90}, 0x0400, 2, 0, 0, 200, 40, 90, 0, 0, {"..t.tT", "....rr", "tt_T.."}},
    /* Electro: the drum machine with the long low kick, snare and clap together, every hit the same */
    {49, 44, 10, 14, 30, D_SNARE | D_CLAP, 95, 52, 12, 160, 48, {210, 120, 170, 120}, 0x4000, 1, 0, 0, 190, 0, 0, 0, 1, {"..c.cc", "k.ckkc", ".s.sss"}},
    /* Boogie: a short tight kick, a snare with a clap on it, soft 16ths on the hat and soft strokes on the snare */
    {60, 48, 30, 18, 70, D_SNARE | D_CLAP, 104, 50, 13, 150, 50, {220, 80, 160, 80}, 0x4000, 2, 72, 0, 90, 40, 0, 110, 1, {"..s.ss", "s.s.tT", "..sk.s"}},
    /* Motorik: a live kit in a dry room, the hat shut and steady; whatever is not on two and four stays under it */
    {58, 56, 25, 20, 90, D_SNARE, 98, 30, 12, 125, 45, {215, 90, 170, 90}, 0, 1, 0, 0, 40, 28, 0, 130, 0, {"....ss", "..ssss", "..ttTT"}},
};
typedef struct {
    cpatch_t c[3];
    notes_t n;
    uint8_t style, key, minor, bpm, swing, target[3];
    uint8_t parts, pad[3];                      /* bit p: part p has notes (lead, chords, bass, drums) */
} show_t;

#define NVOX 12u                                /* 0,1 lead; 2..7 chords; 8 bass; 9..11 and more: keys */
#define KEYV0 9u
typedef struct {
    vox_t v;
    const cpatch_t *c;
    int32_t rel, relk, gain, bright;            /* rel Q15: 32767 while held, then falls by relk/32768 a block */
    uint32_t left;                              /* blocks until the note is let go; 0 = held by a key */
    uint8_t on, note, bus;
    uint32_t base[4], lfo, lfo_inc, slide;             /* the lead and the keys: a player's vibrato */
} pvox_t;
static pvox_t vox[NVOX];

static show_t show[2], show_new;                /* the one playing, the one before it (its tails), the next */
static cpatch_t keyc;                           /* the sound under your fingers */
static volatile uint32_t show_cur, show_pending, playing, stop_req;
static volatile uint32_t play_step;             /* 0..63 in the loop */
static volatile uint32_t play_section;          /* sections begun since play_start */
static volatile int32_t mix_space = 300, mix_level[4] = {256, 256, 256, 204};   /* lead chords bass drums, Q8 */
static uint32_t step_pos, step_len = 5000, ending;   /* in frames */
static volatile uint32_t hit_bits;              /* what was struck since the screen last looked: bit part */
static uint32_t kick_t = ~0u, snare_t = ~0u, hat_t = ~0u, kick_ph, snare_ph, nseed = 0xACE1u;
static int32_t hat_lp, sn_lp, dc_l, dc_r;
static uint8_t hat_open, big;                   /* big: the kit that plays */
static uint32_t tom_t = ~0u, crash_t = ~0u, tom_ph, tom_f, dseed = 0x51DEu, fill;
static uint32_t shake_t = ~0u, rim_ph[2], rim_f, shake_up;
static uint32_t clap_t = ~0u;
static int32_t clap_v, clap_lp, clap_hp, kick_was, kick_gap, drum_send[32];
static int32_t shake_v, shake_lp, thud_lp;     /* the bossa kit: a shaker, a stick laid across the snare's rim */
static int32_t kick_v = 256, snare_v = 256, hat_v = 256, crash_v, crash_lp, tom_v;   /* how hard, Q8 */

#define DLY 32768u
static int16_t dly[DLY] POOL;                   /* echo: a dotted 8th, crossing sides */
static uint32_t dly_w;
static int32_t dly_lp;
static const uint16_t COMB_N[4] = {1687, 1931, 2053, 2251}, AP_N[4] = {347, 113, 379, 137};
static int16_t comb[4][2251] POOL, apb[4][379] POOL;
static uint16_t comb_i[4], ap_i[4];
static int32_t comb_lp[4];

static const uint8_t SCALE_MIN[7] = {0, 2, 3, 5, 7, 8, 10}, SCALE_MAJ[7] = {0, 2, 4, 5, 7, 9, 11};
static uint32_t deg_note(const show_t *s, uint32_t base, uint32_t deg)   /* a scale degree above the key */
{
    return base + s->key + 12u * (deg / 7u) + (s->minor ? SCALE_MIN : SCALE_MAJ)[deg % 7u];
}
static uint32_t note_inc(uint32_t note) { return note > 131u ? INC_C9[11] : INC_C9[note % 12u] >> (10u - note / 12u); }

static uint32_t hseed = 0x3A7Bu;
/* what a player does to a held note, once a block: vibrato that comes in late, a tone that is brightest as it
 * starts and then settles, and an onset without a click. Returns the brightness, Q8 */
static int32_t vox_play(pvox_t *p)
{
    uint32_t tb = p->v.tb, k;
    int32_t d = clampi((int32_t)tb - 260, 0, 512), m;   /* from 0.19 s, full at 0.56 s */
    if (!p->c->harm) d = 0;                     /* nobody bends a bell */
    if (d) {
        p->lfo += p->lfo_inc;
        m = ((isin(p->lfo) * d) >> 9) * 230 >> 15;      /* 12 cents either way */
        for (k = 0; k < 4u; k++) p->v.inc[k] = p->base[k] + (uint32_t)((int32_t)(p->base[k] >> 15) * m);
    }
    if (p->slide) {                             /* gone in 50 ms */
        p->slide--;
        for (k = 0; k < 4u; k++) p->v.inc[k] = p->base[k] - (p->base[k] >> 14) * (p->slide * 6u);
    }
    m = (int32_t)(exp2n(tb * 500u) >> 8);               /* halves every 95 ms */
    return p->bright * (190 + (m * 66 >> 8) + ((isin(p->lfo) * d) >> 9) * 10 / 32768) >> 8;
}
static void vox_on(uint32_t i, const cpatch_t *c, uint32_t note, int32_t gain, uint32_t blocks, uint32_t bus)
{
    pvox_t *p = &vox[i];
    p->on = 0;
    vox_start(&p->v, c, note_inc(note));
    p->c = c;
    p->rel = 32767;
    p->relk = bus != 1u && bus != 4u ? 1500 : MANNER[show[show_cur & 1u].style].ring ? 400 : 900;
    p->gain = (gain * c->norm) >> 8;
    p->bright = clampi(256 - ((int32_t)note - 60) * 5, 70, 300);
    if (bus == 0u || bus == 3u) p->bright = clampi(256 - ((int32_t)note - 60) * 8, 60, 280);   /* high notes: softer */
    p->left = blocks;
    if (bus == 0u || bus == 3u) {               /* no two notes quite alike: a few cents, a shade brighter or darker */
        uint32_t r = rnd(&hseed), k;
        for (k = 0; k < 4u; k++) {
            p->v.inc[k] += (int32_t)(p->v.inc[k] >> 15) * ((int32_t)(r & 127u) - 64);
            p->base[k] = p->v.inc[k];
        }
        p->bright = p->bright * (236 + (int32_t)(r >> 8 & 31u)) >> 8;
        p->lfo = 0;
        p->slide = bus == 0u && p->c->harm ? MANNER[show[show_cur & 1u].style].slide * 4u : 0u;
        p->lfo_inc = 15270000u + (r >> 16) * 52u;   /* 4.9 to 6 Hz */
    }
    p->note = (uint8_t)note;
    p->bus = (uint8_t)bus;
    p->on = 1;
}
static uint32_t gap_to_next(const uint8_t *p, uint32_t i, uint32_t n, uint32_t mx, uint32_t lead)   /* steps until the next onset */
{
    uint32_t k;
    for (k = 1; k < mx; k++) {
        uint32_t v = p[(i + k) % n];
        if (lead ? v != 1u : v != 0u) break;
    }
    return k;
}
#define LEAD_GAIN 78
#define LEAD_SOFT 5                              /* /16: two gentle low-passes, 6 dB down near 2.5 kHz */
static int32_t lead_lp[2];
static uint32_t lead_turn, comp_turn;
static volatile uint32_t comp_cap = 6;           /* chord voices that may sound: fewer when the FM-1 runs short of time */
static void hit(uint32_t lane, int32_t v)
{
    if (lane == 0u) { kick_t = 0; kick_ph = 0; kick_v = v; hit_bits |= 8u; }
    else if (lane == 1u) { snare_t = 0; snare_v = v; hit_bits |= 16u; }
    else { hat_t = 0; hat_v = v; hit_bits |= 32u; }
}
/* the drums of 16th st. The composer writes one bar. The small kit plays it as it is; the big one plays it as a drummer
 * would: accents, a few soft strokes and an extra kick between, a turn at the end of the second bar and a fill at the
 * end of the fourth, never the same twice running, then a crash */
static void drum_step(const show_t *s, uint32_t st)
{
    uint32_t bar = st >> 4, i = st & 15u, r, k = s->n.drum[0][i], sn = s->n.drum[1][i], h = s->n.drum[2][i], from, strokes;
    for (from = strokes = 0; from < NS; from++) strokes += s->n.drum[1][from];   /* a busy snare needs no company */
    if (!big) {
        if (k) hit(0, 256);
        if (sn) hit(1, 256);
        if (h) { hit(2, 256); hat_open = (uint8_t)(i % 4u == 2u); }
        return;
    }
    if (!(s->parts & 8u)) { fill = 0; return; }
    r = rnd(&dseed) >> 3;
    if (!st && fill) { crash_t = 0; crash_v = 200 + (int32_t)(r & 63u); if (!k) hit(0, 230); }
    if (st == 24u) fill = (fill + 1u + r % 3u) & 3u;            /* the turn, and later the fill: another one each time */
    if (st == 40u) fill = 1u + (fill + (r & 1u)) % 4u;
    from = fill == 1u ? 12u : fill == 2u ? 10u : fill == 3u ? 8u : 13u;
    if (bar == 3u && i >= from) {
        uint32_t n = i - from;
        if (i == from) hit(0, 230);
        if (fill == 1u) hit(1, 130 + (int32_t)n * 40);          /* a roll that grows */
        else if (fill == 4u) { if (i != 14u) hit(1, 200 + (int32_t)n * 25); }
        else if (n < 2u || (n & 1u) == 0u || i >= 14u) {        /* down the toms */
            tom_t = 0; tom_ph = 0; tom_v = 210 + (int32_t)(r & 31u);
            tom_f = (n * 16u / (16u - from) < 5u ? 170u : n * 16u / (16u - from) < 11u ? 125u : 90u) * 97391u;
        }
        return;
    }
    if (k) hit(0, i ? 205 + (int32_t)(r & 31u) : 256);
    else if ((bar & 1u) && !sn && (i == 7u || i == 10u || i == 15u) && (r >> 5 & 3u) == 0u && strokes < 5u) hit(0, 175);
    if (sn) hit(1, 236 + (int32_t)(r >> 7 & 31u));
    else if (bar == 1u && fill && (i == 13u + (fill & 1u) || i == 15u)) hit(1, 120 + (int32_t)(r >> 7 & 31u));
    else if ((i & 1u) && strokes < 5u && (r >> 9 & 7u) == 0u) hit(1, 42 + (int32_t)(r >> 12 & 15u));      /* a ghost */
    if (h && ((i & 3u) == 0u || (r >> 14 & 7u))) {
        hat_open = (uint8_t)((i & 3u) == 2u && (r >> 17 & 3u) == 0u);
        hit(2, ((i & 3u) == 0u ? 230 : (i & 1u) ? 120 : 165) + (int32_t)(r >> 19 & 31u));
    }
}
/* the bossa kit: the composer's kick on a big soft drum that leans on the second and fourth beat, its snare as a stick
 * across the rim, its hats closed. The player's own: a shaker in 16ths, now and then a hand drum, more of it before the
 * loop comes round */
static void bossa_step(const show_t *s, uint32_t st)
{
    static const uint8_t SHAKE[4] = {200, 84, 140, 104};
    static const uint8_t HAND[4][8] = {{0, 0, 0, 1, 0, 0, 2, 2}, {0, 2, 0, 1, 0, 0, 2, 0}, {0, 0, 2, 0, 0, 1, 0, 2}, {1, 0, 0, 2, 0, 2, 2, 0}};   /* 1 low, 2 high */
    uint32_t bar = st >> 4, i = st & 15u, r = rnd(&dseed) >> 3, h;
    if (!(s->parts & 8u)) return;
    if (s->n.drum[0][i]) hit(0, ((i & 7u) == 4u ? 250 : (i & 3u) == 0u ? 205 : 140) + (int32_t)(r & 15u));
    if (s->n.drum[1][i]) {
        hit(1, ((i & 3u) == 0u ? 236 : 205) + (int32_t)(r >> 4 & 31u));
        rim_ph[0] = rim_ph[1] = 0;
        rim_f = 97391u * (1000u + (r >> 9 & 31u));              /* never the same spot on the rim twice */
    }
    if (s->n.drum[2][i]) { hat_open = 0; hit(2, ((i & 7u) == 4u ? 190 : 120) + (int32_t)(r >> 14 & 31u)); }
    shake_t = 0;
    shake_up = i & 1u;
    shake_v = SHAKE[i & 3u] + (int32_t)(r >> 19 & 31u);
    if (st == 24u) fill = r % 4u;                               /* the hands: half of bar 2, sometimes, and half of bar 4 */
    if (st == 56u) fill = (fill + 1u + r % 3u) & 3u;
    h = i < 8u || !(bar & 1u) || (bar == 1u && fill > 1u) ? 0u : HAND[fill][i - 8u];
    if (h) { tom_t = 0; tom_ph = 0; tom_v = (h == 1u ? 150 : 112) + (int32_t)(r >> 24 & 31u); tom_f = (h == 1u ? 196u : 294u) * 97391u; }
}
/* the kits of DKIT: the composer's bar with that style's accents, and three ways to end the loop */
static void kit_back(int32_t v, uint32_t r, uint32_t with)   /* the snare's part, on what the kit has for it */
{
    if (with & D_SNARE) hit(1, v);
    if (with & D_CLAP) { clap_t = 0; clap_v = v; hit_bits |= 16u; }
    if (with & D_RIM) { hit(1, v * 3 / 2); rim_ph[0] = rim_ph[1] = 0; rim_f = 97391u * (900u + (r & 31u)); }
}
static void kit_step(const show_t *s, uint32_t st)
{
    const dkit_t *d = &DKIT[big - 3u];
    uint32_t bar = st >> 4, i = st & 15u, r = rnd(&dseed) >> 3, hats, j;
    int32_t u = (int32_t)(r & 0xFFu) * d->loose >> 8;           /* what this hand does today */
    char f = '.';
    if (!(s->parts & 8u)) { fill = 0; return; }
    if (!st && fill && d->crash) { crash_t = 0; crash_v = d->crash; }
    if (st == 57u) fill = (fill + 1u + (r >> 8) % 3u) & 3u;     /* 0: it just goes round */
    if (st >= 58u && fill) f = d->fill[fill - 1u][i - 10u];
    if (f != '.') {
        if (f == 'k') hit(0, 230);
        else if (f == 's' || f == 'c' || f == 'r') kit_back(150 + (int32_t)i * 6 + u, r >> 9, f == 's' ? D_SNARE : f == 'c' ? D_CLAP : D_RIM);
        else if (f == 'o') { hat_open = 1; hit(2, 220); }
        else if (f != '_') { tom_t = 0; tom_ph = 0; tom_v = 190 + u; tom_f = (f == 't' ? 180u : 120u) * 97391u; }
        if (f == '_' || f == 'k' || f == 'o') return;
        if (s->n.drum[0][i] && (i & 3u) == 0u) hit(0, 230);
        return;
    }
    if (s->n.drum[0][i]) hit(0, ((i & 3u) == 0u ? 256 : 210) - u);
    if (s->n.drum[1][i]) kit_back((i & 3u) == 0u ? 256 - u : d->ghost + u, r >> 9, (i & 3u) == 0u || d->ghost > 128u ? d->back : d->back & ~D_CLAP);
    for (j = hats = 0; j < NS; j++) hats += s->n.drum[2][j];
    if (s->n.drum[2][i]) {
        hat_open = (uint8_t)((d->open >> i & 1u) && (d->open_bars == 1u || (bar & 1u)));
        hit(2, d->hat[i & 3u] + u);
    } else if (d->between && hats >= 4u && !hat_open) hit(2, d->between + u);
    if (d->shake && hats >= 4u) { shake_t = 0; shake_up = i & 1u; shake_v = (int32_t)d->shake * ((i & 3u) == 0u ? 16 : (i & 3u) == 2u ? 13 : 8) / 16 + u; }
}
static void step_play(uint32_t st)              /* the notes of 16th st of the loop */
{
    const show_t *s = &show[show_cur & 1u];
    uint32_t bar = st >> 4, i = st & 15u, deg = s->n.chord[bar], v, sb = step_len / 32u;
    if (!(st & 1u) && (v = s->n.lead[st >> 1]) >= 2u) {
        uint32_t g = gap_to_next(s->n.lead, st >> 1, NL, 8, 1) * 2u;
        lead_turn ^= 1u;
        if (vox[lead_turn ^ 1u].on && vox[lead_turn ^ 1u].left > 1u) vox[lead_turn ^ 1u].left = 1;
        vox_on(lead_turn, &s->c[0], deg_note(s, 48, v - 2u), i % 4u ? LEAD_GAIN : LEAD_GAIN * 9 / 8, g * sb - sb / 4u, 0);
        hit_bits |= 1u;
    }
    if ((v = s->n.comp[i]) != 0u) {
        uint32_t g = gap_to_next(s->n.comp, i, NS, 16u - i, 0), k, tone;
        for (k = 0; k < 3u; k++) {
            if (v >= 2u && k != (v - 2u) % 3u) continue;
            if (MANNER[s->style].open) {        /* the third would growl in the fuzz: it stays out of it (bus 4) */
                tone = deg_note(s, 36, deg + (k == 2u ? 2u : 4u * k));
                while (tone > (k == 2u ? 72u : k ? 61u : 54u)) tone -= 12u;
                while (tone < (k == 2u ? 61u : k ? 50u : 43u)) tone += 12u;
            } else {
                tone = deg_note(s, 48, deg + 2u * k);
                while (tone > 66u) tone -= 12u; /* fold into one hand: the voices move little */
                while (tone < 54u) tone += 12u;
            }
            if (v == 5u) tone += 12u;
            comp_turn = (comp_turn + 1u) % comp_cap;
            vox_on(2u + comp_turn, &s->c[1], tone, v == 1u ? 42 : 62, g * sb - sb / 5u, k == 2u && MANNER[s->style].open ? 4u : 1u);
        }
        hit_bits |= 2u;
    }
    if ((v = s->n.bass[i]) != 0u) {
        uint32_t g = gap_to_next(s->n.bass, i, NS, 4, 0), d = v == 2u ? deg + 4u : v == 4u ? deg + 6u : deg, note;
        note = deg_note(s, 24, d);
        if (v == 4u) note -= 12u;
        while (note > 43u) note -= 12u;
        while (note < 28u) note += 12u;
        if (v == 3u) note += 12u;
        vox_on(8, &s->c[2], note, 128, g * sb - sb / 6u, 2);
        hit_bits |= 4u;
    }
    big = MANNER[s->style].kit;
    if (big > 2u) kit_step(s, st); else if (big == 2u) bossa_step(s, st); else drum_step(s, st);
}
/* no part bursts in: one that was silent comes in 9 dB down and is all there after two bars; one that has just been given
 * another instrument to learn starts 3 dB down; one that the next song drops steps back in the last half bar. A lead with nobody else, a song's
 * first beep, plays 3.5 dB up and settles as the others join */
#define EASE_FULL 65536
#define EASE_IN 23000
#define EASE_NEW 46000
#define EASE_ALONE 98304
static int32_t ease[4] = {EASE_FULL, EASE_FULL, EASE_FULL, EASE_FULL};
static void ease_block(void)
{
    int32_t up = (EASE_FULL - EASE_IN) / (int32_t)step_len + 1;   /* step_len blocks are two bars */
    uint32_t p, go = playing && show_pending ? show[show_cur & 1u].parts & ~(uint32_t)show_new.parts : 0u;
    for (p = 0; p < 4u; p++) {
        int32_t to = !p && show[show_cur & 1u].parts == 1u ? EASE_ALONE : EASE_FULL;
        if (go >> p & 1u) { if (ease[p] > EASE_IN) ease[p] -= up * 4; }
        else ease[p] = ease[p] > to ? (ease[p] - up > to ? ease[p] - up : to) : clampi(ease[p] + up, 0, to);
    }
}
static void section_swap(uint32_t soft)         /* soft: as the song goes on, not when you pick another version */
{
    if (show_pending) {
        uint32_t n = (show_cur + 1u) & 1u, i, was = show[show_cur & 1u].parts;
        for (i = 0; i < 4u; i++) {
            if (!i && show_new.parts == 1u) ease[i] = EASE_ALONE;
            else if (!soft || !play_section || !was) ease[i] = EASE_FULL;
            else if (!(was >> i & 1u)) ease[i] = EASE_IN;
            else if (i < 3u && show_new.style == show[show_cur & 1u].style && show_new.key == show[show_cur & 1u].key
                     && show_new.target[i] != show[show_cur & 1u].target[i] && ease[i] > EASE_NEW) ease[i] = EASE_NEW;
        }
        for (i = 0; i < KEYV0; i++)             /* the slot about to be overwritten may still ring */
            if (vox[i].on && vox[i].c >= &show[n].c[0] && vox[i].c <= &show[n].c[2]) vox[i].on = 0;
        show[n] = show_new;
        show_cur = n;
        show_pending = 0;
        step_len = FS * 15u / (show[n].bpm ? show[n].bpm : 100u);
    }
    play_section++;
}
/* how loud a part's sound is where the part uses it: at the pitch and length its notes have on average, through the
 * lead's low-passes, by ear (ear_window). Halfway between the loudest moment and the whole note, so that a pluck and a
 * held note stand out alike. Costs less than a listen: no spectra */
static uint32_t part_loud(const show_t *s, uint32_t part)
{
    static const uint8_t AT[6] = {0, 6, 20, 60, 130, 215}, W[6] = {3, 15, 29, 53, 77, 79};   /* /256 of the note; the share each stands for */
    const cpatch_t *c = &s->c[part];
    uint32_t i, k, f, n = 0, notes = 0, len = 0, note, steps, mx = 0, mean = 0, nb = part == 2u ? 32u : 16u;
    int32_t bright, l0 = 0, l1 = 0;
    vox_t v;
    if (part == 0u)
        for (i = 0; i < NL; i++) { if (s->n.lead[i] >= 2u) { n++; notes += deg_note(s, 48, s->n.lead[i] - 2u); len += 2u * gap_to_next(s->n.lead, i, NL, 8, 1); } }
    else {
        const uint8_t *p = part == 1u ? s->n.comp : s->n.bass;
        for (i = 0; i < NS; i++) if (p[i]) { n++; len += gap_to_next(p, i, NS, part == 1u ? 16u - i : 4u, 0); }
        notes = n * (part == 1u ? 60u : 48u);   /* the bass an octave up: a window holds more of its waves */
    }
    if (!n) { n = 1; len = 2; notes = 60; }
    note = notes / n;
    steps = len * (FS * 15u / (s->bpm ? s->bpm : 100u) / 32u) / n;
    bright = clampi(256 - ((int32_t)(part == 2u ? note - 12u : note) - 60) * (part ? 5 : 8), part ? 70 : 60, part ? 300 : 280);
    for (f = 0; f < 6u; f++) {
        uint32_t e = 0, h = 0, b, t = steps * AT[f] >> 8;
        int32_t was = 0;
        vox_start(&v, c, note_inc(note));
        v.tb = t;
        for (i = 0; i < 4u; i++) {
            v.ph[i] = v.inc[i] * (t * 32u);
            v.env[i] = env_at(c->arate[i], c->ablk[i], c->drate[i], c->sus[i], t);
        }
        RSI_IDLE();
        for (b = 0; b < nb; b++) {
            int32_t x[32], br = part ? bright : bright * (190 + ((int32_t)(exp2n(v.tb * 500u) >> 8) * 66 >> 8)) >> 8;
            for (i = 0; i < 32u; i++) x[i] = 0;
            vox_block(&v, c, x, br);
            for (i = 0; i < 32u; i++) {
                int32_t y = x[i], d;
                if (!part) { l0 += ((y - l0) * LEAD_SOFT) >> 4; l1 += ((l0 - l1) * LEAD_SOFT) >> 4; y = l1; }
                y >>= 6;
                d = (y - was) * 3 / 4;
                was = y;
                if (!b && !i) d = 0;
                e += (uint32_t)(y * y) >> 4;
                h += (uint32_t)(d * d) >> 4;
            }
        }
        k = (e / (nb * 2u)) + (h / (nb * 2u)) * 16u;
        k = isqrt32(k);
        if (k > mx) mx = k;
        mean += (k * k >> 4) * W[f] >> 4;
    }
    return isqrt32(mx * isqrt32(mean));
}
static void show_make(show_t *s, const version_t *v, const brief_t *b, int honest_level)   /* main loop: costs less than three listens */
{
    static const uint32_t LEVEL[3] = {92, 92, 90};
    uint32_t i, k;
    s->n = v->notes;
    s->style = b->style;
    s->key = b->key;
    s->minor = STYLE[b->style].minor;
    s->swing = STYLE[b->style].swing;
    s->bpm = b->bpm;
    s->parts = 0;
    for (i = 0; i < NL; i++) if (s->n.lead[i] >= 2u) s->parts |= 1u;
    for (i = 0; i < NS; i++) s->parts |= (uint8_t)((s->n.comp[i] ? 2u : 0u) | (s->n.bass[i] ? 4u : 0u) | (s->n.drum[0][i] | s->n.drum[1][i] | s->n.drum[2][i] ? 8u : 0u));
    for (i = 0; i < 3u; i++) {
        patch_compile(&v->patch[i], &s->c[i], !TARGET[b->target[i]].stretch);
        s->target[i] = b->target[i];
        k = honest_level ? part_loud(s, i) : 0u;
        s->c[i].norm = honest_level ? clampi((int32_t)(LEVEL[i] * 256u / (k ? k : 1u)), 32, 1200) : 256;
    }
}
static void play_push(const show_t *s) { show_pending = 0; show_new = *s; show_pending = 1; }
static void play_start(void) { stop_req = 0; playing = 0; step_pos = 0; play_step = 63; play_section = 0; ending = 0; playing = 1; }
static void play_stop(void) { playing = 0; stop_req = 1; }

static void key_on(uint32_t note, uint32_t vel)
{
    uint32_t i, pick = KEYV0, best = ~0u;
    for (i = KEYV0; i < NVOX; i++) {
        uint32_t sc = !vox[i].on ? 0u : vox[i].note == note ? 1u : vox[i].left == 1u ? 2u : 3u + (60000u - (vox[i].v.tb > 59000u ? 59000u : vox[i].v.tb));
        if (sc < best) { best = sc; pick = i; }
    }
    vox_on(pick, &keyc, note, (int32_t)(40u + vel / 2u), 0, 3);
}
static void key_off(uint32_t note)
{
    uint32_t i;
    for (i = KEYV0; i < NVOX; i++) if (vox[i].on && vox[i].note == note && !vox[i].left) vox[i].left = 1;
}
static void keys_sound(const cpatch_t *c) { uint32_t i; for (i = KEYV0; i < NVOX; i++) vox[i].on = 0; keyc = *c; }

/* the big kit: longer, with more body, the snare's wires apart from its skin, toms and a crash */
static void drums_big(int32_t *o)
{
    uint32_t i;
    if (kick_t < 22000u)
        for (i = 0; i < 32u; i++, kick_t++) {
            uint32_t e = exp2n(kick_t * 15u), f = exp2n(kick_t * 120u) >> 6;
            int32_t x;
            kick_ph += 5650000u + f * 16000u;                   /* 58 Hz, from 220 */
            x = (int32_t)((isin(kick_ph) * (int32_t)(e >> 2)) >> 14);
            x = clampi(x * 3, -12000, 12000);                   /* hit hard enough to flatten, or a small loudspeaker would lose it */
            if (kick_t < 260u) x += (int32_t)(260u - kick_t) * (((int32_t)(rnd(&nseed) & 63u)) - 32);
            o[i] += x * kick_v >> 8;
        }
    if (snare_t < 18000u)
        for (i = 0; i < 32u; i++, snare_t++) {
            uint32_t e = exp2n(snare_t * 21u), b = exp2n(snare_t * 42u);
            int32_t x = (int32_t)(rnd(&nseed) & 0xFFFFu) - 32768, y;
            sn_lp += ((x - sn_lp) * 9) >> 4;
            snare_ph += 17600000u + (exp2n(snare_t * 260u) << 7);   /* 181 Hz, from 270 */
            y = (sn_lp >> 2) * (int32_t)(e >> 2) >> 14;
            y = y * 15 / 16 + ((int32_t)((isin(snare_ph) >> 2) * (int32_t)(b >> 2) >> 14) * 5 >> 2);
            o[i] += y * snare_v >> 8;
        }
    if (tom_t < 16000u)
        for (i = 0; i < 32u; i++, tom_t++) {
            uint32_t e = exp2n(tom_t * 18u);
            tom_ph += tom_f + (exp2n(tom_t * 90u) >> 8) * (tom_f >> 9);
            o[i] += ((int32_t)((isin(tom_ph) * (int32_t)(e >> 2)) >> 15) * 5 >> 2) * tom_v >> 8;
        }
    if (hat_t < 9000u || crash_t < 60000u)
        for (i = 0; i < 32u; i++) {
            int32_t x = (int32_t)(rnd(&nseed) & 0xFFFFu) - 32768, h = x - hat_lp;
            hat_lp += h >> 1;
            if (hat_t < 9000u) { o[i] += (((h >> 3) * (int32_t)(exp2n(hat_t * (hat_open ? 30u : 120u)) >> 2) >> 14) * 6 / 16) * hat_v >> 8; hat_t++; }
            if (crash_t < 60000u) { crash_lp += (x - crash_lp) >> 2; o[i] += ((((x - crash_lp) >> 3) * (int32_t)(exp2n(crash_t * 5u) >> 2) >> 14) * 6 / 16) * crash_v >> 8; crash_t++; }
        }
}
/* a stick laid across the snare and knocked on its rim */
static void rim_block(int32_t *o)
{
    uint32_t i;
    if (snare_t < 5000u)
        for (i = 0; i < 32u; i++, snare_t++) {
            int32_t x = (int32_t)(rnd(&nseed) & 0xFFFFu) - 32768, y;
            rim_ph[0] += rim_f + (rim_f >> 1) + (rim_f >> 3);   /* the stick, about 1650 Hz */
            rim_ph[1] += (rim_f >> 1) - (rim_f >> 5);           /* the shell under it, about 475 */
            y = (int32_t)((isin(rim_ph[0]) * (int32_t)(exp2n(snare_t * 330u) >> 2)) >> 14) * 5 >> 3;
            y += (int32_t)((isin(rim_ph[1]) * (int32_t)(exp2n(snare_t * 150u) >> 2)) >> 14) * 3 >> 3;
            y += ((x >> 2) * (int32_t)(exp2n(snare_t * 1100u) >> 2)) >> 13;
            o[i] += (y * 5 >> 5) * snare_v >> 8;
        }
}
/* a shaker, and a hat that is shut */
static void shaker_block(int32_t *o, uint32_t shut, int32_t loud)
{
    uint32_t i;
    if (shake_t >= 6000u && hat_t >= 9000u) return;
    for (i = 0; i < 32u; i++) {
        int32_t x = (int32_t)(rnd(&nseed) & 0xFFFFu) - 32768, h = x - hat_lp;
        hat_lp += h >> 1;
        shake_lp += (h - shake_lp) * 5 >> 3;                    /* beads: hiss without the glassy top */
        if (shake_t < 6000u) {                                  /* they slide first, then land; the way back is lazier */
            uint32_t a = shake_up ? 900u : 420u, e = shake_t < a ? shake_t * (65535u / a) : exp2n((shake_t - a) * (shake_up ? 95u : 70u));
            o[i] += (((shake_lp >> 3) * (int32_t)(e >> 2) >> 14) * 7 / 16) * shake_v >> 8;
            shake_t++;
        }
        if (hat_t < 9000u) { o[i] += (((h >> 3) * (int32_t)(exp2n(hat_t * shut) >> 2) >> 14) * loud / 16) * hat_v >> 8; hat_t++; }
    }
}
/* the kits of DKIT */
static void drums_kit(int32_t *o, const dkit_t *d)
{
    uint32_t i;
    int32_t own[32];
    for (i = 0; i < 32u; i++) own[i] = 0;
    if (kick_t < 40000u)
        for (i = 0; i < 32u; i++, kick_t++) {
            uint32_t e = exp2n(kick_t * d->k_dec), f = exp2n(kick_t * 130u) >> 6;
            int32_t x;
            kick_ph += d->k_hz * 97391u + f * d->k_drop * 285u;     /* k_drop 60: from 180 Hz above */
            x = (int32_t)((isin(kick_ph) * (int32_t)(e >> 2)) >> 14) * d->k_drive >> 3;
            if (x > 14000) x = 14000 + ((x - 14000) >> 3); else if (x < -14000) x = -14000 + ((x + 14000) >> 3);
            if (kick_t < 240u) x += ((int32_t)(240u - kick_t) * (((int32_t)(rnd(&nseed) & 63u)) - 32) >> 6) * d->k_click;
            x = (x >> 1) * kick_v >> 8;
            if (!kick_t) kick_gap = kick_was - x;                   /* a new stroke on a drum that still rings: no step */
            kick_gap -= kick_gap / 32;
            kick_was = x + kick_gap;
            o[i] += kick_was;
        }
    else kick_was = 0;
    if (d->back & D_RIM) rim_block(own);
    else if (snare_t < 16000u)
        for (i = 0; i < 32u; i++, snare_t++) {
            int32_t x = (int32_t)(rnd(&nseed) & 0xFFFFu) - 32768, y;
            sn_lp += ((x - sn_lp) * 10) >> 4;
            snare_ph += d->s_hz * 194782u + (exp2n(snare_t * 240u) << 7);
            y = (sn_lp >> 2) * (int32_t)(exp2n(snare_t * d->s_dec) >> 2) >> 14;
            y += ((isin(snare_ph) >> 2) * (int32_t)(exp2n(snare_t * 62u) >> 2) >> 14) * 5 >> 2;
            o[i] += (y * d->s_level >> 4) * snare_v >> 8;
        }
    if (clap_t < 14000u)                                        /* hands that do not quite meet: three, then the room */
        for (i = 0; i < 32u; i++, clap_t++) {
            int32_t x = (int32_t)(rnd(&nseed) & 0xFFFFu) - 32768;
            uint32_t e = clap_t < 1230u ? exp2n(clap_t % 410u * 330u) : exp2n((clap_t - 1230u) * 34u);
            clap_lp += (x - clap_lp) * 5 >> 4;
            clap_hp += (clap_lp - clap_hp) >> 3;
            o[i] += (((clap_lp - clap_hp) >> 2) * (int32_t)(e >> 2) >> 14) * 22 / 16 * clap_v >> 8;
        }
    if (tom_t < 14000u)
        for (i = 0; i < 32u; i++, tom_t++) {
            tom_ph += tom_f + (exp2n(tom_t * 110u) >> 8) * (tom_f >> 9);
            own[i] += ((int32_t)((isin(tom_ph) * (int32_t)(exp2n(tom_t * 22u) >> 2)) >> 15)) * 13 / 16 * tom_v >> 8;
        }
    if (crash_t < 60000u)
        for (i = 0; i < 32u; i++, crash_t++) {
            int32_t x = (int32_t)(rnd(&nseed) & 0xFFFFu) - 32768;
            crash_lp += (x - crash_lp) >> 2;
            o[i] += ((((x - crash_lp) >> 3) * (int32_t)(exp2n(crash_t * 6u) >> 2) >> 14) * 6 / 16) * crash_v >> 8;
        }
    shaker_block(o, hat_open ? d->h_open : d->h_shut, 7);
    for (i = 0; i < 32u; i++) { o[i] += own[i]; drum_send[i] = own[i] * d->echo >> 7; }
}
static void drums_bossa(int32_t *o)
{
    uint32_t i;
    if (kick_t < 20000u)
        for (i = 0; i < 32u; i++, kick_t++) {
            uint32_t e = exp2n(kick_t * 17u), f = exp2n(kick_t * 110u) >> 6;
            int32_t x, n = (int32_t)(rnd(&nseed) & 0xFFFFu) - 32768;
            kick_ph += 6040000u + f * 4200u;                    /* 62 Hz, from 106: a soft beater */
            x = (int32_t)((isin(kick_ph) * (int32_t)(e >> 2)) >> 14);
            x += (int32_t)((isin(kick_ph << 1) * (int32_t)(exp2n(kick_t * 34u) >> 2)) >> 14) / 3;   /* for small loudspeakers */
            thud_lp += (n - thud_lp) >> 5;
            if (kick_t < 700u) x += thud_lp * (int32_t)(700u - kick_t) >> 8;
            if (kick_t < 64u) x = x * (int32_t)kick_t >> 6;
            o[i] += (x * 3 >> 4) * kick_v >> 8;
        }
    rim_block(o);
    if (tom_t < 9000u)                                          /* a hand drum: the skin, and the fingers on it */
        for (i = 0; i < 32u; i++, tom_t++) {
            uint32_t e = exp2n(tom_t * 34u);
            tom_ph += tom_f + (exp2n(tom_t * 300u) >> 8) * (tom_f >> 11);
            o[i] += (((int32_t)((isin(tom_ph) * (int32_t)(e >> 2)) >> 14) * 3 >> 4)
                     + ((int32_t)((isin(tom_ph + (tom_ph >> 1)) * (int32_t)(exp2n(tom_t * 160u) >> 2)) >> 14) >> 4)) * tom_v >> 8;
        }
    shaker_block(o, 200u, 3);
}
static void drums_block(int32_t *o)
{
    uint32_t i;
    for (i = 0; i < 32u; i++) drum_send[i] = 0;
    if (big > 2u) { drums_kit(o, &DKIT[big - 3u]); return; }
    if (big == 2u) { drums_bossa(o); return; }
    if (big) { drums_big(o); return; }
    if (kick_t < 9000u)
        for (i = 0; i < 32u; i++, kick_t++) {
            uint32_t e = exp2n(kick_t * 26u), f = 2u + (exp2n(kick_t * 150u) >> 13);
            kick_ph += f * 2300000u + 2600000u;
            o[i] += (int32_t)((isin(kick_ph) * (int32_t)(e >> 2)) >> 15) * 14 / 16;
        }
    if (snare_t < 8000u)
        for (i = 0; i < 32u; i++, snare_t++) {
            uint32_t e = exp2n(snare_t * 45u);
            int32_t x = (int32_t)(rnd(&nseed) & 0xFFFFu) - 32768;
            sn_lp += (x - sn_lp) >> 1;
            snare_ph += 18000000u + (exp2n(snare_t * 200u) << 7);
            o[i] += ((sn_lp >> 2) * (int32_t)(e >> 2) >> 14) * 9 / 16 + (int32_t)((isin(snare_ph) >> 2) * (int32_t)(exp2n(snare_t * 80u) >> 2) >> 14) / 2;
        }
    if (hat_t < 6000u)
        for (i = 0; i < 32u; i++, hat_t++) {
            uint32_t e = exp2n(hat_t * (hat_open ? 60u : 170u));
            int32_t x = (int32_t)(rnd(&nseed) & 0xFFFFu) - 32768, h;
            h = x - hat_lp;
            hat_lp += h >> 1;
            o[i] += ((h >> 3) * (int32_t)(e >> 2) >> 14) * 5 / 16;
        }
}

/* the wall: the chords through a soft clipper, so that their notes growl against each other, then a short delay whose
 * length swings with the beat, which bends their pitch, a little later on the right than on the left */
static int16_t wall[1024];
static uint32_t wall_w, wall_ph;
static int32_t wall_hp, wall_lp[2];
static int32_t wall_tap(uint32_t ph, int32_t depth)
{
    int32_t d = (300 << 8) + ((isin(ph) * depth) >> 7), a, b;      /* Q8 samples */
    uint32_t i = wall_w - (uint32_t)(d >> 8);
    a = wall[i & 1023u]; b = wall[(i - 1u) & 1023u];
    return a + (((b - a) * (d & 255)) >> 8);
}
static void wall_block(const manner_t *m, const int32_t *in, const int32_t *clean, int32_t *l, int32_t *r)
{
    uint32_t i, inc = 0xFFFFFFFFu / (step_len * 4u * (m->bars ? m->bars : 1u));
    for (i = 0; i < 32u; i++) {
        int32_t x = in[i], y;
        if (m->fuzz) {
            wall_hp += (x - wall_hp) >> 6;      /* from 110 Hz up: mud makes no wall */
            x = clampi(((x - wall_hp) * m->fuzz) >> 4, -32767, 32767);
            y = (x * x) >> 15;
            x = (x * 3 - ((x >> 1) * y >> 14)) >> 3;            /* (3x - x^3) / 2, a quarter as loud */
            wall_lp[0] += ((x - wall_lp[0]) * 9) >> 4;          /* the loudspeaker: dark above 4 kHz */
            wall_lp[1] += ((wall_lp[0] - wall_lp[1]) * 9) >> 4;
            x = wall_lp[1];
        }
        x += clean[i] * 3 >> 1;
        wall[wall_w & 1023u] = (int16_t)clampi(x, -32000, 32000);
        y = x >> 1;
        l[i] = y + wall_tap(wall_ph, m->wobble);
        r[i] = y + wall_tap(wall_ph - 0x20000000u, m->wobble);
        wall_w++;
        wall_ph += inc;
    }
}

static int32_t scope[128];                      /* the last block, for the screen */
static void play_render(int32_t *out, uint32_t n)   /* n frames, a multiple of 32 */
{
    static int32_t bus[5][32], wet[32], wide[2][32];
    const manner_t *mn;
    int32_t space;
    uint32_t b, i, k, dr_room;
    for (b = 0; b < n; b += 32u) {
        int32_t *o = out + 2u * b;
        for (k = 0; k < 5u; k++) for (i = 0; i < 32u; i++) bus[k][i] = 0;
        if (stop_req) {
            stop_req = 0;
            for (i = 0; i < KEYV0; i++) if (vox[i].on) { vox[i].left = 1; }
        }
        if (playing) {
            uint32_t len = step_len, sw = show[show_cur & 1u].swing * step_len >> 9;
            len = play_step & 1u ? step_len - sw : step_len + sw;
            if (play_section == 0u || step_pos >= len) {   /* the first step starts at once */
                step_pos = play_section == 0u ? 0u : step_pos - len;
                play_step = (play_step + 1u) & 63u;
                if (play_step == 0u) section_swap(1);
                step_play(play_step);
            }
            step_pos += 32u;
        }
        for (k = 0; k < NVOX; k++) {
            pvox_t *p = &vox[k];
            int32_t tmp[32], r0, r1, g;
            if (!p->on) continue;
            r0 = p->rel;
            if (p->left > 1u) p->left--;
            else if (p->left == 1u) {
                p->rel -= (p->rel * p->relk >> 15) + 8;
                if (p->rel <= 8) { p->on = 0; p->rel = 0; }
            }
            r1 = p->rel;
            for (i = 0; i < 32u; i++) tmp[i] = 0;
            vox_block(&p->v, p->c, tmp, p->bus == 0u || p->bus == 3u ? vox_play(p) : p->bright);
            if (p->bus != 1u && p->bus != 2u && p->bus != 4u && p->v.tb <= 8u)
                for (i = 0; i < 32u; i++) tmp[i] = (int32_t)(((int64_t)tmp[i] * (int32_t)((p->v.tb - 1u) * 32u + i)) >> 8);
            g = p->gain;
            for (i = 0; i < 32u; i++) {
                int32_t r = r0 + (((r1 - r0) * (int32_t)i) >> 5);
                bus[p->bus == 3u ? 0u : p->bus][i] += ((clampi(tmp[i], -131071, 131071) * g >> 8) * (r >> 3)) >> 12;
            }
        }
        drums_block(bus[3]);
        ease_block();
        mn = &MANNER[show[show_cur & 1u].style];
        if (mn->wobble) {                       /* eased after the fuzz, which would level it out again */
            wall_block(mn, bus[1], bus[4], wide[0], wide[1]);
            for (k = 0; k < 2u; k++) for (i = 0; i < 32u; i++) wide[k][i] = wide[k][i] * (ease[1] >> 9) >> 7;
        }
        for (k = 0; k < 4u; k++) if (ease[k] != EASE_FULL) for (i = 0; i < 32u; i++) bus[k][i] = bus[k][i] * (ease[k] >> 9) >> 7;
        space = mix_space * mn->room >> 6;
        dr_room = !big || (big > 2u && DKIT[big - 3u].dry) ? 13u : 12u;
        for (i = 0; i < 32u; i++) {
            int32_t cl, cr, le, co = mn->wobble ? (wide[0][i] + wide[1][i]) >> 1 : bus[1][i];
            int32_t ba = (bus[2][i] * mix_level[2]) >> 8, dr = (bus[3][i] * mix_level[3]) >> 8, send, d, w = 0, l, r, c;
            co = (co * mix_level[1] >> 8) * mn->chords >> 6;
            if (mn->wobble) { cl = (wide[0][i] * mix_level[1] >> 8) * mn->chords >> 6; cr = (wide[1][i] * mix_level[1] >> 8) * mn->chords >> 6; }
            else { cl = co * 5 >> 2; cr = co * 3 >> 2; }
            ba = ba * mn->bass >> 6;
            dr = dr * mn->drums >> 6;
            lead_lp[0] += ((bus[0][i] - lead_lp[0]) * LEAD_SOFT) >> 4;
            lead_lp[1] += ((lead_lp[0] - lead_lp[1]) * LEAD_SOFT) >> 4;
            le = ((lead_lp[1] * mix_level[0]) >> 8) * mn->lead >> 6;
            send = ((le + (co >> 1) + ((drum_send[i] * mix_level[3] >> 8) * mn->drums >> 6)) * space) >> 10;
            d = dly[(dly_w - step_len * 3u) & (DLY - 1u)];
            dly_lp += (d - dly_lp) >> 1;
            dly[dly_w] = (int16_t)clampi(send + (dly_lp * 110 >> 8), -32000, 32000);
            dly_w = (dly_w + 1u) & (DLY - 1u);
            c = (((le + co) >> 1) * space >> 10) + (d >> 2) + (dr * space >> dr_room);
            c = clampi(c, -8000, 8000);
            for (k = 0; k < 4u; k++) {          /* a small room: four combs, then two all-passes a side */
                int32_t y = comb[k][comb_i[k]];
                comb_lp[k] += (y - comb_lp[k]) * 5 / 16;
                comb[k][comb_i[k]] = (int16_t)clampi((c >> 1) + (comb_lp[k] * 216 >> 8), -32000, 32000);
                if (++comb_i[k] >= COMB_N[k]) comb_i[k] = 0;
                w += y;
            }
            l = r = w >> 1;
            for (k = 0; k < 4u; k++) {
                int32_t *x = k < 2u ? &l : &r, y = apb[k][ap_i[k]], z = *x + (y >> 1);
                apb[k][ap_i[k]] = (int16_t)clampi(z, -32000, 32000);
                if (++ap_i[k] >= AP_N[k]) ap_i[k] = 0;
                *x = y - (z >> 1);
            }
            wet[i] = le + ba + co + dr;
            l += le + cl + ba + dr + d;
            r += le + cr + ba + dr + (dly_lp >> 1);
            dc_l += ((l << 6) - dc_l) >> 10; l -= dc_l >> 6;
            dc_r += ((r << 6) - dc_r) >> 10; r -= dc_r >> 6;
            /* a soft knee above -6 dB, a ceiling after it */
            if (l > 16384) l = 16384 + ((l - 16384) >> 1); else if (l < -16384) l = -16384 + ((l + 16384) >> 1);
            if (r > 16384) r = 16384 + ((r - 16384) >> 1); else if (r < -16384) r = -16384 + ((r + 16384) >> 1);
            o[2u * i] += clampi(l, -32000, 32000);
            o[2u * i + 1u] += clampi(r, -32000, 32000);
        }
        for (i = 0; i < 16u; i++) scope[(b / 2u + i) & 127u] = wet[2u * i];
    }
}
