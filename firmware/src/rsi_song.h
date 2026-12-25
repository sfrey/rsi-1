/* SPDX-License-Identifier: GPL-3.0-only */
/* RSI-1 songs: the notes, the judge of notes, and the composer that writes a song by racing its own editors.
 *
 * A song is a four-bar loop that is rewritten while it plays: section 0 is one beeping sine, every later section is
 * the best version so far. Three things in it improve at once: the notes, the three sounds that play them, and the
 * two editors that do the rewriting (one for notes, one for sounds). The editors outlive the song: the next song
 * starts from a beep again, but with the editors that this one bred.
 *
 * The race (rsi_try): three editors, the reigning one and two altered copies, each get the same number of tries on
 * the same work. The one whose work scores highest reigns next, and its work is kept. */
#pragma once
#include "rsi_core.h"

/* ---- the notes */
#define NL 32u                                  /* lead: 8th notes over four bars */
#define NS 16u                                  /* bass, chords, drums: 16ths of one bar */
typedef struct {
    uint8_t chord[4];                           /* scale degree 0..6 of each bar's chord */
    uint8_t lead[NL];                           /* 0 rest, 1 hold, 2.. = scale degree + 2, two octaves */
    uint8_t bass[NS];                           /* 0 rest, 1 root, 2 fifth, 3 octave, 4 a step below */
    uint8_t comp[NS];                           /* 0 rest, 1 the chord, 2..5 one note of it */
    uint8_t drum[3][NS];                        /* kick, snare, hat: 0 / 1 */
} notes_t;
#define NOTE_BYTES (4u + NL + NS + NS + 3u * NS)
_Static_assert(sizeof(notes_t) == NOTE_BYTES, "notes_t is packed bytes");

/* ---- the brief: what this song's judge asks for. Drawn from the song's seed, never changed after that */
#define NSTYLE 12u
typedef struct {
    const char *name;
    uint8_t bpm_lo, bpm_hi, minor, swing;       /* swing: how late the off 16ths are, /256 of a step */
    uint8_t lead_lo, lead_hi;                   /* onsets in four bars */
    uint16_t sounds[3];                         /* bit k: the k-th target of the role may be asked for */
    const char *kick, *snare, *hat, *bass, *comp;   /* x wanted, o the seed decides, . unwanted */
} style_t;
static const style_t STYLE[NSTYLE] = {
    {"House",   116, 126, 1, 24, 12, 18, {0xA5F, 0x4E7, 0x027}, "x...x...x...x..o", "....x.......x...", "o.x.o.x.o.x.o.x.", "..x...x...x..ox.", "x..x..o...x..o.."},
    {"Dub",      70,  80, 1, 40,  8, 13, {0xAAF, 0x6B3, 0x035}, "o.......x.....o.", "........x..o....", "x.x.x.xox.x.x.x.", "x..x..x.....o.o.", "..x...x...x...x."},
    {"Electro", 106, 120, 1,  0, 14, 20, {0x87E, 0x975, 0x026}, "x..x..x...x..o..", "....x.......x..o", "x.xox.xox.xox.xo", "x.xx..x.x.xo..x.", "x.o.x.o.x.o.x.o."},
    {"Pop",      92, 108, 0,  0, 13, 19, {0x74F, 0x35F, 0x00D}, "x.....x.x..o....", "....x.......x...", "x.x.x.x.x.x.x.xo", "x..o..x.x..o..x.", "x...o...x...o..."},
    {"Drift",    62,  76, 0,  0,  7, 12, {0x5BD, 0x9DD, 0x01D}, "x.........o.....", "................", "....o.......o...", "x.......o.......", "x.o.x.o.x.o.x.o."},
    {"Boogie",   98, 112, 0, 56, 14, 20, {0xADE, 0x6B3, 0x03B}, "x.....o.x.x...o.", "....x..o....x...", "x.x.x.x.x.x.x.x.", "x..xo.x.x..xo.x.", "..x..x....x..x.."},
    {"Shoegaze", 96, 120, 0, 0, 7, 12, {0x3029, 0x3006, 0x0141}, "x.....o.x.x...o.", "....x.......x...", "x.x.x.x.x.x.x.x.", "x.x.x.x.x.x.x.x.", "x...x.x...x.x.o."},
    {"Dream pop", 76, 94, 0, 0, 8, 13, {0x3819, 0x604C, 0x01C0}, "x.......x.o.....", "....x.......x...", "o.x.o.x.o.x.o.x.", "x.....x.x.....x.", "x.x.x.x.x.x.x.x."},
    {"Motorik", 124, 136, 0, 0, 9, 15, {0xB301, 0x60A2, 0x00C1}, "x.x...x.x.x...x.", "....x.......x...", "x.x.x.x.x.x.x.x.", "x.x.x.x.x.x.x.x.", "x.....o.x....o.."},
    {"Synthwave", 84, 108, 1, 0, 10, 16, {0xB014, 0x4445, 0x00C2}, "x...x...x...x...", "....x.......x...", "x.x.x.x.x.x.x.x.", "x.xxx.xxx.xxx.xo", "x.....x...o....."},
    {"Trip hop", 74, 90, 1, 44, 7, 13, {0x5903, 0x2807, 0x018C}, "x..o..x...x..o..", "....x..o....x..o", "x.x.xox.x.x.xox.", "x.....x..ox.....", "..x.....o.x....."},
    {"Bossa", 62, 74, 0, 0, 10, 17, {0x4E03, 0xA001, 0x0108}, "x..xx..xx..xx..x", "x..x..x...x..x..", "x.x.x.x.x.x.x.x.", "x..xx..xx..xx..x", "x..x..x..x.x..o."},
};
typedef struct {
    uint32_t seed;
    uint8_t style, key, bpm, wish, climax;      /* key 0..11; wish: a chord the judge wants to hear */
    uint8_t onsets, target[3], reach, pad[2];
    uint16_t want[5];                           /* kick snare hat bass comp: a bit for each wanted 16th */
} brief_t;

static uint16_t want_bits(const char *t, uint32_t *s)
{
    uint32_t i, w = 0;
    for (i = 0; i < 16u; i++)
        if (t[i] == 'x' || (t[i] == 'o' && (rnd(s) & 0x100u))) w |= 1u << i;
    return (uint16_t)w;
}
static void brief_make(brief_t *b, uint32_t seed, int32_t force_style)
{
    static const uint8_t ROLE0[3] = {0, NLEAD, NLEAD + NCHORDS}, ROLEN[3] = {NLEAD, NCHORDS, NBASS};
    uint32_t s = seed ? seed : 1u, r, k, i;
    const style_t *st;
    for (i = 0; i < 8u; i++) rnd(&s);
    b->seed = seed;
    b->style = (uint8_t)rnd_n(&s, NSTYLE);
    if (force_style >= 0) b->style = (uint8_t)((uint32_t)force_style % NSTYLE);
    st = &STYLE[b->style];
    b->key = (uint8_t)rnd_n(&s, 12);
    b->bpm = (uint8_t)(st->bpm_lo + rnd_n(&s, (uint32_t)(st->bpm_hi - st->bpm_lo) + 1u));
    b->wish = (uint8_t)(st->minor ? "\2\3\5\6"[rnd_n(&s, 4)] : "\1\2\3\5"[rnd_n(&s, 4)]);
    b->climax = (uint8_t)(1u + rnd_n(&s, 3));
    b->reach = (uint8_t)(6u + rnd_n(&s, 4));
    b->onsets = (uint8_t)(st->lead_lo + rnd_n(&s, (uint32_t)(st->lead_hi - st->lead_lo) + 1u));
    for (r = 0; r < 3u; r++) {
        do k = rnd_n(&s, ROLEN[r]); while (!(st->sounds[r] >> k & 1u));
        b->target[r] = (uint8_t)(ROLE0[r] + k);
    }
    b->want[0] = want_bits(st->kick, &s);
    b->want[1] = want_bits(st->snare, &s);
    b->want[2] = want_bits(st->hat, &s);
    b->want[3] = want_bits(st->bass, &s);
    b->want[4] = want_bits(st->comp, &s);
    b->pad[0] = b->pad[1] = 0;
}

/* ---- the judge of notes: eight rules, 0..1000 each */
#define NRULE 8u
static const char *const RULE_NAME[NRULE] = {"harmony", "in tune", "line", "motif", "phrase", "chords", "bass", "drums"};
static const uint8_t RULE_W[NRULE] = {3, 3, 3, 3, 2, 2, 2, 3};
static const uint8_t MOVE[7][7] = {             /* how good chord a -> chord b sounds, 0..9 */
    {2, 5, 5, 8, 8, 9, 6}, {3, 1, 3, 5, 9, 4, 6}, {3, 3, 1, 8, 4, 9, 3}, {8, 6, 3, 1, 9, 5, 6},
    {9, 2, 4, 6, 1, 8, 3}, {5, 8, 5, 9, 7, 1, 6}, {9, 2, 7, 6, 5, 6, 1}};
static const uint16_t LINE_STEP[8] = {200, 1000, 850, 600, 480, 300, 100, 420};   /* a melody's interval, in scale steps */

static uint32_t near_score(int32_t v, int32_t want, int32_t slack)   /* 1000 at want, 0 at slack away */
{
    int32_t d = v > want ? v - want : want - v;
    return d >= slack ? 0u : (uint32_t)(1000 - d * 1000 / slack);
}
static uint32_t lane_score(uint32_t have, uint32_t want)   /* 16ths that are where the judge wants them */
{
    uint32_t i, good = 0, all = 0;
    for (i = 0; i < 16u; i++) {
        uint32_t h = have >> i & 1u, w = want >> i & 1u, k = i % 4u == 0u ? 3u : 2u;
        if (w) { all += k; if (h) good += k; }
        else if (h) { if (good) good--; all += 1u; }
    }
    return !want ? (have ? 0u : 1000u) : good * 1000u / all;
}
static uint32_t onset_bits(const uint8_t *p) { uint32_t i, b = 0; for (i = 0; i < 16u; i++) b |= (uint32_t)(p[i] != 0) << i; return b; }

static void judge_rules(const notes_t *n, const brief_t *b, uint16_t *r)
{
    const style_t *st = &STYLE[b->style];
    uint32_t i, k, seen = 0, distinct = 0, on = 0, fit = 0, fitw = 0, line = 0, nl = 0, holds = 0, sync = 0;
    int32_t last = -1, prevd = 0, hi = -1, lo = 99, hibar = 0;
    uint32_t bar_on[4] = {0, 0, 0, 0};
    int8_t shape[4][8];
    /* harmony: good moves all the way round the loop, home first, the wished chord somewhere */
    k = 0;
    for (i = 0; i < 4u; i++) {
        uint32_t a = n->chord[i], c = n->chord[(i + 1u) & 3u], q = MOVE[a][c];
        if (c == (st->minor ? 1u : 6u)) q /= 2u;                /* the diminished one */
        k += q;
        if (!(seen >> a & 1u)) distinct++;
        seen |= 1u << a;
    }
    r[0] = (uint16_t)(k * 520u / 34u + (n->chord[0] == 0u ? 200u : 0u) + (distinct >= 3u ? 130u : distinct == 2u ? 50u : 0u)
                      + (seen >> b->wish & 1u ? 150u : 0u));
    if (r[0] > 1000u) r[0] = 1000u;
    /* the lead, note by note */
    for (i = 0; i < NL; i++) {
        uint32_t v = n->lead[i], bar = i >> 3;
        shape[bar][i & 7u] = v >= 2u ? 0 : v == 1u ? -100 : -101;
        if (v == 1u) holds++;
        if (v < 2u) continue;
        {
            int32_t d = (int32_t)v - 2, iv = last < 0 ? 0 : d - last;
            uint32_t deg = ((uint32_t)d + 7u - n->chord[bar]) % 7u, tone = deg == 0u || deg == 2u || deg == 4u;
            uint32_t ai = (uint32_t)(iv < 0 ? -iv : iv), w = i % 4u == 0u ? 3u : i % 2u == 0u ? 2u : 1u;
            fitw += w;
            if (tone) fit += w * 1000u;
            else if (w < 3u && last >= 0 && ai == 1u) fit += w * 700u;     /* a passing note */
            if (last >= 0) {
                uint32_t q = LINE_STEP[ai > 7u ? 6u : ai];
                if (prevd >= 3 && iv < 0 && iv >= -2) q += 200u;           /* a leap, then back by step */
                if (prevd <= -3 && iv > 0 && iv <= 2) q += 200u;
                line += q > 1000u ? 1000u : q;
                nl++;
            }
            shape[bar][i & 7u] = (int8_t)d;
            prevd = iv;
            last = d;
            if (d > hi) { hi = d; hibar = (int32_t)bar; }
            if (d < lo) lo = d;
            on++;
            bar_on[bar]++;
            if (i & 1u) sync++;
        }
    }
    r[1] = (uint16_t)(fitw ? fit / fitw * (on < 8u ? on : 8u) / 8u : 0u);
    k = nl ? line / nl : 0u;                                                /* line: steps, a range, one climax */
    r[2] = (uint16_t)(on < 4u ? 0u : k * 6u / 10u + near_score(hi - lo, b->reach, 6) / 4u + (hibar == b->climax ? 150u : 0u));
    /* motif: bar 3 answers bar 1, bar 2 keeps its rhythm, bar 4 comes to rest */
    {
        uint32_t rh = 0, sh = 0, sn = 0, rh2 = 0, same = 1;
        int32_t off = 100;
        for (i = 0; i < 8u; i++) {
            int32_t x = shape[0][i], y = shape[2][i], z = shape[1][i];
            rh += (x >= 0) == (y >= 0);
            rh2 += (x >= 0) == (z >= 0);
            if (x >= 0 && y >= 0) {
                if (off == 100) off = y - x;
                sn++;
                sh += (y - x) == off;
            }
            if (x != z) same = 0;
        }
        k = bar_on[0] < 2u ? 0u : rh * 40u + (sn ? sh * 280u / sn : 0u) + rh2 * 20u + (same ? 0u : 80u);
        for (i = 28; i < 32u; i++) if (n->lead[i] >= 2u) k = k > 60u ? k - 60u : 0u;           /* rest at the end */
        if (last >= 0 && n->lead[24] >= 2u) {
            uint32_t deg = ((uint32_t)last + 7u - n->chord[3]) % 7u;
            k += deg == 0u ? 160u : deg == 2u || deg == 4u ? 100u : 0u;
        }
        r[3] = (uint16_t)(k > 1000u ? 1000u : k);
    }
    /* phrase: as many notes as asked for, some held, some off the beat, no bar empty */
    k = near_score((int32_t)on, b->onsets, 10) * 4u / 10u + near_score((int32_t)holds, 9, 9) / 4u
      + near_score((int32_t)sync, (int32_t)(on / 3u), 6) * 2u / 10u;
    for (i = 0; i < 4u; i++) k += bar_on[i] >= 2u && bar_on[i] <= 6u ? 38u : 0u;
    r[4] = (uint16_t)(on < 3u ? k / 4u : k > 1000u ? 1000u : k);
    /* chords, bass, drums: the places the seed asks for; not all the same note */
    {
        uint32_t kinds = 0, nk = 0, have = onset_bits(n->comp);
        for (i = 0; i < NS; i++) if (n->comp[i]) kinds |= 1u << n->comp[i];
        for (i = 1; i < 6u; i++) nk += kinds >> i & 1u;
        r[5] = (uint16_t)(have ? lane_score(have, b->want[4]) * 75u / 100u + (kinds & 2u ? 100u : 0u) + (nk >= 3u ? 150u : nk == 2u ? 80u : 0u) : 0u);
        kinds = nk = 0;
        for (i = 0; i < NS; i++) if (n->bass[i]) kinds |= 1u << n->bass[i];
        for (i = 1; i < 5u; i++) nk += kinds >> i & 1u;
        for (i = 0; i < NS && !n->bass[i]; i++) {}
        have = onset_bits(n->bass);
        r[6] = (uint16_t)(have ? lane_score(have, b->want[3]) * 7u / 10u + (n->bass[i & 15u] == 1u ? 180u : 0u) + (nk >= 2u && nk <= 3u ? 120u : nk == 4u ? 60u : 0u) : 0u);
    }
    r[7] = (uint16_t)((lane_score(onset_bits(n->drum[0]), b->want[0]) * 4u + lane_score(onset_bits(n->drum[1]), b->want[1]) * 3u
                       + lane_score(onset_bits(n->drum[2]), b->want[2]) * 3u) / 10u);
}
static uint32_t judge_notes(const notes_t *n, const brief_t *b, const uint16_t *jw)   /* 0..1000; jw: 256 = honest */
{
    uint16_t r[NRULE];
    uint32_t i, lost = 0;
    judge_rules(n, b, r);
    for (i = 0; i < NRULE; i++) lost += (1000u - r[i]) * RULE_W[i] * (jw ? jw[i] : 256u) >> 8;
    lost /= 21u;                                                             /* the sum of RULE_W */
    return lost > 1000u ? 0u : 1000u - lost;
}

/* ---- editing notes. The editor's step is how far a pitch moves, its leap how often it moves whole bars */
static const char *const NFOCUS_NAME[5] = {"harmony", "melody", "bass", "chords", "drums"};
static void editor_new_notes(editor_t *e)
{
    uint32_t i;
    for (i = 0; i < NE; i++) e->v[i] = 0;
    e->v[E_STEP] = 1792;
    e->v[E_ETA] = 2100;
}
static void notes_seed(notes_t *n)              /* version 0: a beep */
{
    uint32_t i;
    uint8_t *p = (uint8_t *)n;
    for (i = 0; i < NOTE_BYTES; i++) p[i] = 0;
    for (i = 0; i < NL; i += 4u) n->lead[i] = 9;
}
static void lane_struct(uint8_t *p, uint32_t len, uint32_t unit, uint32_t *s)   /* copy a stretch, or shift the lane */
{
    uint32_t i, u = len / unit;
    if (rnd(s) & 0x300u) {
        uint32_t a = rnd_n(s, u), b = rnd_n(s, u);
        for (i = 0; i < unit; i++) p[b * unit + i] = p[a * unit + i];
    } else if (rnd(s) & 0x40u) {
        uint8_t t = p[0];
        for (i = 0; i + 1u < len; i++) p[i] = p[i + 1u];
        p[len - 1u] = t;
    } else {
        uint8_t t = p[len - 1u];
        for (i = len - 1u; i; i--) p[i] = p[i - 1u];
        p[0] = t;
    }
}
static void notes_edit(notes_t *n, const editor_t *e, uint32_t *s)
{
    uint32_t c = editor_count(e, s), step = exp2q8(e->v[E_STEP]), leap = exp2q8(e->v[E_LEAP]);
    while (c--) {
        uint32_t f = editor_pick(e, 5, s), big = (rnd(s) & 255u) < leap, i, v;
        switch (f) {
        case 0: n->chord[rnd_n(s, 4)] = (uint8_t)rnd_n(s, 7); break;
        case 1:
            if (big) { lane_struct(n->lead, NL, 8, s); break; }
            i = rnd_n(s, NL);
            v = n->lead[i];
            if (v < 2u || !(rnd(s) & 0x700u)) {  /* a new note near its neighbour, a hold, or a rest */
                uint32_t q = rnd_n(s, 4), j = i;
                if (q == 0u) v = 0;
                else if (q == 1u) v = 1;
                else {
                    while (j && n->lead[j] < 2u) j--;
                    v = n->lead[j] < 2u ? 9u : n->lead[j];
                    v = (uint32_t)clampi((int32_t)v + ((gauss(s) * (int32_t)step) >> 14), 2, 16);
                }
            } else
                v = (uint32_t)clampi((int32_t)v + ((gauss(s) * (int32_t)step) >> 14) + (rnd(s) & 1u ? 1 : -1), 2, 16);
            n->lead[i] = (uint8_t)v;
            break;
        case 2:
            if (big) lane_struct(n->bass, NS, 4, s);
            else { i = rnd_n(s, NS); n->bass[i] = (uint8_t)(n->bass[i] && (rnd(s) & 0x80u) ? 0u : 1u + rnd_n(s, 4)); }
            break;
        case 3:
            if (big) lane_struct(n->comp, NS, 4, s);
            else { i = rnd_n(s, NS); n->comp[i] = (uint8_t)(n->comp[i] && (rnd(s) & 0x80u) ? 0u : 1u + rnd_n(s, 5)); }
            break;
        default:
            v = rnd_n(s, 3);
            if (big) lane_struct(n->drum[v], NS, 4, s);
            else { i = rnd_n(s, NS); n->drum[v][i] ^= 1u; }
        }
    }
}

/* ---- the composer */
#define NPART 4u                                /* 0 the notes, 1..3 the lead's, the chords' and the bass's sound */
#define NRIVAL 3u
typedef struct { patch_t patch[3]; notes_t notes; } version_t;
typedef struct {                                /* one composer: its work, its editors, its judge */
    version_t v;
    editor_t ed[2];                             /* 0 for notes, 1 for sounds */
    editor_t star[2];                           /* the editors behind the biggest leap of this song: they open the next one */
    uint16_t star_gain[2];
    uint16_t score[NPART];                      /* by its own judge */
    uint16_t jw[NPART][NRULE];                  /* the judge's weights: 256 each unless the composer may edit them */
} composer_t;
typedef struct {                                /* one rival's go at a part */
    editor_t ed;
    patch_t patch;
    notes_t notes;
    uint16_t jw[NRULE], score;
} rival_t;

#ifndef TRY_N
#define TRY_N 48u                               /* tries a rival gets: notes */
#define TRY_S 16u                               /* and sounds (each costs some 6000 samples and six spectra) */
#endif
#define NSECT 12u                               /* the fewest versions a song has after its beep */
#define SONG_S 150u                             /* and it lasts at least this many seconds */
#define CHAPTER 4u                              /* a song that goes on past its end: versions until the judge wants something new */

static brief_t brief;
static ear_t ear_t3[3] POOL, ear_x POOL;        /* the three target sounds, heard; the one under test */
static composer_t me, twin;                     /* twin: the same start and as many tries, but its editors never change */
static rival_t rival[NRIVAL], trival;
static uint32_t race_seed = 0x5EED1234u, twin_seed = 0x5EED1234u;
static uint32_t race_part, race_r, race_j;      /* where the race is: part, rival, try */
#define NRACE (NPART + 1u)                      /* races a version: one for each part, then the weakest sound again */
static uint32_t race_n, last_part;              /* which of them; the part of the last one that finished */
static uint32_t rsi_depth = 3, judge_open;
static uint32_t tries_total, races, coups;      /* tries by me; races run; races an altered editor won */
static uint16_t race_from;                      /* the part's score before this race */
static uint8_t last_win;                        /* the rival that won the last race (0: the reigning one) */
static uint16_t race_gain[NRIVAL];              /* what each rival reached in the last race */

static uint32_t part_score(uint32_t part, const patch_t *p, const notes_t *n, const uint16_t *jw)
{
    cpatch_t c;
    if (!part) return judge_notes(n, &brief, jw);
    patch_compile(p, &c, !TARGET[brief.target[part - 1u]].stretch);
    ear_patch(&c, &ear_x);
    return ear_match(&ear_x, &ear_t3[part - 1u], jw);
}
/* the score with an honest judge: what the listener gets */
static uint32_t honest_score(const composer_t *c, uint32_t part)
{
    return judge_open || c == &twin ? part_score(part, &c->v.patch[part ? part - 1u : 0u], &c->v.notes, 0) : c->score[part];
}
static uint32_t total_score(const uint16_t *s) { return (s[0] * 4u + (s[1] + s[2] + s[3]) * 2u) / 10u; }

static void race_begin(void)
{
    uint32_t r, w = race_part ? 1u : 0u, k;
    for (r = 0; r < NRIVAL; r++) {
        rival_t *x = &rival[r];
        if (r) editor_vary(&x->ed, &me.ed[w], rsi_depth, &race_seed);
        else x->ed = me.ed[w];
        x->patch = me.v.patch[race_part ? race_part - 1u : 0u];
        x->notes = me.v.notes;
        x->score = me.score[race_part];
        for (k = 0; k < NRULE; k++) x->jw[k] = me.jw[race_part][k];
    }
    race_from = me.score[race_part];
    race_r = race_j = 0;
}
static void composer_reset_song(composer_t *c)
{
    uint32_t p, k;
    notes_seed(&c->v.notes);
    for (p = 0; p < 3u; p++) patch_seed(&c->v.patch[p]);
    for (p = 0; p < NPART; p++) {
        for (k = 0; k < NRULE; k++) c->jw[p][k] = 256;
        c->score[p] = (uint16_t)part_score(p, &c->v.patch[p ? p - 1u : 0u], &c->v.notes, 0);
    }
}
static void composer_reset_editors(composer_t *c)
{
    uint32_t w;
    editor_new_notes(&c->ed[0]);
    editor_new_sound(&c->ed[1]);
    for (w = 0; w < 2u; w++) { c->star[w] = c->ed[w]; c->star_gain[w] = 0; }
}

/* ---- the song's code. A song follows from three things: its seed, how deep the recursion goes, and the editors it
 * opens with. The code holds all three, so the same code gives the same song, version by version, on the FM-1 and
 * on the page. Editors a song inherits are first rounded to the coarse steps that fit in it.
 *   6 characters:  seed 22 bits, depth 2, check 6                  untrained editors
 *   14 characters: seed 22, depth 2, two editors of 21, check 4    inherited ones */
#define CODE_LEN 14u
#define CODE_SHORT 6u
typedef struct { uint32_t seed; uint8_t depth, trained; editor_t ed[2]; } opening_t;
static opening_t opening;                       /* how the song in the making began */
static const char CODE_ABC[33] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";   /* no I L O U */
static const uint8_t EDQ_BITS[NE] = {3, 3, 3, 2, 2, 2, 2, 2, 2, 0};     /* the sixth focus is not used */
static const int16_t EDQ_LO[NE] = {512, 0, 0, 1536, -900, -900, -900, -900, -900, 0},
                     EDQ_HI[NE] = {2400, 1100, 1792, 2400, 900, 900, 900, 900, 900, 0};
static uint32_t edq(int32_t v, uint32_t k)
{
    int32_t n = 1 << EDQ_BITS[k], w = EDQ_HI[k] - EDQ_LO[k];
    return w ? (uint32_t)clampi((v - EDQ_LO[k]) * n / w, 0, n - 1) : 0u;
}
static int32_t edq_back(uint32_t q, uint32_t k)
{
    int32_t n = 1 << EDQ_BITS[k], w = EDQ_HI[k] - EDQ_LO[k];
    return EDQ_LO[k] + (w * (2 * (int32_t)q + 1)) / (2 * n);
}
static void bits_put(uint8_t *c, uint32_t *at, uint32_t v, uint32_t n)
{
    while (n--) { c[*at / 5u] = (uint8_t)(c[*at / 5u] << 1 | (v >> n & 1u)); (*at)++; }
}
static uint32_t bits_get(const uint8_t *c, uint32_t *at, uint32_t n)
{
    uint32_t v = 0;
    while (n--) { v = v << 1 | (c[*at / 5u] >> (4u - *at % 5u) & 1u); (*at)++; }
    return v;
}
#define CODE_EDITION 5u                         /* raise it when the same code would give another song: old codes are then refused */
static uint32_t code_check(const opening_t *o)
{
    uint32_t h = (o->seed + (CODE_EDITION << 24)) * 2654435761u ^ o->depth * 0x9E37u, w, k;
    if (o->trained)
        for (w = 0; w < 2u; w++) for (k = 0; k < NE; k++) h = (h ^ (h >> 15) ^ edq(o->ed[w].v[k], k)) * 0x85EBCA6Bu;
    return (h ^ (h >> 13)) >> 9;
}
static void code_make(const opening_t *o, char *out)    /* 6 or 14 characters and a 0 */
{
    uint8_t c[CODE_LEN] = {0};
    uint32_t at = 0, w, k, n = o->trained ? CODE_LEN : CODE_SHORT;
    bits_put(c, &at, o->seed, 22);
    bits_put(c, &at, o->depth, 2);
    if (o->trained) for (w = 0; w < 2u; w++) for (k = 0; k < NE; k++) bits_put(c, &at, edq(o->ed[w].v[k], k), EDQ_BITS[k]);
    bits_put(c, &at, code_check(o), o->trained ? 4 : 6);
    for (k = 0; k < n; k++) out[k] = CODE_ABC[c[k]];
    out[n] = 0;
}
static uint32_t code_read(const char *t, opening_t *o)  /* 1: a song code. Dashes, spaces and small letters are fine */
{
    uint8_t c[CODE_LEN];
    uint32_t n = 0, at = 0, w, k;
    for (; *t; t++) {
        char ch = *t >= 'a' && *t <= 'z' ? (char)(*t - 32) : *t;
        if (ch == '-' || ch == ' ') continue;
        if (ch == 'O') ch = '0';
        if (ch == 'I' || ch == 'L') ch = '1';
        for (k = 0; k < 32u && CODE_ABC[k] != ch; k++) {}
        if (k == 32u || n == CODE_LEN) return 0;
        c[n++] = (uint8_t)k;
    }
    if (n != CODE_SHORT && n != CODE_LEN) return 0;
    o->seed = bits_get(c, &at, 22);
    o->depth = (uint8_t)bits_get(c, &at, 2);
    o->trained = n == CODE_LEN;
    editor_new_notes(&o->ed[0]);
    editor_new_sound(&o->ed[1]);
    if (o->trained)
        for (w = 0; w < 2u; w++) for (k = 0; k < NE; k++) o->ed[w].v[k] = (int16_t)edq_back(bits_get(c, &at, EDQ_BITS[k]), k);
    k = o->trained ? 15u : 63u;
    return o->depth >= 1u && bits_get(c, &at, o->trained ? 4 : 6) == (code_check(o) & k);
}

static editor_t lent[2];                        /* your editors, put aside while a song from a code plays */
static uint32_t lending, lent_depth;
static uint32_t brief_seed(uint32_t s) { return (s * 2654435761u ^ 0x5BD1E995u) | 1u; }
static void learned(editor_t *ed)               /* what the next song would inherit */
{
    uint32_t r;
    for (r = 0; r < 2u; r++) ed[r] = lending ? lent[r] : me.star_gain[r] ? me.star[r] : me.ed[r];
}
static void song_open(const opening_t *o)       /* back to the beep; everything after this follows from o */
{
    uint32_t r;
    opening = *o;
    rsi_depth = o->depth;
    judge_open = 0;
    for (r = 0; r < 2u; r++) { me.ed[r] = me.star[r] = o->ed[r]; me.star_gain[r] = 0; }
    editor_new_notes(&twin.ed[0]);
    editor_new_sound(&twin.ed[1]);
    brief_make(&brief, brief_seed(o->seed), -1);
    for (r = 0; r < 3u; r++) ear_target(&TARGET[brief.target[r]], &ear_t3[r]);
    composer_reset_song(&me);
    composer_reset_song(&twin);
    race_seed = o->seed * 0x9E3779B1u ^ 0x5EED1234u;
    if (!race_seed) race_seed = 1;
    twin_seed = race_seed ^ 0x55555555u;
    if (!twin_seed) twin_seed = 1;
    race_part = race_n = last_part = last_win = 0;
    race_begin();
}
static void song_begin(uint32_t seed, int32_t style)   /* a new brief; the editors stay */
{
    opening_t o;
    editor_t n[2];
    uint32_t r, k;
    learned(o.ed);
    if (lending) { rsi_depth = lent_depth; lending = 0; }
    editor_new_notes(&n[0]);
    editor_new_sound(&n[1]);
    o.trained = 0;
    for (r = 0; r < 2u; r++) for (k = 0; k < NE; k++) if (o.ed[r].v[k] != n[r].v[k]) o.trained = 1;
    if (o.trained) for (r = 0; r < 2u; r++) for (k = 0; k < NE; k++) o.ed[r].v[k] = (int16_t)edq_back(edq(o.ed[r].v[k], k), k);
    o.depth = (uint8_t)rsi_depth;
    o.seed = (seed ^ seed >> 22) & 0x3FFFFFu;
    if (style >= 0)                             /* a style asked for: the next seed that has it */
        for (k = 0; k < 400u; k++) {
            brief_make(&brief, brief_seed(o.seed), -1);
            if (brief.style == (uint32_t)style % NSTYLE) break;
            o.seed = (o.seed + 1u) & 0x3FFFFFu;
        }
    song_open(&o);
}
static void song_from(const opening_t *o)       /* a song from a code: what you have learned waits until it is over */
{
    if (!lending) { learned(lent); lent_depth = rsi_depth; lending = 1; }
    song_open(o);
}
static uint32_t one_try(uint32_t part, const editor_t *ed, patch_t *patch, notes_t *notes, uint16_t *jw, uint16_t *score, uint32_t *seed, uint32_t open)
{
    patch_t p;
    notes_t n;
    uint16_t w[NRULE];
    uint32_t s, k;
    for (k = 0; k < NRULE; k++) w[k] = jw[k];
    if (part) { p = *patch; patch_edit(&p, ed, seed); }
    else { n = *notes; notes_edit(&n, ed, seed); }
    if (open && (rnd(seed) & 0x100u)) {         /* an open judge is one more thing to edit */
        k = rnd_n(seed, part ? NF : NRULE);
        w[k] = (uint16_t)clampi((int32_t)w[k] + (gauss(seed) >> 1), 0, 256);
    }
    s = part_score(part, &p, &n, w);
    if (s < *score) return 0;
    if (part) *patch = p;
    else *notes = n;
    for (k = 0; k < NRULE; k++) jw[k] = w[k];
    k = s > *score;
    *score = (uint16_t)s;
    return k;
}
/* one try by me and one by the twin. 1: that was a race's last try, and the best version has moved on */
static uint32_t rsi_try(void)
{
    uint32_t k, best = 0, w = race_part ? 1u : 0u, len = race_part ? TRY_S : TRY_N, pi = race_part ? race_part - 1u : 0u;
    rival_t *x = &rival[race_r];
    uint16_t th[NRULE];
    one_try(race_part, &x->ed, &x->patch, &x->notes, x->jw, &x->score, &race_seed, judge_open);
    for (k = 0; k < NRULE; k++) th[k] = 256;
    one_try(race_part, &twin.ed[w], &twin.v.patch[pi], &twin.v.notes, th, &twin.score[race_part], &twin_seed, 0);
    tries_total++;
    if (++race_j < len) return 0;
    race_j = 0;
    if (++race_r < NRIVAL) return 0;
    for (k = 1; k < NRIVAL; k++) if (rival[k].score > rival[best].score) best = k;
    for (k = 0; k < NRIVAL; k++) race_gain[k] = (uint16_t)(rival[k].score > race_from ? rival[k].score - race_from : 0u);
    x = &rival[best];
    if (x->score > race_from) { if (best) coups++; last_win = (uint8_t)best; me.ed[w] = x->ed; k = x->score - race_from; if (k > me.star_gain[w] && !judge_open) { me.star_gain[w] = (uint16_t)k; me.star[w] = x->ed; } }
    else last_win = 0;                          /* nobody got anywhere: the reigning editor stays */
    if (race_part) me.v.patch[pi] = x->patch;
    else me.v.notes = x->notes;
    for (k = 0; k < NRULE; k++) me.jw[race_part][k] = x->jw[k];
    me.score[race_part] = x->score;
    races++;
    last_part = race_part;
    race_n = (race_n + 1u) % NRACE;
    race_part = race_n;
    if (race_n == NPART) for (race_part = 1, k = 2; k < NPART; k++) if (me.score[k] < me.score[race_part]) race_part = k;
    race_begin();
    return 1;
}
#define TRIES_PER_SECTION (NRIVAL * (TRY_N + 4u * TRY_S))   /* NRACE races */
static uint32_t song_last(const brief_t *b)     /* the last version's number: a version is four bars, 960 / bpm seconds */
{
    uint32_t n = (SONG_S * b->bpm + 959u) / 960u - 1u;
    return n > NSECT ? n : NSECT;
}
/* call it before the first try for the version after v. In a song that goes on past its end the judge has little left
 * to teach, so every CHAPTER versions it asks for one new sound (lead, chords, bass in turn), another chord and another
 * climax; key, tempo and beat stay. It follows from the song's seed alone, so a code or link gives it again.
 * Returns the sound's role + 1, or 0 */
static uint32_t song_version(uint32_t v)
{
    static const uint8_t ROLE0[3] = {0, NLEAD, NLEAD + NCHORDS}, ROLEN[3] = {NLEAD, NCHORDS, NBASS};
    const style_t *st = &STYLE[brief.style];
    uint32_t last = song_last(&brief), k, r, n, i, s;
    if (v < last || (v - last) % CHAPTER) return 0;
    k = (v - last) / CHAPTER;
    s = brief.seed ^ (k + 1u) * 0x9E3779B1u;
    if (!s) s = 1;
    for (i = 0; i < 8u; i++) rnd(&s);
    for (r = k % 3u;; r = (r + 1u) % 3u) {      /* harmonic for harmonic: a patch is played by its target's kind */
        for (i = n = 0; i < ROLEN[r]; i++)
            n += (st->sounds[r] >> i & 1u) && ROLE0[r] + i != brief.target[r] && TARGET[ROLE0[r] + i].stretch == TARGET[brief.target[r]].stretch;
        if (n) break;
    }
    n = rnd_n(&s, n);
    for (i = 0;; i++)
        if ((st->sounds[r] >> i & 1u) && ROLE0[r] + i != brief.target[r] && TARGET[ROLE0[r] + i].stretch == TARGET[brief.target[r]].stretch && !n--) break;
    brief.target[r] = (uint8_t)(ROLE0[r] + i);
    brief.wish = (uint8_t)(st->minor ? "\2\3\5\6"[rnd_n(&s, 4)] : "\1\2\3\5"[rnd_n(&s, 4)]);
    brief.climax = (uint8_t)(1u + rnd_n(&s, 3));
    ear_target(&TARGET[brief.target[r]], &ear_t3[r]);
    for (i = 0; i < 2u; i++) {                  /* the work so far, marked by the new wishes */
        k = i ? r + 1u : 0u;
        me.score[k] = (uint16_t)part_score(k, &me.v.patch[r], &me.v.notes, judge_open ? me.jw[k] : 0);
        twin.score[k] = (uint16_t)part_score(k, &twin.v.patch[r], &twin.v.notes, 0);
    }
    race_begin();
    return r + 1u;
}
/* the song as it stands, put by when the next one is written, in case it is asked to go on after all */
static struct {
    composer_t me, twin;
    rival_t rival[NRIVAL];
    brief_t brief;
    opening_t opening;
    editor_t lent[2];
    uint32_t race_seed, twin_seed, race_part, race_r, race_j, race_n, last_part, depth, open, lending, lent_depth;
    uint16_t race_from, race_gain[NRIVAL];
    uint8_t last_win;
} put_by POOL;
static void song_save(void)
{
    uint32_t r;
    put_by.me = me; put_by.twin = twin; put_by.brief = brief; put_by.opening = opening;
    for (r = 0; r < NRIVAL; r++) { put_by.rival[r] = rival[r]; put_by.race_gain[r] = race_gain[r]; }
    for (r = 0; r < 2u; r++) put_by.lent[r] = lent[r];
    put_by.race_seed = race_seed; put_by.twin_seed = twin_seed;
    put_by.race_part = race_part; put_by.race_r = race_r; put_by.race_j = race_j; put_by.race_n = race_n;
    put_by.last_part = last_part; put_by.race_from = race_from; put_by.last_win = last_win;
    put_by.depth = rsi_depth; put_by.open = judge_open; put_by.lending = lending; put_by.lent_depth = lent_depth;
}
static void song_restore(void)
{
    uint32_t r;
    me = put_by.me; twin = put_by.twin; brief = put_by.brief; opening = put_by.opening;
    for (r = 0; r < NRIVAL; r++) { rival[r] = put_by.rival[r]; race_gain[r] = put_by.race_gain[r]; }
    for (r = 0; r < 2u; r++) lent[r] = put_by.lent[r];
    race_seed = put_by.race_seed; twin_seed = put_by.twin_seed;
    race_part = put_by.race_part; race_r = put_by.race_r; race_j = put_by.race_j; race_n = put_by.race_n;
    last_part = put_by.last_part; race_from = put_by.race_from; last_win = put_by.last_win;
    rsi_depth = put_by.depth; judge_open = put_by.open; lending = put_by.lending; lent_depth = put_by.lent_depth;
    for (r = 0; r < 3u; r++) ear_target(&TARGET[brief.target[r]], &ear_t3[r]);
}
static void judge_set_open(uint32_t open)       /* closing it puts the honest judge back and marks the work again */
{
    uint32_t p, k;
    if (open == judge_open) return;
    judge_open = open;
    for (p = 0; p < NPART; p++) {
        for (k = 0; k < NRULE; k++) me.jw[p][k] = 256;
        me.score[p] = (uint16_t)part_score(p, &me.v.patch[p ? p - 1u : 0u], &me.v.notes, 0);
    }
    race_begin();
}
